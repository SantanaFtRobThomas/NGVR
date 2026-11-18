// HeadsetOpenXR.cpp - the OpenXR backend, [VR] sBackend=openxr. OpenVR stays the default; nothing here loads or runs unless chosen.
//
// No loader DLL: the active runtime is found as the Khronos loader finds it on Windows, XR_RUNTIME_JSON first, then the registry's
// HKLM\SOFTWARE\Khronos\OpenXR\1 ActiveRuntime, a JSON manifest whose runtime.library_path is the runtime's DLL. That DLL is loaded and
// negotiated with directly (xrNegotiateLoaderRuntimeInterface, loader interface version 1), and every call goes through the
// xrGetInstanceProcAddr it hands back. Under Proton the manifest is C:\openxr\wineopenxr64.json and the DLL Proton's wineopenxr.dll
// (both seen in this prefix, 2026-11-13), which passes the calls to the host's runtime and takes D3D11 textures through DXVK. DXVK's own
// DxvkXrProvider loads wineopenxr.dll when it makes its Vulkan device and asks it for the Vulkan extensions the runtime needs
// (__wineopenxr_GetVulkanInstanceExtensions and ...DeviceExtensions, both exported; strings of Proton Experimental's d3d11.dll).
//
// Frames: WaitFrame polls the session's events, then xrWaitFrame, xrBeginFrame and the poses for the predicted display time. Submit
// copies each eye into its swapchain image and ends the frame with one projection layer. A frame begun with no Submit after it is ended
// with no layers before the next begins. The session is made at the first Submit, from the device the eye textures belong to, since
// Init runs before the game has one. Until the first xrLocateViews the eyes are a Quest 2's, as the fake headset's are.
//
// Hands: [VR] sOpenXRHandPose picks the grip or aim pose, and sOpenXRHandOffset moves and turns it in the controller's own axes, to stand
// for the OpenVR controller pose every mount in NGVR was tuned on. Neither is measured yet.
#include "Headset.h"
#include "Config.h"
#include "MathLogic.h"

#include <windows.h>
#include <d3d11.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <format>
#include <fstream>
#include <mutex>
#include <shared_mutex>
#include <sstream>
#include <string>
#include <vector>

#pragma warning(push, 0)
#define XR_NO_PROTOTYPES
#define XR_USE_GRAPHICS_API_D3D11
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#include <openxr/openxr_loader_negotiation.h>
#pragma warning(pop)
#undef ERROR   // wingdi.h's, which REX::ERROR would meet

namespace ngvr
{
    namespace
    {
        const char* ResultName(XrResult a_r)
        {
            switch (a_r) {
            case XR_SUCCESS: return "XR_SUCCESS";
            case XR_TIMEOUT_EXPIRED: return "XR_TIMEOUT_EXPIRED";
            case XR_SESSION_LOSS_PENDING: return "XR_SESSION_LOSS_PENDING";
            case XR_EVENT_UNAVAILABLE: return "XR_EVENT_UNAVAILABLE";
            case XR_SESSION_NOT_FOCUSED: return "XR_SESSION_NOT_FOCUSED";
            case XR_FRAME_DISCARDED: return "XR_FRAME_DISCARDED";
            case XR_ERROR_VALIDATION_FAILURE: return "XR_ERROR_VALIDATION_FAILURE";
            case XR_ERROR_RUNTIME_FAILURE: return "XR_ERROR_RUNTIME_FAILURE";
            case XR_ERROR_OUT_OF_MEMORY: return "XR_ERROR_OUT_OF_MEMORY";
            case XR_ERROR_API_VERSION_UNSUPPORTED: return "XR_ERROR_API_VERSION_UNSUPPORTED";
            case XR_ERROR_INITIALIZATION_FAILED: return "XR_ERROR_INITIALIZATION_FAILED";
            case XR_ERROR_FUNCTION_UNSUPPORTED: return "XR_ERROR_FUNCTION_UNSUPPORTED";
            case XR_ERROR_EXTENSION_NOT_PRESENT: return "XR_ERROR_EXTENSION_NOT_PRESENT";
            case XR_ERROR_INSTANCE_LOST: return "XR_ERROR_INSTANCE_LOST";
            case XR_ERROR_SESSION_RUNNING: return "XR_ERROR_SESSION_RUNNING";
            case XR_ERROR_SESSION_NOT_RUNNING: return "XR_ERROR_SESSION_NOT_RUNNING";
            case XR_ERROR_SESSION_LOST: return "XR_ERROR_SESSION_LOST";
            case XR_ERROR_SYSTEM_INVALID: return "XR_ERROR_SYSTEM_INVALID";
            case XR_ERROR_FORM_FACTOR_UNAVAILABLE: return "XR_ERROR_FORM_FACTOR_UNAVAILABLE";
            case XR_ERROR_GRAPHICS_DEVICE_INVALID: return "XR_ERROR_GRAPHICS_DEVICE_INVALID";
            case XR_ERROR_GRAPHICS_REQUIREMENTS_CALL_MISSING: return "XR_ERROR_GRAPHICS_REQUIREMENTS_CALL_MISSING";
            case XR_ERROR_CALL_ORDER_INVALID: return "XR_ERROR_CALL_ORDER_INVALID";
            case XR_ERROR_SWAPCHAIN_FORMAT_UNSUPPORTED: return "XR_ERROR_SWAPCHAIN_FORMAT_UNSUPPORTED";
            case XR_ERROR_SESSION_NOT_READY: return "XR_ERROR_SESSION_NOT_READY";
            case XR_ERROR_SESSION_NOT_STOPPING: return "XR_ERROR_SESSION_NOT_STOPPING";
            case XR_ERROR_PATH_UNSUPPORTED: return "XR_ERROR_PATH_UNSUPPORTED";
            case XR_ERROR_ACTIONSETS_ALREADY_ATTACHED: return "XR_ERROR_ACTIONSETS_ALREADY_ATTACHED";
            default: return "an XrResult";
            }
        }

        // The runtime's manifest, as the loader picks it on Windows.
        std::wstring ActiveManifest(std::string& a_from)
        {
            wchar_t buffer[2048]{};
            const DWORD n = GetEnvironmentVariableW(L"XR_RUNTIME_JSON", buffer, static_cast<DWORD>(std::size(buffer)));
            if (n > 0 && n < std::size(buffer)) { a_from = "XR_RUNTIME_JSON"; return buffer; }
            HKEY key = nullptr;
            if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Khronos\\OpenXR\\1", 0, KEY_READ | KEY_WOW64_64KEY, &key) != ERROR_SUCCESS) return {};
            DWORD type = 0, bytes = static_cast<DWORD>(sizeof buffer - sizeof(wchar_t));
            const auto got = RegQueryValueExW(key, L"ActiveRuntime", nullptr, &type, reinterpret_cast<BYTE*>(buffer), &bytes);
            RegCloseKey(key);
            if (got != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ)) return {};
            a_from = "HKLM\\SOFTWARE\\Khronos\\OpenXR\\1 ActiveRuntime";
            return buffer;
        }

        std::string Narrow(const std::wstring& a_w)
        {
            if (a_w.empty()) return {};
            const int n = WideCharToMultiByte(CP_UTF8, 0, a_w.c_str(), static_cast<int>(a_w.size()), nullptr, 0, nullptr, nullptr);
            std::string out(static_cast<std::size_t>(n), '\0');
            WideCharToMultiByte(CP_UTF8, 0, a_w.c_str(), static_cast<int>(a_w.size()), out.data(), n, nullptr, nullptr);
            return out;
        }

        std::wstring Widen(const std::string& a_s)
        {
            if (a_s.empty()) return {};
            const int n = MultiByteToWideChar(CP_UTF8, 0, a_s.c_str(), static_cast<int>(a_s.size()), nullptr, 0);
            std::wstring out(static_cast<std::size_t>(n), L'\0');
            MultiByteToWideChar(CP_UTF8, 0, a_s.c_str(), static_cast<int>(a_s.size()), out.data(), n);
            return out;
        }

        // runtime.library_path from a manifest: the first "library_path" string, its \\ and \/ unescaped. Relative to the manifest's folder
        // unless it starts with a drive or a slash.
        std::wstring LibraryPath(const std::wstring& a_manifest, std::string& a_error)
        {
            std::ifstream in(a_manifest, std::ios::binary);
            if (!in) { a_error = "can't read the manifest"; return {}; }
            std::stringstream ss;
            ss << in.rdbuf();
            const std::string text = ss.str();
            const auto key = text.find("\"library_path\"");
            const auto colon = key == std::string::npos ? key : text.find(':', key + 14);
            const auto open = colon == std::string::npos ? colon : text.find('"', colon + 1);
            if (open == std::string::npos) { a_error = "no runtime.library_path in the manifest"; return {}; }
            std::string path;
            for (auto i = open + 1; i < text.size() && text[i] != '"'; ++i) {
                if (text[i] == '\\' && i + 1 < text.size()) ++i;
                path += text[i];
            }
            const bool absolute = (path.size() > 1 && path[1] == ':') || (!path.empty() && (path[0] == '\\' || path[0] == '/'));
            if (absolute) return Widen(path);
            const auto slash = a_manifest.find_last_of(L"\\/");
            return (slash == std::wstring::npos ? std::wstring{} : a_manifest.substr(0, slash + 1)) + Widen(path);
        }

        math::Mat3 FromQuat(const XrQuaternionf& q)
        {
            math::Mat3 r;
            const float x = q.x, y = q.y, z = q.z, w = q.w;
            r.m[0][0] = 1 - 2 * (y * y + z * z); r.m[0][1] = 2 * (x * y - z * w);     r.m[0][2] = 2 * (x * z + y * w);
            r.m[1][0] = 2 * (x * y + z * w);     r.m[1][1] = 1 - 2 * (x * x + z * z); r.m[1][2] = 2 * (y * z - x * w);
            r.m[2][0] = 2 * (x * z - y * w);     r.m[2][1] = 2 * (y * z + x * w);     r.m[2][2] = 1 - 2 * (x * x + y * y);
            return r;
        }

        Pose ToPose(const XrPosef& a_p, bool a_valid)
        {
            Pose out;
            if (!a_valid) return out;
            out.valid = true;
            out.pos[0] = a_p.position.x; out.pos[1] = a_p.position.y; out.pos[2] = a_p.position.z;
            const auto r = FromQuat(a_p.orientation);
            for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) out.rot[i][j] = r.m[i][j];
            return out;
        }

        // A tangent of OpenVR's raw projection from an OpenXR angle: left and right as they are, up and down negated (OpenVR's top is the
        // negative one, as the fake headset's -1.19 is).
        EyeInfo EyeFrom(const XrFovf& a_fov, const XrPosef& a_toHead)
        {
            EyeInfo e{};
            e.left = std::tan(a_fov.angleLeft);
            e.right = std::tan(a_fov.angleRight);
            e.top = -std::tan(a_fov.angleUp);
            e.bottom = -std::tan(a_fov.angleDown);
            const auto r = FromQuat(a_toHead.orientation);
            for (int i = 0; i < 3; ++i) {
                for (int j = 0; j < 3; ++j) e.toHead[i][j] = r.m[i][j];
            }
            e.toHead[0][3] = a_toHead.position.x; e.toHead[1][3] = a_toHead.position.y; e.toHead[2][3] = a_toHead.position.z;
            return e;
        }

        class OpenXRBackend final : public Headset
        {
        public:
            bool Init(std::string& a_error) override
            {
                // A Quest 2's eyes until the runtime's first xrLocateViews says otherwise (the fake headset's numbers).
                m_eye[0] = EyeInfo{ -1.1503683f, 1.0f, -1.1917536f, 1.1106125f, { { 1, 0, 0, -0.0315f }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 } } };
                m_eye[1] = EyeInfo{ -1.0f, 1.1503683f, -1.1917536f, 1.1106125f, { { 1, 0, 0, 0.0315f }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 } } };
                ReadHandSettings();

                std::string from;
                const auto manifest = ActiveManifest(from);
                if (manifest.empty()) { a_error = "no active OpenXR runtime (XR_RUNTIME_JSON, or HKLM\\SOFTWARE\\Khronos\\OpenXR\\1 ActiveRuntime)"; return false; }
                const auto library = LibraryPath(manifest, a_error);
                if (library.empty()) { a_error += " (" + Narrow(manifest) + ")"; return false; }
                REX::INFO("openxr: the runtime's manifest '{}' (from {}), its library '{}'", Narrow(manifest), from, Narrow(library));
                m_module = LoadLibraryW(library.c_str());
                if (!m_module) { a_error = std::format("LoadLibrary failed, error {}", GetLastError()); return false; }
                const auto negotiate = reinterpret_cast<PFN_xrNegotiateLoaderRuntimeInterface>(GetProcAddress(m_module, "xrNegotiateLoaderRuntimeInterface"));
                if (!negotiate) { a_error = "the runtime has no xrNegotiateLoaderRuntimeInterface"; return false; }
                XrNegotiateLoaderInfo loader{};
                loader.structType = XR_LOADER_INTERFACE_STRUCT_LOADER_INFO;
                loader.structVersion = XR_LOADER_INFO_STRUCT_VERSION;
                loader.structSize = sizeof loader;
                loader.minInterfaceVersion = 1;
                loader.maxInterfaceVersion = XR_CURRENT_LOADER_RUNTIME_VERSION;
                loader.minApiVersion = XR_MAKE_VERSION(1, 0, 0);
                loader.maxApiVersion = XR_MAKE_VERSION(1, 0x3ff, 0xfff);
                XrNegotiateRuntimeRequest request{};
                request.structType = XR_LOADER_INTERFACE_STRUCT_RUNTIME_REQUEST;
                request.structVersion = XR_RUNTIME_INFO_STRUCT_VERSION;
                request.structSize = sizeof request;
                if (const auto r = negotiate(&loader, &request); XR_FAILED(r) || !request.getInstanceProcAddr) {
                    a_error = std::format("negotiation failed: {}", ResultName(r));
                    return false;
                }
                m_gipa = request.getInstanceProcAddr;
                REX::INFO("openxr: negotiated interface {}, API {}.{}.{}", request.runtimeInterfaceVersion, XR_VERSION_MAJOR(request.runtimeApiVersion),
                    XR_VERSION_MINOR(request.runtimeApiVersion), XR_VERSION_PATCH(request.runtimeApiVersion));

                if (!Load(XR_NULL_HANDLE, "xrEnumerateInstanceExtensionProperties", m_enumExtensions) || !Load(XR_NULL_HANDLE, "xrCreateInstance", m_createInstance)) {
                    a_error = "the runtime is missing its global functions";
                    return false;
                }
                std::uint32_t count = 0;
                m_enumExtensions(nullptr, 0, &count, nullptr);
                std::vector<XrExtensionProperties> extensions(count, XrExtensionProperties{ XR_TYPE_EXTENSION_PROPERTIES });
                m_enumExtensions(nullptr, count, &count, extensions.data());
                std::string names;
                bool d3d11 = false;
                for (const auto& e : extensions) {
                    names += names.empty() ? "" : " ";
                    names += e.extensionName;
                    d3d11 |= std::strcmp(e.extensionName, XR_KHR_D3D11_ENABLE_EXTENSION_NAME) == 0;
                    m_refreshExtension |= std::strcmp(e.extensionName, XR_FB_DISPLAY_REFRESH_RATE_EXTENSION_NAME) == 0;
                }
                REX::INFO("openxr: {} extensions: {}", count, names);
                if (!d3d11) { a_error = "the runtime doesn't offer XR_KHR_D3D11_enable"; return false; }

                std::vector<const char*> enable{ XR_KHR_D3D11_ENABLE_EXTENSION_NAME };
                if (m_refreshExtension) enable.push_back(XR_FB_DISPLAY_REFRESH_RATE_EXTENSION_NAME);
                XrInstanceCreateInfo create{ XR_TYPE_INSTANCE_CREATE_INFO };
                std::strncpy(create.applicationInfo.applicationName, "NGVR", XR_MAX_APPLICATION_NAME_SIZE - 1);
                std::strncpy(create.applicationInfo.engineName, "Fallout 4", XR_MAX_ENGINE_NAME_SIZE - 1);
                create.applicationInfo.applicationVersion = 1;
                create.applicationInfo.apiVersion = XR_MAKE_VERSION(1, 0, 0);
                create.enabledExtensionCount = static_cast<std::uint32_t>(enable.size());
                create.enabledExtensionNames = enable.data();
                if (const auto r = m_createInstance(&create, &m_instance); XR_FAILED(r)) { a_error = std::format("xrCreateInstance: {}", ResultName(r)); return false; }
                if (!LoadInstanceFunctions()) { a_error = "the instance is missing core functions"; Shutdown(); return false; }

                XrInstanceProperties props{ XR_TYPE_INSTANCE_PROPERTIES };
                if (XR_SUCCEEDED(m_getInstanceProperties(m_instance, &props)))
                    REX::INFO("openxr: runtime '{}' {}.{}.{}", props.runtimeName, XR_VERSION_MAJOR(props.runtimeVersion), XR_VERSION_MINOR(props.runtimeVersion), XR_VERSION_PATCH(props.runtimeVersion));
                XrSystemGetInfo sys{ XR_TYPE_SYSTEM_GET_INFO };
                sys.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
                if (const auto r = m_getSystem(m_instance, &sys, &m_system); XR_FAILED(r)) { a_error = std::format("xrGetSystem: {} (no headset?)", ResultName(r)); Shutdown(); return false; }
                XrSystemProperties sp{ XR_TYPE_SYSTEM_PROPERTIES };
                m_getSystemProperties(m_instance, m_system, &sp);
                XrViewConfigurationView views[2]{ { XR_TYPE_VIEW_CONFIGURATION_VIEW }, { XR_TYPE_VIEW_CONFIGURATION_VIEW } };
                std::uint32_t viewCount = 0;
                if (const auto r = m_enumViewConfigViews(m_instance, m_system, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 2, &viewCount, views); XR_FAILED(r) || viewCount != 2) {
                    a_error = std::format("no stereo view configuration: {}", ResultName(r));
                    Shutdown();
                    return false;
                }
                m_width = views[0].recommendedImageRectWidth;
                m_height = views[0].recommendedImageRectHeight;
                REX::INFO("openxr: '{}' (vendor {}); {}x{} per eye recommended, {}x{} at most; hands from the {} pose, moved {:.3f} {:.3f} {:.3f} m, turned {:.1f} {:.1f} {:.1f} degrees ([VR] sOpenXRHandPose, sOpenXRHandOffset)",
                    sp.systemName, sp.vendorId, m_width, m_height, views[0].maxImageRectWidth, views[0].maxImageRectHeight, m_useAim ? "aim" : "grip",
                    m_offset[0], m_offset[1], m_offset[2], m_offset[3], m_offset[4], m_offset[5]);
                return true;
            }

            // Closed while other threads may be in a call ([VR] bShutdownOnQuit): WaitFrame and Submit hold m_live shared, so the session
            // ends between them, and those after find no instance.
            void Shutdown() override
            {
                std::unique_lock live(m_live);
                DestroySession();
                if (m_instance != XR_NULL_HANDLE && m_destroyInstance) m_destroyInstance(m_instance);
                m_instance = XR_NULL_HANDLE;
            }

            void RecommendedSize(std::uint32_t& a_w, std::uint32_t& a_h) const override { a_w = m_width; a_h = m_height; }
            const EyeInfo& Eye(int a_index) const override { return m_eye[a_index & 1]; }
            float RefreshHz() const override { return m_hz; }
            const char* Name() const override { return "openxr"; }
            std::string ControllerType() const override
            {
                std::scoped_lock l(m_profileMutex);
                return m_profile;
            }

            Frame WaitFrame() override
            {
                Frame out;
                std::shared_lock live(m_live);
                if (m_instance == XR_NULL_HANDLE) return out;
                PollEvents();
                out.headsetOff = m_state != XR_SESSION_STATE_VISIBLE && m_state != XR_SESSION_STATE_FOCUSED;
                if (!m_running) {
                    headset::ApplyFakeInput(out);
                    headset::HoldHeadWhenOff(out);
                    return out;
                }
                if (m_frameBegun) EndFrame(nullptr);   // the last frame had no Submit
                XrFrameState state{ XR_TYPE_FRAME_STATE };
                XrFrameWaitInfo wait{ XR_TYPE_FRAME_WAIT_INFO };
                if (const auto r = m_waitFrame(m_session, &wait, &state); XR_FAILED(r)) {
                    if (m_errors++ < 10) REX::WARN("openxr: xrWaitFrame {}", ResultName(r));
                    return out;
                }
                XrFrameBeginInfo begin{ XR_TYPE_FRAME_BEGIN_INFO };
                if (const auto r = m_beginFrame(m_session, &begin); XR_FAILED(r)) {
                    if (m_errors++ < 10) REX::WARN("openxr: xrBeginFrame {}", ResultName(r));
                    return out;
                }
                m_frameBegun = true;
                m_displayTime = state.predictedDisplayTime;
                m_shouldRender = state.shouldRender == XR_TRUE;

                // The eyes in the head's space (their offsets and angles), then in the play space for the layer.
                XrViewLocateInfo locate{ XR_TYPE_VIEW_LOCATE_INFO };
                locate.viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
                locate.displayTime = m_displayTime;
                locate.space = m_viewSpace;
                XrViewState viewState{ XR_TYPE_VIEW_STATE };
                XrView views[2]{ { XR_TYPE_VIEW }, { XR_TYPE_VIEW } };
                std::uint32_t n = 0;
                if (XR_SUCCEEDED(m_locateViews(m_session, &locate, &viewState, 2, &n, views)) && n == 2) {
                    for (int i = 0; i < 2; ++i) {
                        const auto now = EyeFrom(views[i].fov, views[i].pose);
                        if (std::memcmp(&now, &m_eye[i], sizeof now) != 0) {
                            m_eye[i] = now;
                            if (m_eyeLogs++ < 8)
                                REX::INFO("openxr: {} eye now l {:.4f} r {:.4f} t {:.4f} b {:.4f}, offset x {:.4f} m", i == 0 ? "left" : "right", now.left, now.right, now.top, now.bottom, now.toHead[0][3]);
                        }
                    }
                }
                locate.space = m_playSpace;
                m_viewsValid = XR_SUCCEEDED(m_locateViews(m_session, &locate, &viewState, 2, &n, m_layerViews)) && n == 2 &&
                    (viewState.viewStateFlags & XR_VIEW_STATE_ORIENTATION_VALID_BIT) != 0;

                XrSpaceLocation head{ XR_TYPE_SPACE_LOCATION };
                if (XR_SUCCEEDED(m_locateSpace(m_viewSpace, m_playSpace, m_displayTime, &head)))
                    out.head = ToPose(head.pose, (head.locationFlags & XR_SPACE_LOCATION_ORIENTATION_VALID_BIT) != 0);
                ReadControllers(out);
                if (m_frames++ == 0 || m_frames % 3600 == 0)
                    REX::INFO("openxr: controllers left {} right {}", out.hand[0].tracked ? "tracked" : "-", out.hand[1].tracked ? "tracked" : "-");
                headset::ApplyFakeInput(out);
                headset::HoldHeadWhenOff(out);
                return out;
            }

            bool Submit(ID3D11Texture2D* a_left, ID3D11Texture2D* a_right, bool a_linear) override
            {
                std::shared_lock live(m_live);
                if (m_instance == XR_NULL_HANDLE || !a_left || !a_right) return false;
                if (m_session == XR_NULL_HANDLE) {
                    if (!m_sessionFailed) MakeSession(a_left);
                    return false;
                }
                if (!m_frameBegun) return false;
                if (!m_shouldRender || !m_viewsValid || !Swapchains(a_left, a_linear)) { EndFrame(nullptr); return false; }
                XrCompositionLayerProjectionView views[2]{};
                ID3D11Texture2D* eyes[2]{ a_left, a_right };
                for (int i = 0; i < 2; ++i) {
                    auto& sc = m_swapchain[i];
                    std::uint32_t index = 0;
                    XrSwapchainImageAcquireInfo acquire{ XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO };
                    if (XR_FAILED(m_acquireImage(sc.handle, &acquire, &index))) { EndFrame(nullptr); return false; }
                    XrSwapchainImageWaitInfo wait{ XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO };
                    wait.timeout = XR_INFINITE_DURATION;
                    m_waitImage(sc.handle, &wait);
                    m_context->CopySubresourceRegion(sc.images[index], 0, 0, 0, 0, eyes[i], 0, nullptr);
                    XrSwapchainImageReleaseInfo release{ XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO };
                    m_releaseImage(sc.handle, &release);
                    views[i].type = XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW;
                    views[i].pose = m_layerViews[i].pose;
                    views[i].fov = m_layerViews[i].fov;
                    views[i].subImage.swapchain = sc.handle;
                    views[i].subImage.imageRect = { { 0, 0 }, { static_cast<std::int32_t>(sc.width), static_cast<std::int32_t>(sc.height) } };
                }
                XrCompositionLayerProjection layer{ XR_TYPE_COMPOSITION_LAYER_PROJECTION };
                layer.space = m_playSpace;
                layer.viewCount = 2;
                layer.views = views;
                return EndFrame(&layer);
            }

            void Haptic(int a_hand, float a_seconds, float a_strength) override
            {
                std::scoped_lock l(m_hapticMutex);   // any thread: not while DestroySession takes the session away
                if (a_hand < 0 || a_hand > 1 || !m_running || m_haptic == XR_NULL_HANDLE || m_session == XR_NULL_HANDLE) return;
                XrHapticActionInfo info{ XR_TYPE_HAPTIC_ACTION_INFO };
                info.action = m_haptic;
                info.subactionPath = m_handPath[a_hand];
                XrHapticVibration v{ XR_TYPE_HAPTIC_VIBRATION };
                v.duration = static_cast<XrDuration>((std::max)(a_seconds, 0.0f) * 1e9f);
                v.frequency = XR_FREQUENCY_UNSPECIFIED;
                v.amplitude = std::clamp(a_strength, 0.0f, 1.0f);
                m_applyHaptic(m_session, &info, reinterpret_cast<const XrHapticBaseHeader*>(&v));
            }

        private:
            std::shared_mutex m_live;   // Shutdown against WaitFrame and Submit on other threads
            template <class F>
            bool Load(XrInstance a_instance, const char* a_name, F& a_out)
            {
                PFN_xrVoidFunction f = nullptr;
                if (!m_gipa || XR_FAILED(m_gipa(a_instance, a_name, &f)) || !f) {
                    REX::WARN("openxr: the runtime has no {}", a_name);
                    return false;
                }
                a_out = reinterpret_cast<F>(f);
                return true;
            }

            bool LoadInstanceFunctions()
            {
                bool ok = true;
                ok &= Load(m_instance, "xrDestroyInstance", m_destroyInstance);
                ok &= Load(m_instance, "xrGetInstanceProperties", m_getInstanceProperties);
                ok &= Load(m_instance, "xrGetSystem", m_getSystem);
                ok &= Load(m_instance, "xrGetSystemProperties", m_getSystemProperties);
                ok &= Load(m_instance, "xrEnumerateViewConfigurationViews", m_enumViewConfigViews);
                ok &= Load(m_instance, "xrGetD3D11GraphicsRequirementsKHR", m_getD3D11Requirements);
                ok &= Load(m_instance, "xrCreateSession", m_createSession);
                ok &= Load(m_instance, "xrDestroySession", m_destroySession);
                ok &= Load(m_instance, "xrBeginSession", m_beginSession);
                ok &= Load(m_instance, "xrEndSession", m_endSession);
                ok &= Load(m_instance, "xrPollEvent", m_pollEvent);
                ok &= Load(m_instance, "xrCreateReferenceSpace", m_createReferenceSpace);
                ok &= Load(m_instance, "xrEnumerateReferenceSpaces", m_enumReferenceSpaces);
                ok &= Load(m_instance, "xrDestroySpace", m_destroySpace);
                ok &= Load(m_instance, "xrLocateSpace", m_locateSpace);
                ok &= Load(m_instance, "xrLocateViews", m_locateViews);
                ok &= Load(m_instance, "xrWaitFrame", m_waitFrame);
                ok &= Load(m_instance, "xrBeginFrame", m_beginFrame);
                ok &= Load(m_instance, "xrEndFrame", m_endFrame);
                ok &= Load(m_instance, "xrEnumerateSwapchainFormats", m_enumSwapchainFormats);
                ok &= Load(m_instance, "xrCreateSwapchain", m_createSwapchain);
                ok &= Load(m_instance, "xrDestroySwapchain", m_destroySwapchain);
                ok &= Load(m_instance, "xrEnumerateSwapchainImages", m_enumSwapchainImages);
                ok &= Load(m_instance, "xrAcquireSwapchainImage", m_acquireImage);
                ok &= Load(m_instance, "xrWaitSwapchainImage", m_waitImage);
                ok &= Load(m_instance, "xrReleaseSwapchainImage", m_releaseImage);
                ok &= Load(m_instance, "xrStringToPath", m_stringToPath);
                ok &= Load(m_instance, "xrCreateActionSet", m_createActionSet);
                ok &= Load(m_instance, "xrCreateAction", m_createAction);
                ok &= Load(m_instance, "xrSuggestInteractionProfileBindings", m_suggestBindings);
                Load(m_instance, "xrGetCurrentInteractionProfile", m_getProfile);   // for [Prompts] sController=auto: not needed to run
                Load(m_instance, "xrPathToString", m_pathToString);
                ok &= Load(m_instance, "xrAttachSessionActionSets", m_attachActionSets);
                ok &= Load(m_instance, "xrCreateActionSpace", m_createActionSpace);
                ok &= Load(m_instance, "xrSyncActions", m_syncActions);
                ok &= Load(m_instance, "xrGetActionStateBoolean", m_getBoolean);
                ok &= Load(m_instance, "xrGetActionStateFloat", m_getFloat);
                ok &= Load(m_instance, "xrGetActionStateVector2f", m_getVector2);
                ok &= Load(m_instance, "xrApplyHapticFeedback", m_applyHaptic);
                if (m_refreshExtension) Load(m_instance, "xrGetDisplayRefreshRateFB", m_getRefreshRate);
                return ok;
            }

            // [VR] sOpenXRHandPose (grip or aim) and sOpenXRHandOffset: metres right, up and back, then degrees up, left and rolled right,
            // in the controller's own axes.
            void ReadHandSettings()
            {
                const auto& s = GetSettings();
                m_useAim = s.openxrHandPose == "aim";
                std::string_view rest = s.openxrHandOffset;
                for (int i = 0; i < 6 && !rest.empty(); ++i) {
                    const auto comma = rest.find(',');
                    float v = 0;
                    if (config::parseFloat(config::trim(rest.substr(0, comma)), v)) m_offset[i] = v;
                    rest.remove_prefix(comma == std::string_view::npos ? rest.size() : comma + 1);
                }
                const auto turn = math::Mul(math::Mul(math::RotX(math::Rad(m_offset[3])), math::RotY(math::Rad(m_offset[4]))), math::RotZ(-math::Rad(m_offset[5])));
                m_offsetRot = turn;
            }

            XrPath Path(const char* a_text)
            {
                XrPath p = XR_NULL_PATH;
                m_stringToPath(m_instance, a_text, &p);
                return p;
            }

            XrAction MakeAction(const char* a_name, const char* a_label, XrActionType a_type)
            {
                XrActionCreateInfo info{ XR_TYPE_ACTION_CREATE_INFO };
                std::strncpy(info.actionName, a_name, XR_MAX_ACTION_NAME_SIZE - 1);
                std::strncpy(info.localizedActionName, a_label, XR_MAX_LOCALIZED_ACTION_NAME_SIZE - 1);
                info.actionType = a_type;
                info.countSubactionPaths = 2;
                info.subactionPaths = m_handPath;
                XrAction a = XR_NULL_HANDLE;
                if (const auto r = m_createAction(m_actionSet, &info, &a); XR_FAILED(r)) REX::WARN("openxr: action {}: {}", a_name, ResultName(r));
                return a;
            }

            // Touch, Index and the simple controller: each control as OpenVR's legacy state gave it (HeadsetOpenVR.cpp ReadController).
            void MakeActions()
            {
                XrActionSetCreateInfo set{ XR_TYPE_ACTION_SET_CREATE_INFO };
                std::strncpy(set.actionSetName, "ngvr", XR_MAX_ACTION_SET_NAME_SIZE - 1);
                std::strncpy(set.localizedActionSetName, "NGVR", XR_MAX_LOCALIZED_ACTION_SET_NAME_SIZE - 1);
                if (XR_FAILED(m_createActionSet(m_instance, &set, &m_actionSet))) { REX::WARN("openxr: no action set"); return; }
                m_handPath[0] = Path("/user/hand/left");
                m_handPath[1] = Path("/user/hand/right");
                m_pose = MakeAction("hand_pose", "Hand pose", XR_ACTION_TYPE_POSE_INPUT);
                m_trigger = MakeAction("trigger", "Trigger", XR_ACTION_TYPE_FLOAT_INPUT);
                m_squeeze = MakeAction("grip", "Grip", XR_ACTION_TYPE_FLOAT_INPUT);
                m_stick = MakeAction("stick", "Stick", XR_ACTION_TYPE_VECTOR2F_INPUT);
                m_stickClick = MakeAction("stick_click", "Stick click", XR_ACTION_TYPE_BOOLEAN_INPUT);
                m_stickTouch = MakeAction("stick_touch", "Stick touch", XR_ACTION_TYPE_BOOLEAN_INPUT);
                m_triggerTouch = MakeAction("trigger_touch", "Trigger touch", XR_ACTION_TYPE_BOOLEAN_INPUT);
                m_a = MakeAction("a", "A or X", XR_ACTION_TYPE_BOOLEAN_INPUT);
                m_b = MakeAction("b", "B or Y", XR_ACTION_TYPE_BOOLEAN_INPUT);
                m_aTouch = MakeAction("a_touch", "A or X touch", XR_ACTION_TYPE_BOOLEAN_INPUT);
                m_bTouch = MakeAction("b_touch", "B or Y touch", XR_ACTION_TYPE_BOOLEAN_INPUT);
                m_menu = MakeAction("menu", "Menu", XR_ACTION_TYPE_BOOLEAN_INPUT);
                m_haptic = MakeAction("haptic", "Haptic", XR_ACTION_TYPE_VIBRATION_OUTPUT);
                const char* pose = m_useAim ? "input/aim/pose" : "input/grip/pose";

                struct B { XrAction action; const char* left; const char* right; };
                const auto suggest = [&](const char* a_profile, std::initializer_list<B> a_list) {
                    std::vector<XrActionSuggestedBinding> bindings;
                    for (const auto& b : a_list) {
                        if (b.action == XR_NULL_HANDLE) continue;
                        if (b.left) bindings.push_back({ b.action, Path((std::string("/user/hand/left/") + b.left).c_str()) });
                        if (b.right) bindings.push_back({ b.action, Path((std::string("/user/hand/right/") + b.right).c_str()) });
                    }
                    XrInteractionProfileSuggestedBinding s{ XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING };
                    s.interactionProfile = Path(a_profile);
                    s.countSuggestedBindings = static_cast<std::uint32_t>(bindings.size());
                    s.suggestedBindings = bindings.data();
                    const auto r = m_suggestBindings(m_instance, &s);
                    REX::INFO("openxr: {} bindings for {}: {}", bindings.size(), a_profile, ResultName(r));
                };
                suggest("/interaction_profiles/oculus/touch_controller", {
                    { m_pose, pose, pose }, { m_trigger, "input/trigger/value", "input/trigger/value" }, { m_squeeze, "input/squeeze/value", "input/squeeze/value" },
                    { m_stick, "input/thumbstick", "input/thumbstick" }, { m_stickClick, "input/thumbstick/click", "input/thumbstick/click" },
                    { m_stickTouch, "input/thumbstick/touch", "input/thumbstick/touch" }, { m_triggerTouch, "input/trigger/touch", "input/trigger/touch" },
                    { m_a, "input/x/click", "input/a/click" }, { m_b, "input/y/click", "input/b/click" },
                    { m_aTouch, "input/x/touch", "input/a/touch" }, { m_bTouch, "input/y/touch", "input/b/touch" },
                    { m_menu, "input/menu/click", nullptr }, { m_haptic, "output/haptic", "output/haptic" } });
                suggest("/interaction_profiles/valve/index_controller", {
                    { m_pose, pose, pose }, { m_trigger, "input/trigger/value", "input/trigger/value" }, { m_squeeze, "input/squeeze/value", "input/squeeze/value" },
                    { m_stick, "input/thumbstick", "input/thumbstick" }, { m_stickClick, "input/thumbstick/click", "input/thumbstick/click" },
                    { m_stickTouch, "input/thumbstick/touch", "input/thumbstick/touch" }, { m_triggerTouch, "input/trigger/touch", "input/trigger/touch" },
                    { m_a, "input/a/click", "input/a/click" }, { m_b, "input/b/click", "input/b/click" },
                    { m_aTouch, "input/a/touch", "input/a/touch" }, { m_bTouch, "input/b/touch", "input/b/touch" },
                    { m_haptic, "output/haptic", "output/haptic" } });
                // Vive's wands as OpenVR's legacy input has them: the menu button is B, the pad is the stick and its click the stick's.
                suggest("/interaction_profiles/htc/vive_controller", {
                    { m_pose, pose, pose }, { m_trigger, "input/trigger/value", "input/trigger/value" }, { m_squeeze, "input/squeeze/click", "input/squeeze/click" },
                    { m_stick, "input/trackpad", "input/trackpad" }, { m_stickClick, "input/trackpad/click", "input/trackpad/click" },
                    { m_stickTouch, "input/trackpad/touch", "input/trackpad/touch" }, { m_b, "input/menu/click", "input/menu/click" },
                    { m_haptic, "output/haptic", "output/haptic" } });
                suggest("/interaction_profiles/khr/simple_controller", {
                    { m_pose, pose, pose }, { m_trigger, "input/select/click", "input/select/click" }, { m_menu, "input/menu/click", "input/menu/click" },
                    { m_haptic, "output/haptic", "output/haptic" } });
            }

            void MakeSession(ID3D11Texture2D* a_texture)
            {
                ID3D11Device* device = nullptr;
                a_texture->GetDevice(&device);
                if (!device) { m_sessionFailed = true; REX::ERROR("openxr: the eye texture has no device"); return; }
                XrGraphicsRequirementsD3D11KHR req{ XR_TYPE_GRAPHICS_REQUIREMENTS_D3D11_KHR };
                m_getD3D11Requirements(m_instance, m_system, &req);   // the spec wants it asked before xrCreateSession
                REX::INFO("openxr: the runtime wants adapter {:08X}{:08X}, feature level {:#x} at least; the game's is level {:#x}", static_cast<std::uint32_t>(req.adapterLuid.HighPart),
                    static_cast<std::uint32_t>(req.adapterLuid.LowPart), static_cast<unsigned>(req.minFeatureLevel), static_cast<unsigned>(device->GetFeatureLevel()));
                XrGraphicsBindingD3D11KHR binding{ XR_TYPE_GRAPHICS_BINDING_D3D11_KHR };
                binding.device = device;
                XrSessionCreateInfo info{ XR_TYPE_SESSION_CREATE_INFO };
                info.next = &binding;
                info.systemId = m_system;
                if (const auto r = m_createSession(m_instance, &info, &m_session); XR_FAILED(r)) {
                    m_sessionFailed = true;
                    device->Release();
                    REX::ERROR("openxr: xrCreateSession: {}", ResultName(r));
                    return;
                }
                device->GetImmediateContext(&m_context);
                device->Release();

                std::uint32_t n = 0;
                m_enumReferenceSpaces(m_session, 0, &n, nullptr);
                std::vector<XrReferenceSpaceType> spaces(n);
                m_enumReferenceSpaces(m_session, n, &n, spaces.data());
                const bool stage = GetSettings().openxrSpace != "local" && std::ranges::find(spaces, XR_REFERENCE_SPACE_TYPE_STAGE) != spaces.end();
                XrReferenceSpaceCreateInfo space{ XR_TYPE_REFERENCE_SPACE_CREATE_INFO };
                space.poseInReferenceSpace.orientation.w = 1;
                space.referenceSpaceType = stage ? XR_REFERENCE_SPACE_TYPE_STAGE : XR_REFERENCE_SPACE_TYPE_LOCAL;
                m_createReferenceSpace(m_session, &space, &m_playSpace);
                space.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_VIEW;
                m_createReferenceSpace(m_session, &space, &m_viewSpace);
                REX::INFO("openxr: session made; the play space is {} ([VR] sOpenXRSpace)", stage ? "STAGE, the floor at 0" : "LOCAL");

                MakeActions();
                if (m_actionSet != XR_NULL_HANDLE) {
                    XrSessionActionSetsAttachInfo attach{ XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO };
                    attach.countActionSets = 1;
                    attach.actionSets = &m_actionSet;
                    if (const auto r = m_attachActionSets(m_session, &attach); XR_FAILED(r)) REX::WARN("openxr: xrAttachSessionActionSets {}", ResultName(r));
                    for (int i = 0; i < 2; ++i) {
                        XrActionSpaceCreateInfo as{ XR_TYPE_ACTION_SPACE_CREATE_INFO };
                        as.action = m_pose;
                        as.subactionPath = m_handPath[i];
                        as.poseInActionSpace.orientation.w = 1;
                        m_createActionSpace(m_session, &as, &m_handSpace[i]);
                    }
                }
                if (m_getRefreshRate) {
                    float hz = 0;
                    if (XR_SUCCEEDED(m_getRefreshRate(m_session, &hz)) && hz > 0) m_hz = hz;
                }
                REX::INFO("openxr: {} Hz", m_hz);
            }

            void DestroySession()
            {
                std::scoped_lock l(m_hapticMutex);
                for (auto& sc : m_swapchain) {
                    if (sc.handle != XR_NULL_HANDLE) m_destroySwapchain(sc.handle);
                    sc = {};
                }
                for (auto& s : m_handSpace) {
                    if (s != XR_NULL_HANDLE) m_destroySpace(s);
                    s = XR_NULL_HANDLE;
                }
                if (m_playSpace != XR_NULL_HANDLE) m_destroySpace(m_playSpace);
                if (m_viewSpace != XR_NULL_HANDLE) m_destroySpace(m_viewSpace);
                m_playSpace = m_viewSpace = XR_NULL_HANDLE;
                if (m_session != XR_NULL_HANDLE) m_destroySession(m_session);
                m_session = XR_NULL_HANDLE;
                if (m_context) { m_context->Release(); m_context = nullptr; }
                m_running = m_frameBegun = false;
            }

            // [Prompts] sController=auto: the interaction profile the runtime has bound for the right hand (the left's if none), as it
            // says it changed. The bound one: a runtime may bind a suggested profile for controllers it emulates it with.
            void ReadProfile()
            {
                if (!m_getProfile || !m_pathToString || m_session == XR_NULL_HANDLE) return;
                std::string found;
                for (const char* hand : { "/user/hand/right", "/user/hand/left" }) {
                    XrInteractionProfileState state{ XR_TYPE_INTERACTION_PROFILE_STATE };
                    if (XR_FAILED(m_getProfile(m_session, Path(hand), &state)) || state.interactionProfile == XR_NULL_PATH) continue;
                    char text[XR_MAX_PATH_LENGTH]{};
                    std::uint32_t n = 0;
                    if (XR_SUCCEEDED(m_pathToString(m_instance, state.interactionProfile, sizeof text, &n, text))) { found = text; break; }
                }
                REX::INFO("openxr: the controllers' interaction profile is '{}'", found);
                std::scoped_lock l(m_profileMutex);
                m_profile = found;
            }
            mutable std::mutex m_profileMutex;
            std::string        m_profile;

            void PollEvents()
            {
                XrEventDataBuffer e{ XR_TYPE_EVENT_DATA_BUFFER };
                while (m_pollEvent(m_instance, &e) == XR_SUCCESS) {
                    if (e.type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) {
                        const auto& changed = *reinterpret_cast<const XrEventDataSessionStateChanged*>(&e);
                        REX::INFO("openxr: session state {} (was {}): 1 idle, 2 ready, 3 synchronized, 4 visible, 5 focused, 6 stopping, 7 loss pending, 8 exiting",
                            static_cast<int>(changed.state), static_cast<int>(m_state));
                        m_state = changed.state;
                        if (m_state == XR_SESSION_STATE_READY && !m_running) {
                            XrSessionBeginInfo begin{ XR_TYPE_SESSION_BEGIN_INFO };
                            begin.primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
                            const auto r = m_beginSession(m_session, &begin);
                            m_running = XR_SUCCEEDED(r);
                            REX::INFO("openxr: xrBeginSession {}", ResultName(r));
                        } else if (m_state == XR_SESSION_STATE_STOPPING && m_running) {
                            if (m_frameBegun) EndFrame(nullptr);
                            m_endSession(m_session);
                            m_running = false;
                        } else if (m_state == XR_SESSION_STATE_EXITING || m_state == XR_SESSION_STATE_LOSS_PENDING) {
                            DestroySession();
                            m_sessionFailed = true;   // not made again: a lost runtime is a restart of the game
                        }
                    } else if (e.type == XR_TYPE_EVENT_DATA_INTERACTION_PROFILE_CHANGED) {
                        ReadProfile();
                    } else if (e.type == XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING) {
                        REX::WARN("openxr: the runtime is going away");
                    }
                    e = XrEventDataBuffer{ XR_TYPE_EVENT_DATA_BUFFER };
                }
            }

            bool EndFrame(const XrCompositionLayerProjection* a_layer)
            {
                const XrCompositionLayerBaseHeader* layers[1]{ reinterpret_cast<const XrCompositionLayerBaseHeader*>(a_layer) };
                XrFrameEndInfo end{ XR_TYPE_FRAME_END_INFO };
                end.displayTime = m_displayTime;
                end.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
                end.layerCount = a_layer ? 1 : 0;
                end.layers = a_layer ? layers : nullptr;
                m_frameBegun = false;
                const auto r = m_endFrame(m_session, &end);
                if (XR_FAILED(r) && m_errors++ < 10) REX::WARN("openxr: xrEndFrame {}", ResultName(r));
                return XR_SUCCEEDED(r) && a_layer;
            }

            // One swapchain an eye, the eye texture's size, in the sRGB form of its 8-bit format so the runtime reads the game's
            // gamma-encoded colour as it is, or the float format itself for a linear texture. Made again if the size changes.
            bool Swapchains(ID3D11Texture2D* a_eye, bool a_linear)
            {
                D3D11_TEXTURE2D_DESC d{};
                a_eye->GetDesc(&d);
                if (m_swapchain[0].handle != XR_NULL_HANDLE && m_swapchain[0].width == d.Width && m_swapchain[0].height == d.Height && m_sourceFormat == d.Format) return true;
                if (m_swapchainFailed && m_sourceFormat == d.Format) return false;
                for (auto& sc : m_swapchain) {
                    if (sc.handle != XR_NULL_HANDLE) m_destroySwapchain(sc.handle);
                    sc = {};
                }
                m_sourceFormat = d.Format;
                std::uint32_t n = 0;
                m_enumSwapchainFormats(m_session, 0, &n, nullptr);
                std::vector<std::int64_t> formats(n);
                m_enumSwapchainFormats(m_session, n, &n, formats.data());
                DXGI_FORMAT want = DXGI_FORMAT_UNKNOWN;
                switch (d.Format) {
                case DXGI_FORMAT_R8G8B8A8_TYPELESS: case DXGI_FORMAT_R8G8B8A8_UNORM: case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB: want = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; break;
                case DXGI_FORMAT_B8G8R8A8_TYPELESS: case DXGI_FORMAT_B8G8R8A8_UNORM: case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB: want = DXGI_FORMAT_B8G8R8A8_UNORM_SRGB; break;
                default: want = a_linear ? d.Format : DXGI_FORMAT_UNKNOWN; break;
                }
                if (want == DXGI_FORMAT_UNKNOWN || std::ranges::find(formats, static_cast<std::int64_t>(want)) == formats.end()) {
                    m_swapchainFailed = true;
                    REX::ERROR("openxr: no swapchain format to copy an eye of format {} into ({} offered)", static_cast<int>(d.Format), n);
                    return false;
                }
                for (int i = 0; i < 2; ++i) {
                    XrSwapchainCreateInfo info{ XR_TYPE_SWAPCHAIN_CREATE_INFO };
                    info.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT;
                    info.format = want;
                    info.sampleCount = 1;
                    info.width = d.Width;
                    info.height = d.Height;
                    info.faceCount = 1;
                    info.arraySize = 1;
                    info.mipCount = 1;
                    auto& sc = m_swapchain[i];
                    if (const auto r = m_createSwapchain(m_session, &info, &sc.handle); XR_FAILED(r)) {
                        m_swapchainFailed = true;
                        REX::ERROR("openxr: xrCreateSwapchain {}x{} format {}: {}", d.Width, d.Height, static_cast<int>(want), ResultName(r));
                        return false;
                    }
                    std::uint32_t count = 0;
                    m_enumSwapchainImages(sc.handle, 0, &count, nullptr);
                    std::vector<XrSwapchainImageD3D11KHR> images(count, XrSwapchainImageD3D11KHR{ XR_TYPE_SWAPCHAIN_IMAGE_D3D11_KHR });
                    m_enumSwapchainImages(sc.handle, count, &count, reinterpret_cast<XrSwapchainImageBaseHeader*>(images.data()));
                    for (const auto& im : images) sc.images.push_back(im.texture);
                    sc.width = d.Width;
                    sc.height = d.Height;
                }
                m_swapchainFailed = false;
                REX::INFO("openxr: two swapchains {}x{}, format {} for the eyes' {}, {} images each", d.Width, d.Height, static_cast<int>(want), static_cast<int>(d.Format), m_swapchain[0].images.size());
                return true;
            }

            void ReadControllers(Frame& a_out)
            {
                if (m_actionSet == XR_NULL_HANDLE) return;
                XrActiveActionSet active{ m_actionSet, XR_NULL_PATH };
                XrActionsSyncInfo sync{ XR_TYPE_ACTIONS_SYNC_INFO };
                sync.countActiveActionSets = 1;
                sync.activeActionSets = &active;
                if (XR_FAILED(m_syncActions(m_session, &sync))) return;   // XR_SESSION_NOT_FOCUSED is a success code
                for (int i = 0; i < 2; ++i) {
                    auto& c = a_out.hand[i];
                    XrSpaceLocation where{ XR_TYPE_SPACE_LOCATION };
                    if (m_handSpace[i] != XR_NULL_HANDLE && XR_SUCCEEDED(m_locateSpace(m_handSpace[i], m_playSpace, m_displayTime, &where))) {
                        const bool valid = (where.locationFlags & XR_SPACE_LOCATION_ORIENTATION_VALID_BIT) && (where.locationFlags & XR_SPACE_LOCATION_POSITION_VALID_BIT);
                        c.pose = ToPose(where.pose, valid);
                        if (valid) Offset(c.pose);
                        c.tracked = valid;
                    }
                    const auto on = [&](XrAction a) {
                        if (a == XR_NULL_HANDLE) return false;
                        XrActionStateGetInfo g{ XR_TYPE_ACTION_STATE_GET_INFO };
                        g.action = a;
                        g.subactionPath = m_handPath[i];
                        XrActionStateBoolean s{ XR_TYPE_ACTION_STATE_BOOLEAN };
                        return XR_SUCCEEDED(m_getBoolean(m_session, &g, &s)) && s.isActive && s.currentState;
                    };
                    const auto value = [&](XrAction a) {
                        if (a == XR_NULL_HANDLE) return 0.0f;
                        XrActionStateGetInfo g{ XR_TYPE_ACTION_STATE_GET_INFO };
                        g.action = a;
                        g.subactionPath = m_handPath[i];
                        XrActionStateFloat s{ XR_TYPE_ACTION_STATE_FLOAT };
                        return XR_SUCCEEDED(m_getFloat(m_session, &g, &s)) && s.isActive ? s.currentState : 0.0f;
                    };
                    c.trigger = value(m_trigger);
                    c.grip = value(m_squeeze);
                    if (m_stick != XR_NULL_HANDLE) {
                        XrActionStateGetInfo g{ XR_TYPE_ACTION_STATE_GET_INFO };
                        g.action = m_stick;
                        g.subactionPath = m_handPath[i];
                        XrActionStateVector2f s{ XR_TYPE_ACTION_STATE_VECTOR2F };
                        if (XR_SUCCEEDED(m_getVector2(m_session, &g, &s)) && s.isActive) { c.stickX = s.currentState.x; c.stickY = s.currentState.y; }
                    }
                    // As OpenVR's legacy state: the trigger and grip pressed past their click points, the rest as their clicks.
                    if (on(m_a)) c.buttons |= kA;
                    if (on(m_b)) c.buttons |= kB;
                    if (c.grip > 0.75f) c.buttons |= kGrip;
                    if (c.trigger > 0.75f) c.buttons |= kTrigger;
                    if (on(m_stickClick)) c.buttons |= kStickClick;
                    if (on(m_menu)) c.buttons |= kMenu;
                    if (on(m_stickTouch)) c.buttons |= kStickTouch;
                    if (on(m_triggerTouch)) c.buttons |= kTriggerTouch;
                    if (on(m_aTouch)) c.buttons |= kATouch;
                    if (on(m_bTouch)) c.buttons |= kBTouch;
                }
            }

            void Offset(Pose& a_p) const
            {
                math::Mat3 r;
                for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) r.m[i][j] = a_p.rot[i][j];
                const auto moved = math::Mul(r, math::Vec3{ m_offset[0], m_offset[1], m_offset[2] });
                a_p.pos[0] += moved.x; a_p.pos[1] += moved.y; a_p.pos[2] += moved.z;
                const auto turned = math::Mul(r, m_offsetRot);
                for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) a_p.rot[i][j] = turned.m[i][j];
            }

            struct Swapchain
            {
                XrSwapchain handle = XR_NULL_HANDLE;
                std::vector<ID3D11Texture2D*> images;
                std::uint32_t width = 0, height = 0;
            };

            HMODULE m_module = nullptr;
            PFN_xrGetInstanceProcAddr m_gipa = nullptr;
            PFN_xrEnumerateInstanceExtensionProperties m_enumExtensions = nullptr;
            PFN_xrCreateInstance m_createInstance = nullptr;
            PFN_xrDestroyInstance m_destroyInstance = nullptr;
            PFN_xrGetInstanceProperties m_getInstanceProperties = nullptr;
            PFN_xrGetSystem m_getSystem = nullptr;
            PFN_xrGetSystemProperties m_getSystemProperties = nullptr;
            PFN_xrEnumerateViewConfigurationViews m_enumViewConfigViews = nullptr;
            PFN_xrGetD3D11GraphicsRequirementsKHR m_getD3D11Requirements = nullptr;
            PFN_xrCreateSession m_createSession = nullptr;
            PFN_xrDestroySession m_destroySession = nullptr;
            PFN_xrBeginSession m_beginSession = nullptr;
            PFN_xrEndSession m_endSession = nullptr;
            PFN_xrPollEvent m_pollEvent = nullptr;
            PFN_xrCreateReferenceSpace m_createReferenceSpace = nullptr;
            PFN_xrEnumerateReferenceSpaces m_enumReferenceSpaces = nullptr;
            PFN_xrDestroySpace m_destroySpace = nullptr;
            PFN_xrLocateSpace m_locateSpace = nullptr;
            PFN_xrLocateViews m_locateViews = nullptr;
            PFN_xrWaitFrame m_waitFrame = nullptr;
            PFN_xrBeginFrame m_beginFrame = nullptr;
            PFN_xrEndFrame m_endFrame = nullptr;
            PFN_xrEnumerateSwapchainFormats m_enumSwapchainFormats = nullptr;
            PFN_xrCreateSwapchain m_createSwapchain = nullptr;
            PFN_xrDestroySwapchain m_destroySwapchain = nullptr;
            PFN_xrEnumerateSwapchainImages m_enumSwapchainImages = nullptr;
            PFN_xrAcquireSwapchainImage m_acquireImage = nullptr;
            PFN_xrWaitSwapchainImage m_waitImage = nullptr;
            PFN_xrReleaseSwapchainImage m_releaseImage = nullptr;
            PFN_xrStringToPath m_stringToPath = nullptr;
            PFN_xrCreateActionSet m_createActionSet = nullptr;
            PFN_xrCreateAction m_createAction = nullptr;
            PFN_xrSuggestInteractionProfileBindings m_suggestBindings = nullptr;
            PFN_xrGetCurrentInteractionProfile m_getProfile = nullptr;
            PFN_xrPathToString m_pathToString = nullptr;
            PFN_xrAttachSessionActionSets m_attachActionSets = nullptr;
            PFN_xrCreateActionSpace m_createActionSpace = nullptr;
            PFN_xrSyncActions m_syncActions = nullptr;
            PFN_xrGetActionStateBoolean m_getBoolean = nullptr;
            PFN_xrGetActionStateFloat m_getFloat = nullptr;
            PFN_xrGetActionStateVector2f m_getVector2 = nullptr;
            PFN_xrApplyHapticFeedback m_applyHaptic = nullptr;
            std::mutex m_hapticMutex;   // Haptic against DestroySession
            PFN_xrGetDisplayRefreshRateFB m_getRefreshRate = nullptr;

            XrInstance m_instance = XR_NULL_HANDLE;
            XrSystemId m_system = XR_NULL_SYSTEM_ID;
            XrSession m_session = XR_NULL_HANDLE;
            XrSpace m_playSpace = XR_NULL_HANDLE, m_viewSpace = XR_NULL_HANDLE, m_handSpace[2]{ XR_NULL_HANDLE, XR_NULL_HANDLE };
            XrActionSet m_actionSet = XR_NULL_HANDLE;
            XrAction m_pose = XR_NULL_HANDLE, m_trigger = XR_NULL_HANDLE, m_squeeze = XR_NULL_HANDLE, m_stick = XR_NULL_HANDLE, m_stickClick = XR_NULL_HANDLE,
                     m_stickTouch = XR_NULL_HANDLE, m_triggerTouch = XR_NULL_HANDLE, m_a = XR_NULL_HANDLE, m_b = XR_NULL_HANDLE, m_aTouch = XR_NULL_HANDLE,
                     m_bTouch = XR_NULL_HANDLE, m_menu = XR_NULL_HANDLE, m_haptic = XR_NULL_HANDLE;
            XrPath m_handPath[2]{ XR_NULL_PATH, XR_NULL_PATH };
            XrSessionState m_state = XR_SESSION_STATE_UNKNOWN;
            XrTime m_displayTime = 0;
            XrView m_layerViews[2]{ { XR_TYPE_VIEW }, { XR_TYPE_VIEW } };
            Swapchain m_swapchain[2];
            ID3D11DeviceContext* m_context = nullptr;
            DXGI_FORMAT m_sourceFormat = DXGI_FORMAT_UNKNOWN;
            EyeInfo m_eye[2]{};
            std::uint32_t m_width = 0, m_height = 0;
            float m_hz = 90.0f;
            float m_offset[6]{};
            math::Mat3 m_offsetRot;
            bool m_useAim = false, m_refreshExtension = false, m_running = false, m_frameBegun = false, m_shouldRender = false, m_viewsValid = false;
            bool m_sessionFailed = false, m_swapchainFailed = false;
            int m_errors = 0, m_eyeLogs = 0;
            std::uint64_t m_frames = 0;
        };
    }

    Headset* OpenXRHeadset()
    {
        static OpenXRBackend s_headset;
        return &s_headset;
    }
}
