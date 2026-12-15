# Comments from src/HeadsetOpenXR.cpp

Every comment taken out of `src/HeadsetOpenXR.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "Headset.h"`:

HeadsetOpenXR.cpp - the OpenXR backend, [VR] sBackend=openxr. OpenVR stays the default; nothing here loads or runs unless chosen.

No loader DLL: the active runtime is found as the Khronos loader finds it on Windows, XR_RUNTIME_JSON first, then the registry's
HKLM\SOFTWARE\Khronos\OpenXR\1 ActiveRuntime, a JSON manifest whose runtime.library_path is the runtime's DLL. That DLL is loaded and
negotiated with directly (xrNegotiateLoaderRuntimeInterface, loader interface version 1), and every call goes through the
xrGetInstanceProcAddr it hands back. Under Proton the manifest is C:\openxr\wineopenxr64.json and the DLL Proton's wineopenxr.dll
(both seen in this prefix, 2026-11-13), which passes the calls to the host's runtime and takes D3D11 textures through DXVK. DXVK's own
DxvkXrProvider loads wineopenxr.dll when it makes its Vulkan device and asks it for the Vulkan extensions the runtime needs
(__wineopenxr_GetVulkanInstanceExtensions and ...DeviceExtensions, both exported; strings of Proton Experimental's d3d11.dll).

Frames: WaitFrame polls the session's events, then xrWaitFrame, xrBeginFrame and the poses for the predicted display time. Submit
copies each eye into its swapchain image and ends the frame with one projection layer. A frame begun with no Submit after it is ended
with no layers before the next begins. The session is made at the first Submit, from the device the eye textures belong to, since
Init runs before the game has one. Until the first xrLocateViews the eyes are a Quest 2's, as the fake headset's are.

Hands: [VR] sOpenXRHandPose picks the grip or aim pose, and sOpenXRHandOffset moves and turns it in the controller's own axes, to stand
for the OpenVR controller pose every mount in NGVR was tuned on. Neither is measured yet.

**Line 83**, before `std::wstring ActiveManifest(std::string& a_from)`:

The runtime's manifest, as the loader picks it on Windows.

**Line 117**, before `std::wstring LibraryPath(const std::wstring& a_manifest, std::string& a_error)`:

runtime.library_path from a manifest: the first "library_path" string, its \\ and \/ unescaped. Relative to the manifest's folder
unless it starts with a drive or a slash.

**Line 162**, before `EyeInfo EyeFrom(const XrFovf& a_fov, const XrPosef& a_toHead)`:

A tangent of OpenVR's raw projection from an OpenXR angle: left and right as they are, up and down negated (OpenVR's top is the
negative one, as the fake headset's -1.19 is).

**Line 184**, before `m_eye[0] = EyeInfo{ -1.1503683f, 1.0f, -1.1917536f, 1.1106125f, { { 1, 0, 0, -0.0315f }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 } } };`:

A Quest 2's eyes until the runtime's first xrLocateViews says otherwise (the fake headset's numbers).

**Line 273**, before `void Shutdown() override`:

Closed while other threads may be in a call ([VR] bShutdownOnQuit): WaitFrame and Submit hold m_live shared, so the session
ends between them, and those after find no instance.

**Line 321**, before `XrViewLocateInfo locate{ XR_TYPE_VIEW_LOCATE_INFO };`:

The eyes in the head's space (their offsets and angles), then in the play space for the layer.

**Line 405**, after `std::shared_mutex m_live;`: Shutdown against WaitFrame and Submit on other threads

**Line 464**, before `void ReadHandSettings()`:

[VR] sOpenXRHandPose (grip or aim) and sOpenXRHandOffset: metres right, up and back, then degrees up, left and rolled right,
in the controller's own axes.

**Line 501**, before `void MakeActions()`:

Touch, Index and the simple controller: each control as OpenVR's legacy state gave it (HeadsetOpenVR.cpp ReadController).

**Line 554**, before `suggest("/interaction_profiles/htc/vive_controller", {`:

Vive's wands as OpenVR's legacy input has them: the menu button is B, the pad is the stick and its click the stick's.

**Line 642**, before `void ReadProfile()`:

[Prompts] sController=auto: the interaction profile the runtime has bound for the right hand (the left's if none), as it
says it changed. The bound one: a runtime may bind a suggested profile for controllers it emulates it with.

**Line 708**, before `bool Swapchains(ID3D11Texture2D* a_eye, bool a_linear)`:

One swapchain an eye, the eye texture's size, in the sRGB form of its 8-bit format so the runtime reads the game's
gamma-encoded colour as it is, or the float format itself for a linear texture. Made again if the size changes.

**Line 772**, after `if (XR_FAILED(m_syncActions(m_session, &sync))) return;`: XR_SESSION_NOT_FOCUSED is a success code

**Line 807**, before `if (on(m_a)) c.buttons |= kA;`:

As OpenVR's legacy state: the trigger and grip pressed past their click points, the rest as their clicks.

**Line 881**, after `std::mutex m_hapticMutex;`: Haptic against DestroySession
