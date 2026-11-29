// HeadsetOpenVR.cpp - the OpenVR (SteamVR) backend. openvr_api.dll must be next to Fallout4.exe (build.sh --install puts
// Valve's own copy there, BSD-3). Under Proton the loader reaches SteamVR through Proton's vrclient bridge.
#include "Headset.h"
#include "KeyboardLogic.h"
#include "MathLogic.h"
#include "PredictLogic.h"
#include <chrono>
#include <format>
#include <fstream>
#include <cstring>
#include <ctime>
#include <mutex>
#include <set>
#include <shared_mutex>
#include <thread>
#include "Config.h"
#include "Debug.h"
#include "Menu.h"
#include "Palette.h"
#include "GunPalette.h"
#include "Panel.h"
#include "Terminal.h"

#include <d3d11.h>
#undef ERROR
#include <openvr.h>

namespace ngvr
{
    namespace headset
    {
        // [Debug] sFakeInput: every entry whose time has passed is applied in order, so the latest state wins.
        void ApplyFakeInput(Frame& a_f)
        {
            static int s_applied = 0;
            const auto& text = GetSettings().fakeInput;
            if (text.empty()) return;
            static const auto s_start = std::chrono::steady_clock::now();
            const float t = GetSettings().fakeInputFromStart
                ? std::chrono::duration<float>(std::chrono::steady_clock::now() - s_start).count()
                : DebugSecondsSinceLoad();
            if (t < 0) return;
            std::string_view rest = text;
            int applied = 0;
            while (!rest.empty()) {
                const auto sp = rest.find_first_of(" ;");
                auto entry = config::trim(rest.substr(0, sp));
                rest.remove_prefix(sp == std::string_view::npos ? rest.size() : sp + 1);
                const auto colon = entry.find(':');
                if (entry.empty() || colon == std::string_view::npos) continue;
                float at = 0;
                if (!config::parseFloat(entry.substr(0, colon), at) || at > t) continue;
                auto what = entry.substr(colon + 1);
                float v = 0; int b = 0;
                if (what.size() > 2 && what[0] == 'H' && what[1] == 'y') {
                    // Hy<degrees>[,<degrees>[,<degrees>]]: the head turned this far right of straight ahead, this far up, and rolled this far to the right.
                    const auto comma = what.find(',');
                    const auto comma2 = comma == std::string_view::npos ? comma : what.find(',', comma + 1);
                    float up = 0, roll = 0;
                    if (!config::parseFloat(what.substr(2, comma == std::string_view::npos ? comma : comma - 2), v)) continue;
                    if (comma != std::string_view::npos && !config::parseFloat(what.substr(comma + 1, comma2 == std::string_view::npos ? comma2 : comma2 - comma - 1), up)) continue;
                    if (comma2 != std::string_view::npos && !config::parseFloat(what.substr(comma2 + 1), roll)) continue;
                    const auto turned = math::Mul(math::Mul(math::RotY(-math::Rad(v)), math::RotX(math::Rad(up))), math::RotZ(-math::Rad(roll)));
                    for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) a_f.head.rot[r][c] = turned.m[r][c];
                } else if (what.size() == 3 && what[0] == 'H' && what[1] == 'o' && (what[2] == '0' || what[2] == '1')) {
                    // Ho1: the headset reads as taken off, as its activity level would; Ho0: worn again.
                    a_f.headsetOff = what[2] == '1';
                } else if (what.size() > 2 && what[0] == 'H' && what[1] == 'p') {
                    // Hp<x>,<y>,<z>: the head this far from where it starts, in metres, in the room.
                    const auto c1 = what.find(','), c2 = what.find(',', c1 == std::string_view::npos ? 0 : c1 + 1);
                    float x = 0, y = 0, z = 0;
                    if (c1 != std::string_view::npos && c2 != std::string_view::npos && config::parseFloat(what.substr(2, c1 - 2), x) && config::parseFloat(what.substr(c1 + 1, c2 - c1 - 1), y) && config::parseFloat(what.substr(c2 + 1), z)) {
                        a_f.head.pos[0] = x; a_f.head.pos[1] = 1.6f + y; a_f.head.pos[2] = z;
                    }
                } else if (what.size() > 2 && (what[0] == 'L' || what[0] == 'R') && what[1] == 'M') {
                    // RM<label>[@<u>,<v>]: the controller is tracked, beside and below the head, and aims at the middle of the item with that
                    // label on NGVR's menu, as the menu logs it, with _ for each space, moved u and v of the picture's width and height right and
                    // down. Each frame, so it follows the item as a page scrolls. Nothing while the menu is shut or the item isn't on show.
                    auto spec = what.substr(2);
                    float du = 0, dv = 0;
                    if (const auto sign = spec.find('@'); sign != std::string_view::npos) {
                        const auto offset = spec.substr(sign + 1);
                        const auto comma = offset.find(',');
                        if (!config::parseFloat(offset.substr(0, comma), du) || comma == std::string_view::npos || !config::parseFloat(offset.substr(comma + 1), dv)) du = dv = 0;
                        spec = spec.substr(0, sign);
                    }
                    std::string label(spec);
                    std::replace(label.begin(), label.end(), '_', ' ');
                    if (const auto target = menu::PointOf(label, du, dv)) {
                        const int i = what[0] == 'L' ? 0 : 1;
                        auto& h = a_f.hand[i];
                        const auto head = math::FromColumns({ a_f.head.rot[0][0], a_f.head.rot[1][0], a_f.head.rot[2][0] },
                            { a_f.head.rot[0][1], a_f.head.rot[1][1], a_f.head.rot[2][1] }, { a_f.head.rot[0][2], a_f.head.rot[1][2], a_f.head.rot[2][2] });
                        const auto handAt = math::Add(math::Vec3{ a_f.head.pos[0], a_f.head.pos[1], a_f.head.pos[2] }, math::Mul(head, math::Vec3{ i == 0 ? -0.2f : 0.2f, -0.3f, -0.25f }));
                        // The way to it in the head's axes, as a turn left and up, then the controller's axes as RA makes them: -z along it.
                        const auto d = math::Mul(math::Transpose(head), math::Normalized(math::Sub(*target, handAt)));
                        const float yaw = std::atan2(-d.x, -d.z), pitch = std::asin(std::clamp(d.y, -1.0f, 1.0f));
                        const float cosY = std::cos(yaw), sinY = std::sin(yaw), cosP = std::cos(pitch), sinP = std::sin(pitch);
                        const auto aim = math::Mul(head, math::FromColumns({ cosY, 0, -sinY }, { sinY * sinP, cosP, cosY * sinP }, { sinY * cosP, -sinP, cosY * cosP }));
                        h.tracked = true;
                        h.pose.valid = true;
                        h.pose.pos[0] = handAt.x; h.pose.pos[1] = handAt.y; h.pose.pos[2] = handAt.z;
                        for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) h.pose.rot[r][c] = aim.m[r][c];
                    }
                } else if (what.size() > 2 && (what[0] == 'L' || what[0] == 'R') && (what[1] == 'G' || what[1] == 'Q')) {
                    // RG<u>,<v>: the controller is tracked, beside and below the head as RM's, and aims at the point of a terminal's monitor
                    // whose picture is at u, v (0 to 1 from its top left), while [Terminal] bLaserOnMonitor has the terminal on its monitor.
                    // Each frame; nothing otherwise. RQ<u>,<v>: the same at the point u, v of the panel (the Pip-Boy's, a menu's) while it's up.
                    const auto spec = what.substr(2);
                    const auto comma = spec.find(',');
                    float pu = 0, pv = 0;
                    math::Vec3 target;
                    if (comma != std::string_view::npos && config::parseFloat(spec.substr(0, comma), pu) && config::parseFloat(spec.substr(comma + 1), pv) &&
                        (what[1] == 'Q' ? panel::PicturePoint(pu, pv, target) : terminal::PicturePoint(pu, pv, target))) {
                        const int i = what[0] == 'L' ? 0 : 1;
                        auto& h = a_f.hand[i];
                        const auto head = math::FromColumns({ a_f.head.rot[0][0], a_f.head.rot[1][0], a_f.head.rot[2][0] },
                            { a_f.head.rot[0][1], a_f.head.rot[1][1], a_f.head.rot[2][1] }, { a_f.head.rot[0][2], a_f.head.rot[1][2], a_f.head.rot[2][2] });
                        const auto handAt = math::Add(math::Vec3{ a_f.head.pos[0], a_f.head.pos[1], a_f.head.pos[2] }, math::Mul(head, math::Vec3{ i == 0 ? -0.2f : 0.2f, -0.3f, -0.25f }));
                        const auto d = math::Mul(math::Transpose(head), math::Normalized(math::Sub(target, handAt)));
                        const float yaw = std::atan2(-d.x, -d.z), pitch = std::asin(std::clamp(d.y, -1.0f, 1.0f));
                        const float cosY = std::cos(yaw), sinY = std::sin(yaw), cosP = std::cos(pitch), sinP = std::sin(pitch);
                        const auto aim = math::Mul(head, math::FromColumns({ cosY, 0, -sinY }, { sinY * sinP, cosP, cosY * sinP }, { sinY * cosP, -sinP, cosY * cosP }));
                        h.tracked = true;
                        h.pose.valid = true;
                        h.pose.pos[0] = handAt.x; h.pose.pos[1] = handAt.y; h.pose.pos[2] = handAt.z;
                        for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) h.pose.rot[r][c] = aim.m[r][c];
                    }
                } else if (what.size() > 2 && (what[0] == 'L' || what[0] == 'R') && what[1] == 'P') {
                    // RP<label>[@<depth>]: the poking hand's controller is tracked and placed so its fingertip ([Workshop] sPaletteTip) is depth
                    // metres (0.03 if not given; below 0 is behind) in front of the middle of [Workshop] bPalette's button with that label or
                    // switch key, _ for each space, pointing straight in. The poking hand is [Laser] iHand's, whichever of L and R is written.
                    // With no such button there, [GunPalette]'s with that label, poked by the hand off the gun, from the gun hand.
                    // From the off hand as it is by then in the entries, so an LA or RA for it goes first.
                    auto spec = what.substr(2);
                    float depth = 0.03f;
                    if (const auto sign = spec.find('@'); sign != std::string_view::npos) {
                        if (!config::parseFloat(spec.substr(sign + 1), depth)) depth = 0.03f;
                        spec = spec.substr(0, sign);
                    }
                    std::string label(spec);
                    std::replace(label.begin(), label.end(), '_', ' ');
                    int i = 1;
                    math::Vec3 pos;
                    math::Mat3 rot;
                    if (palette::PokePose(a_f, label, depth, i, pos, rot) || gunpalette::PokePose(a_f, label, depth, i, pos, rot)) {
                        auto& h = a_f.hand[i];
                        h.tracked = true;
                        h.pose.valid = true;
                        h.pose.pos[0] = pos.x; h.pose.pos[1] = pos.y; h.pose.pos[2] = pos.z;
                        for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) h.pose.rot[r][c] = rot.m[r][c];
                    }
                } else if (what.size() > 2 && (what[0] == 'L' || what[0] == 'R') && (what[1] == 'A' || what[1] == 'W')) {
                    // RA<yaw>,<pitch>[,<right>,<up>,<back>[,<roll>]]: the controller is tracked and aims this many degrees left and up of the
                    // head, rolled this many to the right about where it aims; it's beside and below the head unless given a place in metres in
                    // the head's axes. RW is the same in the room's axes: its aim and place keep still in the room as the head turns (the place
                    // still counts from the head's position).
                    float values[6]{ 0, 0, 1e9f, 0, 0, 0 };
                    int count = 0;
                    for (std::size_t from = 2; from <= what.size() && count < 6; ++count) {
                        const auto to = what.find(',', from);
                        if (!config::parseFloat(what.substr(from, to == std::string_view::npos ? to : to - from), values[count])) break;
                        if (to == std::string_view::npos) { ++count; break; }
                        from = to + 1;
                    }
                    const float yaw = values[0], pitch = values[1];
                    if (count >= 2) {
                        const int i = what[0] == 'L' ? 0 : 1;
                        auto& h = a_f.hand[i];
                        h.tracked = true;
                        h.pose.valid = true;
                        const auto head = what[1] == 'W' ? math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 })
                            : math::FromColumns({ a_f.head.rot[0][0], a_f.head.rot[1][0], a_f.head.rot[2][0] },
                                  { a_f.head.rot[0][1], a_f.head.rot[1][1], a_f.head.rot[2][1] }, { a_f.head.rot[0][2], a_f.head.rot[1][2], a_f.head.rot[2][2] });
                        const float cosY = std::cos(math::Rad(yaw)), sinY = std::sin(math::Rad(yaw)), cosP = std::cos(math::Rad(pitch)), sinP = std::sin(math::Rad(pitch));
                        const auto aim = math::Mul(math::Mul(head, math::FromColumns({ cosY, 0, -sinY }, { sinY * sinP, cosP, cosY * sinP }, { sinY * cosP, -sinP, cosY * cosP })),
                            math::RotZ(-math::Rad(values[5])));
                        const auto handAt = math::Mul(head, count >= 5 ? math::Vec3{ values[2], values[3], values[4] } : math::Vec3{ i == 0 ? -0.2f : 0.2f, -0.3f, -0.25f });
                        h.pose.pos[0] = a_f.head.pos[0] + handAt.x; h.pose.pos[1] = a_f.head.pos[1] + handAt.y; h.pose.pos[2] = a_f.head.pos[2] + handAt.z;
                        for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) h.pose.rot[r][c] = aim.m[r][c];
                    }
                } else if (what.size() == 2 && (what[0] == 'L' || what[0] == 'R') && what[1] == 'U') {
                    // RU: the controller isn't tracked from then, as one put down or out of view (an RA after tracks it again).
                    auto& h = a_f.hand[what[0] == 'L' ? 0 : 1];
                    h.tracked = false;
                    h.pose.valid = false;
                } else if (what.size() > 2 && (what[0] == 'L' || what[0] == 'R') && (what[1] == 'X' || what[1] == 'Y') && config::parseFloat(what.substr(2), v)) {
                    auto& h = a_f.hand[what[0] == 'L' ? 0 : 1];
                    (what[1] == 'X' ? h.stickX : h.stickY) = v;
                } else if (what.size() > 1 && (what[0] == 'L' || what[0] == 'R') && config::parseInt(what.substr(1), b)) {
                    auto& h = a_f.hand[what[0] == 'L' ? 0 : 1];
                    h.buttons = static_cast<std::uint32_t>(b);
                    h.trigger = (b & kTrigger) ? 1.0f : 0.0f;
                }
                ++applied;
            }
            if (applied != s_applied) { s_applied = applied; REX::INFO("fake input: {} entries in effect at {:.1f} s", applied, t); }
        }

        // [VR] bHoldHeadWhenOff: while the headset is off, the head's pose is the last one read while it was worn. After the fake input.
        void HoldHeadWhenOff(Frame& a_f)
        {
            static Pose s_worn{};
            static bool s_haveWorn = false, s_wasOff = false;
            if (a_f.headsetOff != s_wasOff) {
                REX::INFO("headset: {}{}", a_f.headsetOff ? "taken off" : "worn again", a_f.headsetOff && GetSettings().holdHeadWhenOff && s_haveWorn ? ": the view held where it was" : "");
                s_wasOff = a_f.headsetOff;
            }
            if (!a_f.headsetOff) {
                if (a_f.head.valid) { s_worn = a_f.head; s_haveWorn = true; }
            } else if (GetSettings().holdHeadWhenOff && s_haveWorn) {
                a_f.head = s_worn;
            }
        }

    }

    namespace
    {
        using headset::ApplyFakeInput;
        using headset::HoldHeadWhenOff;

        // [Input] bKeyboard's state between the game's thread, which asks, and the frame's, which shows the keyboard and reads its events.
        struct KeyboardBox
        {
            std::mutex    lock;
            bool          showPending = false, hidePending = false, up = false;
            std::string   description, text;
            std::uint32_t max = 0;
            int           result = 0;   // Headset::KeyboardResult's
            std::string   resultText;
            std::chrono::steady_clock::time_point shownAt{};

            void Ask(const std::string& a_description, const std::string& a_text, std::uint32_t a_max)
            {
                std::scoped_lock l(lock);
                showPending = true; hidePending = false;
                description = a_description; text = a_text; max = a_max;
                result = 0; resultText.clear();
            }
            int Take(std::string& a_text)
            {
                std::scoped_lock l(lock);
                const int r = std::exchange(result, 0);
                if (r == 1) a_text = std::move(resultText);
                return r;
            }
            void Hide()
            {
                std::scoped_lock l(lock);
                showPending = false; hidePending = true; result = 0;
            }
            void Answer(int a_result, std::string a_text = {})
            {
                std::scoped_lock l(lock);
                up = false;
                result = a_result; resultText = std::move(a_text);
            }
        };

        class OpenVRHeadset final : public Headset
        {
        public:
            bool Init(std::string& a_error) override
            {
                REX::INFO("openvr: checking the runtime");
                if (!vr::VR_IsRuntimeInstalled()) { a_error = "no OpenVR runtime installed"; return false; }
                char path[512]{};
                std::uint32_t need = 0;
                vr::VR_GetRuntimePath(path, sizeof path, &need);
                REX::INFO("openvr: runtime at '{}'; checking for a headset", path);
                if (!vr::VR_IsHmdPresent()) { a_error = "no headset present"; return false; }
                REX::INFO("openvr: headset present; VR_Init(Scene)");
                vr::EVRInitError err = vr::VRInitError_None;
                m_system = vr::VR_Init(&err, vr::VRApplication_Scene);
                REX::INFO("openvr: VR_Init returned {} ({})", static_cast<int>(err), static_cast<void*>(m_system));
                if (err != vr::VRInitError_None || !m_system) {
                    a_error = vr::VR_GetVRInitErrorAsEnglishDescription(err);
                    m_system = nullptr;
                    return false;
                }
                m_compositor = vr::VRCompositor();
                if (!m_compositor) { a_error = "no compositor"; Shutdown(); return false; }
                m_system->GetRecommendedRenderTargetSize(&m_width, &m_height);
                ReadEyes();
                m_hz = m_system->GetFloatTrackedDeviceProperty(vr::k_unTrackedDeviceIndex_Hmd, vr::Prop_DisplayFrequency_Float);
                char model[128]{}, driver[128]{};
                m_system->GetStringTrackedDeviceProperty(vr::k_unTrackedDeviceIndex_Hmd, vr::Prop_ModelNumber_String, model, sizeof model);
                m_system->GetStringTrackedDeviceProperty(vr::k_unTrackedDeviceIndex_Hmd, vr::Prop_TrackingSystemName_String, driver, sizeof driver);
                REX::INFO("openvr: {} on {}; {}x{} per eye, {} Hz; left eye tangents l {} r {} t {} b {}, ipd offset x {:.4f} m",
                    model, driver, m_width, m_height, m_hz, m_eye[0].left, m_eye[0].right, m_eye[0].top, m_eye[0].bottom, m_eye[0].toHead[0][3]);
                return true;
            }

            // Closed while other threads may be in a call: each call that reaches the runtime holds m_live shared, so the session ends
            // between calls, and those after find no compositor.
            void Shutdown() override
            {
                std::unique_lock l(m_live);
                if (m_system) { vr::VR_Shutdown(); m_system = nullptr; m_compositor = nullptr; }
            }

            void RecommendedSize(std::uint32_t& a_w, std::uint32_t& a_h) const override { a_w = m_width; a_h = m_height; }
            const EyeInfo& Eye(int a_index) const override { return m_eye[a_index & 1]; }
            float RefreshHz() const override { return m_hz; }
            const char* Name() const override { return "openvr"; }

            static Pose ToPose(const vr::TrackedDevicePose_t& a_dev)
            {
                Pose out;
                if (!a_dev.bPoseIsValid) return out;
                const auto& m = a_dev.mDeviceToAbsoluteTracking.m;
                out.valid = true;
                for (int r = 0; r < 3; ++r) {
                    out.pos[r] = m[r][3];
                    for (int c = 0; c < 3; ++c) out.rot[r][c] = m[r][c];
                }
                return out;
            }

            // Legacy controller state (no action manifest yet): SteamVR maps every controller type onto these buttons
            // and axes. Oculus Touch: A/X -> k_EButton_A, B/Y -> ApplicationMenu, grip -> Grip, trigger -> Axis1,
            // stick -> Axis0 (click = pressed, rest = touched); axis 0 = stick, 1 = trigger, 2 = grip.
            // The runtime takes a pulse of up to 3999 microseconds at a time, so a longer one goes out a piece each frame.
            void Haptic(int a_hand, float a_seconds, float a_strength) override
            {
                if (a_hand < 0 || a_hand > 1) return;
                std::scoped_lock l(m_pulseMutex);
                m_pulseUntil[a_hand] = std::chrono::steady_clock::now() + std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<float>(a_seconds));
                m_pulseStrength[a_hand] = std::clamp(a_strength, 0.0f, 1.0f);
            }
            void PulseControllers()
            {
                std::scoped_lock l(m_pulseMutex);
                const auto now = std::chrono::steady_clock::now();
                for (int i = 0; i < 2; ++i) {
                    if (now >= m_pulseUntil[i]) continue;
                    const auto index = m_system->GetTrackedDeviceIndexForControllerRole(i == 0 ? vr::TrackedControllerRole_LeftHand : vr::TrackedControllerRole_RightHand);
                    if (index != vr::k_unTrackedDeviceIndexInvalid) m_system->TriggerHapticPulse(index, 0, static_cast<unsigned short>(3999.0f * m_pulseStrength[i]));
                }
            }
            // [Prompts] sController=auto: the controllers' type as the runtime names it, read again when the hand's device changes.
            void ReadControllerType(std::uint32_t a_index)
            {
                if (a_index == m_typedIndex || a_index == vr::k_unTrackedDeviceIndexInvalid || a_index >= vr::k_unMaxTrackedDeviceCount) return;
                m_typedIndex = a_index;
                char type[128]{}, model[128]{};
                m_system->GetStringTrackedDeviceProperty(a_index, vr::Prop_ControllerType_String, type, sizeof type);
                m_system->GetStringTrackedDeviceProperty(a_index, vr::Prop_ModelNumber_String, model, sizeof model);
                REX::INFO("openvr: the controllers are '{}' ({})", type, model);
                std::scoped_lock l(m_typeMutex);
                m_controllerType = type;
            }
            std::string ControllerType() const override
            {
                std::scoped_lock l(m_typeMutex);
                return m_controllerType;
            }
            std::uint32_t      m_typedIndex = vr::k_unTrackedDeviceIndexInvalid;
            mutable std::mutex m_typeMutex;
            std::string        m_controllerType;

            std::mutex m_pulseMutex;
            std::chrono::steady_clock::time_point m_pulseUntil[2]{};
            float m_pulseStrength[2]{};

            void ReadController(std::uint32_t a_index, const vr::TrackedDevicePose_t* a_poses, Controller& a_out)
            {
                a_out = Controller{};
                if (a_index == vr::k_unTrackedDeviceIndexInvalid || a_index >= vr::k_unMaxTrackedDeviceCount) return;
                a_out.pose = ToPose(a_poses[a_index]);
                a_out.tracked = a_out.pose.valid && a_poses[a_index].bDeviceIsConnected;
                vr::VRControllerState_t st{};
                if (!m_system->GetControllerState(a_index, &st, sizeof st)) return;
                auto pressed = [&](vr::EVRButtonId b) { return (st.ulButtonPressed & vr::ButtonMaskFromId(b)) != 0; };
                auto touched = [&](vr::EVRButtonId b) { return (st.ulButtonTouched & vr::ButtonMaskFromId(b)) != 0; };
                if (pressed(vr::k_EButton_A)) a_out.buttons |= kA;
                if (pressed(vr::k_EButton_ApplicationMenu)) a_out.buttons |= kB;
                if (pressed(vr::k_EButton_Grip)) a_out.buttons |= kGrip;
                if (pressed(vr::k_EButton_SteamVR_Trigger)) a_out.buttons |= kTrigger;
                if (pressed(vr::k_EButton_SteamVR_Touchpad)) a_out.buttons |= kStickClick;
                if (touched(vr::k_EButton_SteamVR_Touchpad)) a_out.buttons |= kStickTouch;
                if (touched(vr::k_EButton_SteamVR_Trigger)) a_out.buttons |= kTriggerTouch;
                if (touched(vr::k_EButton_A)) a_out.buttons |= kATouch;
                if (touched(vr::k_EButton_ApplicationMenu)) a_out.buttons |= kBTouch;
                a_out.stickX = st.rAxis[0].x; a_out.stickY = st.rAxis[0].y;
                a_out.trigger = st.rAxis[1].x;
                a_out.grip = st.rAxis[2].x;
            }

            // The driver can change these at any time: ALVR sets them from what the headset tells it, after a session has started. The compositor warps
            // what it's given by the ones it has now, so an eye rendered by old ones comes out stretched.
            void ReadEyes()
            {
                for (int i = 0; i < 2; ++i) {
                    const auto eye = i == 0 ? vr::Eye_Left : vr::Eye_Right;
                    EyeInfo now{};
                    m_system->GetProjectionRaw(eye, &now.left, &now.right, &now.top, &now.bottom);
                    const auto m = m_system->GetEyeToHeadTransform(eye);
                    std::memcpy(now.toHead, m.m, sizeof m.m);
                    if (std::memcmp(&now, &m_eye[i], sizeof now) == 0) continue;
                    m_eye[i] = now;
                    REX::INFO("openvr: {} eye now l {:.4f} r {:.4f} t {:.4f} b {:.4f}, offset x {:.4f} m", i == 0 ? "left" : "right", now.left, now.right, now.top, now.bottom, now.toHead[0][3]);
                }
            }

            Frame WaitFrame() override
            {
                Frame out;
                std::shared_lock l(m_live);
                if (!m_compositor) return out;
                ReadEyes();
                vr::TrackedDevicePose_t poses[vr::k_unMaxTrackedDeviceCount];
                // [VR] bLatePoseWait: a frame whose world was drawn has its next wait made as the next world's render starts
                // (WaitBeforeEyes); the compositor's told it may start now. A frame with no world (a loading screen) waits here.
                const bool late = GetSettings().latePoseWait && std::exchange(m_worldSeen, false) && m_havePoses;
                if (late) {
                    // [VR] bLateHandoff: the handoff, timed, as it may block (the late wait's gain goes if it does).
                    if (GetSettings().lateHandoff) {
                        const auto t0 = std::chrono::steady_clock::now();
                        m_compositor->PostPresentHandoff();
                        m_handoffMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
                    }
                    m_owed = true;
                    ++m_handoffs;
                    std::memcpy(poses, m_poses, sizeof poses);
                    out.late = true;
                } else {
                    const auto e = Wait(poses, "the present");
                    if (e != vr::VRCompositorError_None) return out;
                }
                CountWaits();
                out.head = ToPose(poses[vr::k_unTrackedDeviceIndex_Hmd]);
                const auto level = m_system->GetTrackedDeviceActivityLevel(vr::k_unTrackedDeviceIndex_Hmd);
                if (level != m_level) {
                    REX::INFO("openvr: the headset's activity level {} (was {}): 0 idle, 1 user interaction, 2 its timeout, 3 standby, 4 idle timeout", static_cast<int>(level), static_cast<int>(m_level));
                    m_level = level;
                }
                out.headsetOff = level != vr::k_EDeviceActivityLevel_UserInteraction && level != vr::k_EDeviceActivityLevel_UserInteraction_Timeout;
                PulseControllers();
                const auto left = m_system->GetTrackedDeviceIndexForControllerRole(vr::TrackedControllerRole_LeftHand);
                const auto right = m_system->GetTrackedDeviceIndexForControllerRole(vr::TrackedControllerRole_RightHand);
                ReadController(left, poses, out.hand[0]);
                ReadController(right, poses, out.hand[1]);
                ReadControllerType(right != vr::k_unTrackedDeviceIndexInvalid ? right : left);
                if (m_frames++ == 0 || m_frames % 3600 == 0)
                    REX::INFO("openvr: controllers left {} right {}", out.hand[0].tracked ? "tracked" : "-", out.hand[1].tracked ? "tracked" : "-");
                ApplyFakeInput(out);   // [Debug] sFakeInput drives unattended tests on the real headset too
                if (!late) HoldHeadWhenOff(out);   // a late frame's poses are the last render's (Stereo takes them), held then
                PumpKeyboard(poses[vr::k_unTrackedDeviceIndex_Hmd]);
                return out;
            }

            // [Input] bKeyboard, on the frame's thread, so every OpenVR call is made there: SteamVR's keyboard shown or taken down as asked,
            // and the events read. NGVR reads no other events. A scene application's keyboard sends KeyboardDone when Done is pressed and
            // KeyboardClosed_Global (for the invalid overlay handle, the scene application) when it goes, both to IVRSystem::PollNextEvent
            // (openvr.h's comments on the two).
            void PumpKeyboard(const vr::TrackedDevicePose_t& a_head)
            {
                auto& k = m_keyboard;
                bool show = false, hide = false;
                std::string description, text;
                std::uint32_t max = 0;
                {
                    std::scoped_lock l(k.lock);
                    show = std::exchange(k.showPending, false);
                    hide = std::exchange(k.hidePending, false);
                    description = k.description; text = k.text; max = k.max;
                }
                auto* overlay = vr::VROverlay();
                if (hide) {
                    bool wasUp = false;
                    { std::scoped_lock l(k.lock); wasUp = std::exchange(k.up, false); }
                    if (wasUp && overlay) overlay->HideKeyboard();
                    REX::INFO("openvr: SteamVR's keyboard taken down{}", wasUp ? "" : " (it wasn't up)");
                }
                if (show) {
                    const auto e = overlay ? overlay->ShowKeyboard(vr::k_EGamepadTextInputModeNormal, vr::k_EGamepadTextInputLineModeSingleLine,
                                                 vr::KeyboardFlag_Modal, description.c_str(), max, text.c_str(), 0)
                                           : vr::VROverlayError_RequestFailed;
                    if (e == vr::VROverlayError_None) {
                        std::scoped_lock l(k.lock);
                        k.up = true;
                    } else k.Answer(2);
                    // [Input] fKeyboardDistance: a scene application's keyboard goes where SteamVR puts it, which the user's play test of
                    // 2026-11-20 18:37 never saw (the controllers came up, the keyboard didn't): in front of the head instead, in the
                    // compositor's tracking space, which the poses are in.
                    const auto& s = GetSettings();
                    vr::HmdMatrix34_t at{};
                    if (e == vr::VROverlayError_None && overlay && a_head.bPoseIsValid &&
                        keyboard::KeyboardPlace(a_head.mDeviceToAbsoluteTracking.m, s.keyboardDistance, s.keyboardDrop, at.m)) {
                        auto* const compositor = vr::VRCompositor();
                        overlay->SetKeyboardTransformAbsolute(compositor ? compositor->GetTrackingSpace() : vr::TrackingUniverseStanding, &at);
                        REX::INFO("openvr: the keyboard put {:.2f} m ahead of the head, {:.2f} m below it, at ({:.2f} {:.2f} {:.2f}) ([Input] fKeyboardDistance)",
                            s.keyboardDistance, s.keyboardDrop, at.m[0][3], at.m[1][3], at.m[2][3]);
                    }
                    REX::INFO("openvr: SteamVR's keyboard for '{}', '{}' in it, at most {}: {}", description, text, max,
                        e == vr::VROverlayError_None ? std::string("up") : std::format("refused, error {} ({})", static_cast<int>(e), overlay ? overlay->GetOverlayErrorNameFromEnum(e) : "no IVROverlay"));
                }
                vr::VREvent_t ev{};
                while (m_system->PollNextEvent(&ev, sizeof ev)) {
                    bool up = false;
                    { std::scoped_lock l(k.lock); up = k.up; }
                    if (!up) continue;
                    if (ev.eventType == vr::VREvent_KeyboardDone) {
                        char buffer[1024]{};
                        if (overlay) overlay->GetKeyboardText(buffer, sizeof buffer);
                        REX::INFO("openvr: SteamVR's keyboard: Done, '{}'", buffer);
                        k.Answer(1, buffer);
                    } else if (ev.eventType == vr::VREvent_KeyboardClosed_Global || ev.eventType == vr::VREvent_KeyboardClosed) {
                        // Any close while ours is up: it's modal, and a close missed would keep the controllers from the game. The
                        // handle is logged; a scene app's keyboard has none (k_ulOverlayHandleInvalid).
                        REX::INFO("openvr: SteamVR's keyboard closed without Done (event {}, overlay {:#x})", ev.eventType, ev.data.keyboard.overlayHandle);
                        k.Answer(2);
                    }
                }
            }

            bool ShowKeyboard(const std::string& a_description, const std::string& a_text, std::uint32_t a_max) override
            {
                std::shared_lock l(m_live);
                if (!m_system) return false;
                m_keyboard.Ask(a_description, a_text, a_max);
                return true;
            }
            int KeyboardResult(std::string& a_text) override { return m_keyboard.Take(a_text); }
            void HideKeyboard() override { m_keyboard.Hide(); }

            bool LastFrameTiming(FrameTiming& a_out) override
            {
                std::shared_lock l(m_live);
                if (!m_compositor) return false;
                vr::Compositor_FrameTiming t{};
                t.m_nSize = sizeof t;
                if (!m_compositor->GetFrameTiming(&t, 0)) return false;
                a_out.index = t.m_nFrameIndex;
                a_out.appGpuMs = t.m_flPreSubmitGpuMs + t.m_flPostSubmitGpuMs;
                a_out.compositorGpuMs = t.m_flCompositorRenderGpuMs;
                a_out.totalGpuMs = t.m_flTotalRenderGpuMs;
                a_out.submitMs = t.m_flSubmitFrameMs;
                a_out.presents = t.m_nNumFramePresents;
                a_out.misPresented = t.m_nNumMisPresented;
                a_out.dropped = t.m_nNumDroppedFrames;
                return true;
            }

            bool Submit(ID3D11Texture2D* a_left, ID3D11Texture2D* a_right, bool a_linear) override
            {
                std::shared_lock l(m_live);
                if (!m_compositor) return false;
                // 8-bit textures carry gamma-encoded colour; float ones (the game's R11G11B10 world) are linear.
                if (m_owed) {   // [VR] bLatePoseWait: a frame handed over drew no world, so no wait was made for it: one now, as Submit wants
                    vr::TrackedDevicePose_t poses[vr::k_unMaxTrackedDeviceCount];
                    Wait(poses, "the submit");
                    ++m_submitWaits;
                    m_predicted = false;   // [VR] bWaitAtGBuffer: a frame whose left eye's G-buffer never came; its poses still the predicted
                }
                const auto space = a_linear ? vr::ColorSpace_Linear : vr::ColorSpace_Gamma;
                if (GetSettings().logHeadPoses || OwnHeadOn()) {   // [VR] bLogHeadPoses: the head as the frame's handed over; a sample for bOwnHeadPrediction
                    vr::TrackedDevicePose_t now[vr::k_unMaxTrackedDeviceCount];
                    m_system->GetDeviceToAbsoluteTrackingPose(m_compositor->GetTrackingSpace(), 0.0f, now, vr::k_unMaxTrackedDeviceCount);
                    LogHeadPose('S', now[vr::k_unTrackedDeviceIndex_Hmd]);
                    OwnHeadSample(now[vr::k_unTrackedDeviceIndex_Hmd]);
                }
                vr::EVRCompositorError e1, e2;
                const bool predicted = std::exchange(m_submitPosePending, false);
                auto submitPose = m_submitPose;
                if (GetSettings().markSubmittedPose) submitPose.m[0][3] += 1e-5f;   // [VR] bMarkSubmittedPose (dev)
                if (predicted && GetSettings().submitPredictedPose) {
                    // [VR] bWaitAtGBuffer: drawn from poses predicted before the wait, so the compositor's told which (openvr.h: "Allows
                    // specifying pose used to render provided scene texture (if different from value returned by WaitGetPoses)")
                    vr::VRTextureWithPose_t left{}, right{};
                    left.handle = a_left; left.eType = vr::TextureType_DirectX; left.eColorSpace = space; left.mDeviceToAbsoluteTracking = submitPose;
                    right.handle = a_right; right.eType = vr::TextureType_DirectX; right.eColorSpace = space; right.mDeviceToAbsoluteTracking = submitPose;
                    e1 = m_compositor->Submit(vr::Eye_Left, &left, nullptr, vr::Submit_TextureWithPose);
                    e2 = m_compositor->Submit(vr::Eye_Right, &right, nullptr, vr::Submit_TextureWithPose);
                } else {
                    vr::Texture_t left{ a_left, vr::TextureType_DirectX, space };
                    vr::Texture_t right{ a_right, vr::TextureType_DirectX, space };
                    e1 = m_compositor->Submit(vr::Eye_Left, &left);
                    e2 = m_compositor->Submit(vr::Eye_Right, &right);
                }
                if (predicted) CheckSubmittedPose(submitPose);   // with [VR] bSubmitPredictedPose=0 too, as the control
                if ((e1 != vr::VRCompositorError_None || e2 != vr::VRCompositorError_None) && m_submitErrors++ < 5)
                    REX::WARN("openvr: Submit errors {} {}", static_cast<int>(e1), static_cast<int>(e2));
                return e1 == vr::VRCompositorError_None && e2 == vr::VRCompositorError_None;
            }

            bool WaitBeforeEyes(Frame& a_poses) override
            {
                if (!GetSettings().latePoseWait) return false;
                std::shared_lock l(m_live);
                if (!m_compositor) return false;
                m_worldSeen = true;
                if (!m_owed) return false;   // this frame's wait was made after the present (the first frame, or one after no world)
                vr::TrackedDevicePose_t poses[vr::k_unMaxTrackedDeviceCount];
                if (Wait(poses, !m_predicted ? "the world's render" : GetSettings().waitSite == 1 ? "the left eye's start" : "the left eye's G-buffer") != vr::VRCompositorError_None) { m_predicted = false; return false; }
                ++m_lateWaits;
                if (std::exchange(m_predicted, false)) { ++m_gBufferWaits; LearnFromWait(poses); }   // [VR] bWaitAtGBuffer
                FillFrame(poses, a_poses);
                return true;
            }

            // [VR] bWaitAtGBuffer: the frame's poses, predicted for when it's shown, before its wait (made at the left eye's G-buffer). The
            // horizon is the wait's lead (how much sooner than the wait's return this is) and the runtime's own (how far ahead its wait
            // predicts), both learned from the waits; until the headset has moved enough to learn it, a frame and the panel's lag.
            bool PredictBeforeWait(Frame& a_poses) override
            {
                const auto& s = GetSettings();
                if (!s.latePoseWait || !s.waitAtGBuffer) return false;
                std::shared_lock l(m_live);
                if (!m_compositor) return false;
                m_worldSeen = true;
                if (!m_owed) return false;
                if (std::exchange(m_poseCheckOwed, false)) ClassifyFramePose(m_poseCheckLater);
                const auto space = m_compositor->GetTrackingSpace();
                if (m_vsyncToPhotons < 0) m_vsyncToPhotons = std::max(0.0f, m_system->GetFloatTrackedDeviceProperty(vr::k_unTrackedDeviceIndex_Hmd, vr::Prop_SecondsFromVsyncToPhotons_Float));
                const double fallback = 1.0 / (m_hz > 0 ? m_hz : 72.0f) + m_vsyncToPhotons;
                const double own = m_runtimeHorizon.Seconds(fallback, kHorizonMinDen);
                const double horizon = (m_lead.started ? m_lead.seconds : 0.005) + own;
                vr::TrackedDevicePose_t poses[vr::k_unMaxTrackedDeviceCount];
                m_system->GetDeviceToAbsoluteTrackingPose(space, static_cast<float>(horizon), poses, vr::k_unMaxTrackedDeviceCount);
                m_system->GetDeviceToAbsoluteTrackingPose(space, 0.0f, m_unpredicted, vr::k_unMaxTrackedDeviceCount);
                LogHeadPose('P', m_unpredicted[vr::k_unTrackedDeviceIndex_Hmd]);
                OwnHeadSample(m_unpredicted[vr::k_unTrackedDeviceIndex_Hmd]);
                TellHeadAhead(poses[vr::k_unTrackedDeviceIndex_Hmd], m_unpredicted[vr::k_unTrackedDeviceIndex_Hmd]);
                std::memcpy(m_predictedPoses, poses, sizeof poses);
                m_predictAt = std::chrono::steady_clock::now();
                m_predicted = true;
                m_horizonUsed.Add(static_cast<float>(horizon * 1000.0));
                const auto& hmd = poses[vr::k_unTrackedDeviceIndex_Hmd];
                const auto& hmdNow = m_unpredicted[vr::k_unTrackedDeviceIndex_Hmd];
                if (hmd.bPoseIsValid && hmdNow.bPoseIsValid) {   // does the runtime predict at all: the head moved by the horizon, at its speed
                    const auto a = ToPose(hmd), b = ToPose(hmdNow);
                    m_predictMoved.Add(predict::DistanceMm(a.pos, b.pos));
                    const auto& v = hmdNow.vVelocity.v;
                    m_headSpeed.Add(std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]));
                }
                FillFrame(poses, a_poses);
                // drawn from the predicted head only at iWaitSite 0 (1 places the camera again from the wait's); a held head isn't it either
                m_submitPosePending = s.waitSite == 0 && hmd.bPoseIsValid && !a_poses.headsetOff;
                if (m_submitPosePending) m_submitPose = hmd.mDeviceToAbsoluteTracking;
                return true;
            }

        private:
            static constexpr double kHorizonMinDen = 0.5;   // squared speed (m/s) summed over the kept frames before the fit's trusted
            void FillFrame(const vr::TrackedDevicePose_t* a_in, Frame& a_poses)
            {
                const auto* poses = a_in;
                a_poses.head = ToPose(poses[vr::k_unTrackedDeviceIndex_Hmd]);
                const vr::TrackedDeviceIndex_t index[2]{ m_system->GetTrackedDeviceIndexForControllerRole(vr::TrackedControllerRole_LeftHand),
                    m_system->GetTrackedDeviceIndexForControllerRole(vr::TrackedControllerRole_RightHand) };
                for (int i = 0; i < 2; ++i) {
                    if (index[i] == vr::k_unTrackedDeviceIndexInvalid || index[i] >= vr::k_unMaxTrackedDeviceCount) continue;
                    a_poses.hand[i].pose = ToPose(poses[index[i]]);
                    a_poses.hand[i].tracked = a_poses.hand[i].pose.valid && poses[index[i]].bDeviceIsConnected;
                }
                a_poses.headsetOff = m_level != vr::k_EDeviceActivityLevel_UserInteraction && m_level != vr::k_EDeviceActivityLevel_UserInteraction_Timeout;
                ApplyFakeInput(a_poses);
                HoldHeadWhenOff(a_poses);
            }
            // [VR] bWaitAtGBuffer, as the wait returns: the lead and the runtime's horizon learned, and how far the predicted poses were
            // from the waited ones (and, as the control, how far the poses unpredicted at the prediction were).
            void LearnFromWait(const vr::TrackedDevicePose_t* a_waited)
            {
                const auto now = std::chrono::steady_clock::now();
                m_lead.Add(std::chrono::duration<double>(now - m_predictAt).count(), 0.05);
                vr::TrackedDevicePose_t current[vr::k_unMaxTrackedDeviceCount];
                m_system->GetDeviceToAbsoluteTrackingPose(m_compositor->GetTrackingSpace(), 0.0f, current, vr::k_unMaxTrackedDeviceCount);
                m_runtimeHorizon.Decay(0.995);
                const vr::TrackedDeviceIndex_t index[3]{ vr::k_unTrackedDeviceIndex_Hmd, m_system->GetTrackedDeviceIndexForControllerRole(vr::TrackedControllerRole_LeftHand),
                    m_system->GetTrackedDeviceIndexForControllerRole(vr::TrackedControllerRole_RightHand) };
                for (int i = 0; i < 3; ++i) {
                    const auto d = index[i];
                    if (d >= vr::k_unMaxTrackedDeviceCount) continue;
                    const auto& w = a_waited[d];
                    if (!w.bPoseIsValid) continue;
                    const auto waited = ToPose(w);
                    if (current[d].bPoseIsValid) {
                        const auto c = ToPose(current[d]);
                        const float offset[3]{ waited.pos[0] - c.pos[0], waited.pos[1] - c.pos[1], waited.pos[2] - c.pos[2] };
                        m_runtimeHorizon.Add(offset, current[d].vVelocity.v);
                    }
                    if (m_predictedPoses[d].bPoseIsValid) {
                        const auto p = ToPose(m_predictedPoses[d]);
                        m_offPredicted[i][0].Add(predict::DistanceMm(p.pos, waited.pos));
                        m_offPredicted[i][1].Add(predict::AngleDeg(p.rot, waited.rot));
                    }
                    if (m_unpredicted[d].bPoseIsValid) {
                        const auto u = ToPose(m_unpredicted[d]);
                        m_offUnpredicted[i][0].Add(predict::DistanceMm(u.pos, waited.pos));
                        m_offUnpredicted[i][1].Add(predict::AngleDeg(u.rot, waited.rot));
                    }
                }
            }
            // [VR] bWaitAtGBuffer: whether the compositor took the pose submitted with the frame. Its newest frame's pose (the frame
            // timing's m_HmdPose, "pose used by app to render this frame") against this frame's and the last frame's submitted and
            // waited poses. Only a frame whose two differ tells: one whose two are the same (a still head) is counted apart.
            void CheckSubmittedPose(const vr::HmdMatrix34_t& a_submitted)
            {
                m_submitted[1] = m_submitted[0];
                m_submitted[0] = a_submitted;
                m_pairWaited[1] = m_pairWaited[0];
                m_pairWaited[0] = m_waitedHmd[0];   // this frame's wait, made at its left eye's G-buffer
                ClassifyFramePose(m_poseCheck);
                m_poseCheckOwed = true;
            }
            // The compositor's newest frame pose into a_counts: the submitted, the waited, the two the same, neither, unread. Read again
            // as the next frame's poses are predicted (m_poseCheckLater), in case the read just after the submit beats its arrival.
            void ClassifyFramePose(int (&a_counts)[5])
            {
                vr::Compositor_FrameTiming t{};
                t.m_nSize = sizeof t;
                if (!m_compositor->GetFrameTiming(&t, 0)) { ++a_counts[4]; return; }
                const auto same = [](const vr::HmdMatrix34_t& a_a, const vr::HmdMatrix34_t& a_b) { return std::memcmp(&a_a, &a_b, sizeof a_a) == 0; };
                const auto& used = t.m_HmdPose.mDeviceToAbsoluteTracking;
                for (int k = 0; k < 2; ++k) {
                    const bool sub = same(used, m_submitted[k]), wait = same(used, m_pairWaited[k]);
                    if (sub && wait) { ++a_counts[2]; return; }   // the two the same: tells nothing
                    if (sub) { ++a_counts[0]; return; }
                    if (wait) { ++a_counts[1]; return; }
                }
                ++a_counts[3];
            }

            // [VR] bOwnHeadPrediction: on only where its prediction is used, the G-buffer wait's site 0 (site 1 draws from the wait's head).
            static bool OwnHeadOn()
            {
                const auto& s = GetSettings();
                return s.ownHeadPrediction && s.latePoseWait && s.waitAtGBuffer && s.waitSite == 0;
            }
            static double SteadySeconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
            // A look at the head with no horizon, kept as a sample when it's new. A runtime that gives the head a velocity samples nothing.
            void OwnHeadSample(const vr::TrackedDevicePose_t& a_pose)
            {
                if (!OwnHeadOn() || !a_pose.bPoseIsValid) return;
                const auto p = ToPose(a_pose);
                m_ownHead.Add(SteadySeconds(), p.rot);
            }
            // The frame's head (a_drawn, the runtime's prediction) turned to where the wait should find it, when the runtime gives no
            // angular velocity (a_now's, the head with no horizon) and so predicted nothing. Its place is kept.
            void TellHeadAhead(vr::TrackedDevicePose_t& a_drawn, const vr::TrackedDevicePose_t& a_now)
            {
                if (!OwnHeadOn() || !a_drawn.bPoseIsValid || !a_now.bPoseIsValid) return;
                const auto& w = a_now.vAngularVelocity.v;
                if (w[0] * w[0] + w[1] * w[1] + w[2] * w[2] > 1e-12f) { ++m_ownHeadRuntime; return; }   // the runtime predicts the head
                if (m_ownHead.count < 3) return;
                const auto& s = GetSettings();
                float r[3][3];
                if (!m_ownHead.Predict(SteadySeconds(), m_lead.started ? m_lead.seconds : 0.006, s.ownHeadGain, s.ownHeadWindowMs / 1000.0, r)) return;
                auto& m = a_drawn.mDeviceToAbsoluteTracking.m;
                for (int i = 0; i < 3; ++i)
                    for (int j = 0; j < 3; ++j) m[i][j] = r[i][j];
                ++m_ownHeadUsed;
            }
            // [VR] bLogHeadPoses (dev): the head's pose with no horizon at each predict (P), wait (W) and submit (S), one line each in
            // NGVR-HeadPoses-date-time.csv beside the plugin: microseconds since the first, the kind, the 3x4 matrix by rows, the velocity and the
            // angular velocity. For working out offline how well the head could be told ahead from its own past, when the runtime
            // gives it no velocity (ALVR).
            void LogHeadPose(char a_kind, const vr::TrackedDevicePose_t& a_pose)
            {
                if (!GetSettings().logHeadPoses || m_poseLogFailed) return;
                if (!m_poseLog.is_open()) {
                    std::time_t tt = std::time(nullptr);
                    std::tm tm{};
                    localtime_s(&tm, &tt);
                    char name[64];
                    std::strftime(name, sizeof name, "NGVR-HeadPoses-%Y%m%d-%H%M%S.csv", &tm);   // one a session, so the user's sessions are all kept
                    const auto path = PluginFile(L"").replace_filename(name);
                    m_poseLog.open(path, std::ios::binary | std::ios::trunc);
                    if (!m_poseLog) { m_poseLogFailed = true; REX::WARN("openvr: [VR] bLogHeadPoses: can't write {}", path.string()); return; }
                    m_poseLogStart = std::chrono::steady_clock::now();
                    m_poseLog << "us,kind,valid,m00,m01,m02,m03,m10,m11,m12,m13,m20,m21,m22,m23,vx,vy,vz,wx,wy,wz\n";
                    REX::INFO("openvr: [VR] bLogHeadPoses: the head's poses to {}", path.string());
                }
                const auto us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - m_poseLogStart).count();
                const auto& m = a_pose.mDeviceToAbsoluteTracking.m;
                const auto& v = a_pose.vVelocity.v;
                const auto& w = a_pose.vAngularVelocity.v;
                m_poseLog << std::format("{},{},{},{:.7f},{:.7f},{:.7f},{:.6f},{:.7f},{:.7f},{:.7f},{:.6f},{:.7f},{:.7f},{:.7f},{:.6f},{:.5f},{:.5f},{:.5f},{:.5f},{:.5f},{:.5f}\n",
                    us, a_kind, a_pose.bPoseIsValid ? 1 : 0, m[0][0], m[0][1], m[0][2], m[0][3], m[1][0], m[1][1], m[1][2], m[1][3], m[2][0], m[2][1], m[2][2], m[2][3],
                    v[0], v[1], v[2], w[0], w[1], w[2]);
                if (++m_poseLogLines % 216 == 0) m_poseLog.flush();   // the game's quick exit runs no destructors: about a second lost at most
            }
            // WaitGetPoses, its poses kept for a frame handed over without a wait. a_where names the place for the log.
            vr::EVRCompositorError Wait(vr::TrackedDevicePose_t* a_poses, const char* a_where)
            {
                const auto e = m_compositor->WaitGetPoses(a_poses, vr::k_unMaxTrackedDeviceCount, nullptr, 0);
                m_owed = false;
                if (e != vr::VRCompositorError_None) {
                    if (m_waitErrors++ < 5) REX::WARN("openvr: WaitGetPoses error {} (at {})", static_cast<int>(e), a_where);
                    return e;
                }
                std::memcpy(m_poses, a_poses, sizeof m_poses);
                m_havePoses = true;
                m_waitedHmd[1] = m_waitedHmd[0];
                m_waitedHmd[0] = a_poses[vr::k_unTrackedDeviceIndex_Hmd].mDeviceToAbsoluteTracking;
                LogHeadPose('W', a_poses[vr::k_unTrackedDeviceIndex_Hmd]);
                OwnHeadSample(a_poses[vr::k_unTrackedDeviceIndex_Hmd]);
                if (!m_whereLogged.contains(a_where)) {
                    m_whereLogged.insert(a_where);
                    REX::INFO("openvr: the pose wait made at {} ([VR] bLatePoseWait {})", a_where, GetSettings().latePoseWait ? 1 : 0);
                }
                return e;
            }
            // Every 3600 frames with [VR] bLatePoseWait: where the waits were made, so a log shows the order held.
            void CountWaits()
            {
                if (!GetSettings().latePoseWait || ++m_waitFrames < 3600) return;
                REX::INFO("openvr: of {} frames, {} waited as the world's render started and were handed over without one {} times ([VR] bLatePoseWait); "
                    "PostPresentHandoff took {:.2f} ms each ([VR] bLateHandoff {})",
                    m_waitFrames, m_lateWaits, m_handoffs, m_handoffs ? m_handoffMs / m_handoffs : 0.0, GetSettings().lateHandoff ? 1 : 0);
                m_waitFrames = m_lateWaits = m_handoffs = 0;
                m_handoffMs = 0;
                if (!GetSettings().waitAtGBuffer) return;
                const auto off = [](predict::Spread (&a_s)[3][2]) {
                    std::string out;
                    constexpr const char* kNames[3]{ "head", "left hand", "right hand" };
                    for (int i = 0; i < 3; ++i)
                        out += std::format("{}{} {:.1f} mm {:.2f} deg (most {:.1f}, {:.2f})", i ? ", " : "", kNames[i], a_s[i][0].Mean(), a_s[i][1].Mean(), a_s[i][0].most, a_s[i][1].most);
                    return out;
                };
                REX::INFO("openvr: [VR] bWaitAtGBuffer: {} waits at the left eye's {} (iWaitSite {}), {} at the submit; poses predicted {:.1f} ms ahead (the wait's "
                    "return {:.1f} ms later, the runtime's own horizon {:.1f} ms, {}); predicted against waited: {}; unpredicted against waited: {}; "
                    "the prediction moved the head {:.1f} mm at {:.2f} m/s; the head told ahead from its own samples in {} frames, the runtime's velocity "
                    "used in {} ([VR] bOwnHeadPrediction {}); the compositor's frame pose, of frames whose submitted and waited poses "
                    "differ: the submitted {} times, the waited {}; the two the same {}, neither {}, unread {}; read again as the next frame starts: the "
                    "submitted {}, the waited {}; the same {}, neither {}, unread {}",
                    m_gBufferWaits, GetSettings().waitSite == 1 ? "start" : "G-buffer", GetSettings().waitSite, m_submitWaits, m_horizonUsed.Mean(), m_lead.seconds * 1000.0, m_runtimeHorizon.Learned() ? m_runtimeHorizon.kept * 1000.0 : 0.0,
                    m_runtimeHorizon.Learned() ? "learned" : "not yet learned, the fallback used", off(m_offPredicted), off(m_offUnpredicted),
                    m_predictMoved.Mean(), m_headSpeed.Mean(), m_ownHeadUsed, m_ownHeadRuntime, OwnHeadOn() ? 1 : 0, m_poseCheck[0], m_poseCheck[1], m_poseCheck[2], m_poseCheck[3], m_poseCheck[4],
                    m_poseCheckLater[0], m_poseCheckLater[1], m_poseCheckLater[2], m_poseCheckLater[3], m_poseCheckLater[4]);
                m_gBufferWaits = m_submitWaits = 0;
                for (auto& d : m_offPredicted) for (auto& s : d) s.Reset();
                for (auto& d : m_offUnpredicted) for (auto& s : d) s.Reset();
                m_horizonUsed.Reset(); m_predictMoved.Reset(); m_headSpeed.Reset();
                m_ownHeadUsed = m_ownHeadRuntime = 0;
                std::fill(std::begin(m_poseCheck), std::end(m_poseCheck), 0);
                std::fill(std::begin(m_poseCheckLater), std::end(m_poseCheckLater), 0);
            }
            vr::TrackedDevicePose_t m_poses[vr::k_unMaxTrackedDeviceCount]{};
            bool m_havePoses = false, m_owed = false, m_worldSeen = false;
            double m_handoffMs = 0;   // PostPresentHandoff's time over CountWaits' frames
            int m_waitFrames = 0, m_lateWaits = 0, m_handoffs = 0;
            std::set<std::string> m_whereLogged;
            // [VR] bWaitAtGBuffer
            bool m_predicted = false, m_submitPosePending = false;
            int m_gBufferWaits = 0, m_submitWaits = 0;
            float m_vsyncToPhotons = -1;
            std::chrono::steady_clock::time_point m_predictAt{};
            vr::TrackedDevicePose_t m_predictedPoses[vr::k_unMaxTrackedDeviceCount]{}, m_unpredicted[vr::k_unMaxTrackedDeviceCount]{};
            vr::HmdMatrix34_t m_submitPose{}, m_submitted[2]{}, m_waitedHmd[2]{}, m_pairWaited[2]{};
            std::ofstream m_poseLog;   // [VR] bLogHeadPoses
            std::chrono::steady_clock::time_point m_poseLogStart{};
            std::uint64_t m_poseLogLines = 0;
            bool m_poseLogFailed = false;
            predict::Horizon m_runtimeHorizon;
            predict::OwnHead m_ownHead;   // [VR] bOwnHeadPrediction
            int m_ownHeadUsed = 0, m_ownHeadRuntime = 0;
            predict::Lead m_lead;
            predict::Spread m_offPredicted[3][2], m_offUnpredicted[3][2], m_horizonUsed, m_predictMoved, m_headSpeed;
            int m_poseCheck[5]{}, m_poseCheckLater[5]{};   // the compositor's frame pose: the submitted, the waited, the two the same, neither, unread
            bool m_poseCheckOwed = false;
            std::shared_mutex  m_live;
            vr::EDeviceActivityLevel m_level = vr::k_EDeviceActivityLevel_Unknown;
            vr::IVRSystem*     m_system = nullptr;
            vr::IVRCompositor* m_compositor = nullptr;
            std::uint32_t      m_width = 0, m_height = 0;
            float              m_hz = 0;
            EyeInfo            m_eye[2]{};
            int                m_waitErrors = 0, m_submitErrors = 0;
            std::uint64_t      m_frames = 0;
            KeyboardBox        m_keyboard;
        };

        // [Debug] bFakeHeadset=1: no runtime, a fixed pose and a made-up eye, so the whole path runs unattended.
        class FakeHeadset final : public Headset
        {
        public:
            bool Init(std::string&) override
            {
                // The Quest 2's own projection as SteamVR reported it on 2026-11-04 (left eye; the right mirrors it), so the
                // fake runs exercise the same asymmetric frustum as the real headset.
                m_eye[0] = EyeInfo{ -1.1503683f, 1.0f, -1.1917536f, 1.1106125f, { { 1, 0, 0, -0.0315f }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 } } };
                m_eye[1] = EyeInfo{ -1.0f, 1.1503683f, -1.1917536f, 1.1106125f, { { 1, 0, 0, 0.0315f }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 } } };
                REX::INFO("fake headset: 1600x1600 per eye, 72 Hz, the Quest 2's frustum, yaw {} pitch {} degrees", GetSettings().fakeYawDegrees, GetSettings().fakePitchDegrees);
                return true;
            }
            void Shutdown() override {}
            void RecommendedSize(std::uint32_t& a_w, std::uint32_t& a_h) const override { a_w = 1600; a_h = 1600; }
            const EyeInfo& Eye(int a_index) const override { return m_eye[a_index & 1]; }
            float RefreshHz() const override { return GetSettings().fakePaceHz > 0.0f ? GetSettings().fakePaceHz : 72.0f; }   // [Debug] fFakePaceHz
            const char* Name() const override { return "fake"; }
            // No controllers to pulse: each pulse asked for is logged instead, so a harness run can see a haptic cue land. The short ticks
            // (under 0.1 s) only the first 30 times; the longer ones the first 200.
            void Haptic(int a_hand, float a_seconds, float a_strength) override
            {
                static int s_short = 0, s_long = 0;
                int& said = a_seconds < 0.1f ? s_short : s_long;
                const int most = a_seconds < 0.1f ? 30 : 200;
                if (said >= most) return;
                ++said;
                REX::INFO("fake headset: a pulse in the {} hand, {:.2f} s at {:.2f}{}", a_hand == 0 ? "left" : "right", a_seconds, a_strength, said == most ? " (no more of these said)" : "");
            }
            // [Debug] sFakeKeyboard stands in for SteamVR's keyboard (KeyboardLogic.h ParseFake): no answer set, no keyboard, as with a
            // runtime that has none.
            bool ShowKeyboard(const std::string& a_description, const std::string& a_text, std::uint32_t a_max) override
            {
                const auto fake = keyboard::ParseFake(GetSettings().fakeKeyboard);
                if (!fake.on) return false;
                m_keyboard.Ask(a_description, a_text, a_max);
                std::scoped_lock l(m_keyboard.lock);
                m_keyboard.showPending = false;
                m_keyboard.up = true;
                m_keyboard.shownAt = std::chrono::steady_clock::now();
                REX::INFO("fake headset: the keyboard for '{}', '{}' in it, at most {}: up; it answers {} after {:.1f} s ([Debug] sFakeKeyboard)",
                    a_description, a_text, a_max, fake.done ? std::format("Done with '{}'", fake.text) : std::string("by closing"), fake.seconds);
                return true;
            }
            int KeyboardResult(std::string& a_text) override
            {
                {
                    std::scoped_lock l(m_keyboard.lock);
                    if (m_keyboard.hidePending) { m_keyboard.hidePending = false; m_keyboard.up = false; REX::INFO("fake headset: the keyboard taken down"); }
                }
                bool due = false;
                {
                    std::scoped_lock l(m_keyboard.lock);
                    const auto fake = keyboard::ParseFake(GetSettings().fakeKeyboard);
                    due = m_keyboard.up && std::chrono::duration<float>(std::chrono::steady_clock::now() - m_keyboard.shownAt).count() >= fake.seconds;
                }
                if (due) {
                    const auto fake = keyboard::ParseFake(GetSettings().fakeKeyboard);
                    REX::INFO("fake headset: the keyboard answers: {}", fake.done ? std::format("Done, '{}'", fake.text) : std::string("closed without Done"));
                    m_keyboard.Answer(fake.done ? 1 : 2, fake.text);
                }
                return m_keyboard.Take(a_text);
            }
            void HideKeyboard() override
            {
                std::scoped_lock l(m_keyboard.lock);
                if (m_keyboard.up) REX::INFO("fake headset: the keyboard taken down");
                m_keyboard.up = m_keyboard.hidePending = false;
                m_keyboard.result = 0;
            }
            Frame WaitFrame() override
            {
                // [VR] bLatePoseWait as OpenVRHeadset makes it: a frame whose world was drawn has its paced wait in WaitBeforeEyes.
                const bool late = GetSettings().latePoseWait && std::exchange(m_worldSeen, false);
                if (late) { m_owed = true; ++m_handoffs; }
                else { Pace(); m_owed = false; }
                if (GetSettings().latePoseWait && ++m_waitFrames == 3600) {
                    REX::INFO("fake headset: of {} frames, {} waited as the world's render started and were handed over without one {} times ([VR] bLatePoseWait); "
                        "{} of those waits at the left eye's G-buffer, their poses taken {:.2f} ms before its return ([VR] bWaitAtGBuffer {}); {} waits at the submit",
                        m_waitFrames, m_lateWaits, m_handoffs, m_gBufferWaits, m_gBufferWaits ? m_leadMs / m_gBufferWaits : 0.0, GetSettings().waitAtGBuffer ? 1 : 0, m_submitWaits);
                    m_waitFrames = m_lateWaits = m_handoffs = m_gBufferWaits = m_submitWaits = 0;
                    m_leadMs = 0;
                }
                Frame f = Build();
                f.late = late;
                return f;
            }
            Frame Build()
            {
                Frame f;
                f.head = HeadPose();
                const auto& st = GetSettings();
                for (int i = 0; i < 2; ++i) {
                    auto& h = f.hand[i];
                    h.tracked = true;
                    h.pose = f.head;
                    h.pose.pos[0] += i == 0 ? -0.2f : 0.2f;  // a hand either side, 40 cm below the head
                    h.pose.pos[1] -= 0.4f;
                    h.pose.pos[2] -= 0.3f;
                }
                f.hand[0].stickX = st.fakeLeftStickX; f.hand[0].stickY = st.fakeLeftStickY;
                f.hand[1].stickX = st.fakeRightStickX; f.hand[1].stickY = st.fakeRightStickY;
                f.hand[0].buttons = st.fakeLeftButtons; f.hand[1].buttons = st.fakeRightButtons;
                f.hand[0].trigger = (st.fakeLeftButtons & kTrigger) ? 1.0f : 0.0f;
                f.hand[1].trigger = (st.fakeRightButtons & kTrigger) ? 1.0f : 0.0f;
                ApplyFakeInput(f);
                HoldHeadWhenOff(f);
                return f;
            }


            Pose HeadPose()
            {
                Pose p; p.valid = true;
                p.pos[1] = 1.6f;
                const auto& st = GetSettings();
                const float a = st.fakeYawDegrees * 3.14159265f / 180.0f, c = std::cos(a), s = std::sin(a);
                const float b = st.fakePitchDegrees * 3.14159265f / 180.0f, cb = std::cos(b), sb = std::sin(b);
                // yaw about y (+a turns the headset's forward, -z, towards -x: its left), then pitch about x (+b looks up)
                const float yaw[3][3]{ { c, 0, s }, { 0, 1, 0 }, { -s, 0, c } };
                const float pitch[3][3]{ { 1, 0, 0 }, { 0, cb, -sb }, { 0, sb, cb } };
                for (int i = 0; i < 3; ++i)
                    for (int j = 0; j < 3; ++j) p.rot[i][j] = yaw[i][0] * pitch[0][j] + yaw[i][1] * pitch[1][j] + yaw[i][2] * pitch[2][j];
                return p;
            }
            // [Debug] fFakePaceHz: the frame is paced as SteamVR with ALVR paces it, so a harness run's frame time is the headset's: the
            // wait returns once the GPU has finished the frame just submitted (an event query at Submit), fFakePaceAfterGpuMs after it
            // (the compositor's and the stream's turn), and never sooner than a period after the last return. The headset's logs show
            // late frames as longer frames (16 ms, none shown twice), not a missed vsync, so there is no vsync grid here.
            bool Submit(ID3D11Texture2D* a_left, ID3D11Texture2D*, bool) override
            {
                if (m_owed) { m_owed = false; Pace(); ++m_submitWaits; m_predicted = false; }   // [VR] bLatePoseWait: a frame handed over that drew no world
                if (GetSettings().fakePaceHz <= 0.0f || !a_left) return true;
                if (!m_paceCtx) {
                    ID3D11Device* d = nullptr;
                    a_left->GetDevice(&d);
                    if (d) {
                        d->GetImmediateContext(&m_paceCtx);
                        D3D11_QUERY_DESC q{ D3D11_QUERY_EVENT, 0 };
                        if (FAILED(d->CreateQuery(&q, &m_paceDone))) m_paceDone = nullptr;
                        d->Release();
                        REX::INFO("fake headset: paced at {} Hz, {} ms after the GPU's done ([Debug] fFakePaceHz)", GetSettings().fakePaceHz, GetSettings().fakePaceAfterGpuMs);
                    }
                }
                if (m_paceCtx && m_paceDone) { m_paceCtx->End(m_paceDone); m_pacePending = true; m_paceSubmit = std::chrono::steady_clock::now(); }
                return true;
            }
            bool WaitBeforeEyes(Frame& a_poses) override
            {
                if (!GetSettings().latePoseWait) return false;
                m_worldSeen = true;
                if (!m_owed) return false;
                m_owed = false;
                Pace();
                ++m_lateWaits;
                if (std::exchange(m_predicted, false)) {   // [VR] bWaitAtGBuffer: the frame's poses were taken before it, this long
                    ++m_gBufferWaits;
                    m_leadMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - m_predictAt).count();
                }
                a_poses = Build();
                return true;
            }
            bool PredictBeforeWait(Frame& a_poses) override
            {
                if (!GetSettings().latePoseWait || !GetSettings().waitAtGBuffer) return false;
                m_worldSeen = true;
                if (!m_owed) return false;
                m_predicted = true;
                m_predictAt = std::chrono::steady_clock::now();
                a_poses = Build();
                if (const float err = GetSettings().fakePredictErrorDegrees; err != 0.0f && a_poses.head.valid) {   // [Debug] fFakePredictErrorDegrees
                    const float a = err * 3.14159265f / 180.0f, c = std::cos(a), sn = std::sin(a);
                    const float yaw[3][3]{ { c, 0, sn }, { 0, 1, 0 }, { -sn, 0, c } };
                    float r[3][3];
                    for (int i = 0; i < 3; ++i)
                        for (int j = 0; j < 3; ++j) r[i][j] = yaw[i][0] * a_poses.head.rot[0][j] + yaw[i][1] * a_poses.head.rot[1][j] + yaw[i][2] * a_poses.head.rot[2][j];
                    std::memcpy(a_poses.head.rot, r, sizeof r);
                }
                return true;
            }
            void Pace()
            {
                const auto& st = GetSettings();
                if (st.fakePaceHz <= 0.0f) return;
                using clock = std::chrono::steady_clock;
                // Spun, with a yield, not slept: a sleep here overshot by about half a millisecond (14.39 ms frames at 72 Hz, plx1).
                // [Debug] bFakePaceSleep: slept, as a runtime's blocking wait lets the CPU idle, overshoot and all (cfq0-3: the eyes 5.47 ms
                // on the render thread against 5.20 spun; the fastest cores' clocks the same).
                const bool sleep = st.fakePaceSleep;
                const auto spinUntil = [sleep](clock::time_point a_t) {
                    if (sleep) { std::this_thread::sleep_until(a_t); return; }
                    while (clock::now() < a_t) std::this_thread::yield();
                };
                if (m_pacePending && m_paceCtx && m_paceDone) {
                    while (m_paceCtx->GetData(m_paceDone, nullptr, 0, 0) == S_FALSE) {
                        if (sleep) std::this_thread::sleep_for(std::chrono::microseconds(100));
                        else std::this_thread::yield();
                    }
                    m_pacePending = false;
                    const auto done = clock::now();
                    m_paceTail += std::chrono::duration<double, std::milli>(done - m_paceSubmit).count();
                    spinUntil(done + std::chrono::microseconds(static_cast<long long>(st.fakePaceAfterGpuMs * 1000.0f)));
                }
                const auto period = std::chrono::nanoseconds(static_cast<long long>(1e9 / st.fakePaceHz));
                if (m_paceLast.time_since_epoch().count()) spinUntil(m_paceLast + period);
                m_paceLast = clock::now();
                if (++m_paceFrames == 600) {
                    REX::INFO("fake headset: the GPU done {:.2f} ms after the submit, a frame over 600 ([Debug] fFakePaceHz)", m_paceTail / 600.0);
                    m_paceFrames = 0; m_paceTail = 0;
                }
            }
        private:
            EyeInfo     m_eye[2]{};
            KeyboardBox m_keyboard;
            ID3D11DeviceContext* m_paceCtx = nullptr;
            ID3D11Query* m_paceDone = nullptr;
            bool m_pacePending = false;
            std::chrono::steady_clock::time_point m_paceLast{}, m_paceSubmit{};
            double m_paceTail = 0;
            int m_paceFrames = 0;
            bool m_owed = false, m_worldSeen = false, m_predicted = false;   // [VR] bLatePoseWait, as OpenVRHeadset's; bWaitAtGBuffer
            std::chrono::steady_clock::time_point m_predictAt{};
            double m_leadMs = 0;
            int m_waitFrames = 0, m_lateWaits = 0, m_handoffs = 0, m_gBufferWaits = 0, m_submitWaits = 0;
        };

        Headset* g_headset = nullptr;

        // [VR] bShutdownOnQuit: a thread of its own looks at the game's Main::quitGame every 20 ms and closes the headset's session once
        // it's set, while the game still runs: the frame that sets it may present no more. The headset stays g_headset, so nothing
        // reads a pointer taken away; its calls that reach the runtime then find no session (OpenVRHeadset::Shutdown).
        // [Game] bQuickExit: then the process ends there, before the game's teardown, which crashed in TESObjectCELL::GetMusicType
        // (0x1404cb273, the global at 0x1430eb310 already null) 2.3 s after the quit began, with SteamVR's -203 after it (the user's
        // play test, 2026-11-18 00:10:35), and raised R6025 at other quits. The log flushes each line as it's written.
        void WatchForQuit(Headset* a_headset)
        {
            std::thread([a_headset] {
                for (;;) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(20));
                    auto* const main = RE::Main::GetSingleton();
                    if (!main || !main->quitGame) continue;
                    const auto& s = GetSettings();
                    if (s.shutdownOnQuit) {
                        REX::INFO("headset: the game is quitting: {}'s session closed now, so the runtime sees the game go ([VR] bShutdownOnQuit)", a_headset->Name());
                        a_headset->Shutdown();
                    }
                    if (s.quickExit) {
                        REX::INFO("headset: the game's process ends now, before its own teardown ([Game] bQuickExit)");
                        REX::W32::TerminateProcess(REX::W32::GetCurrentProcess(), 0);
                    }
                    return;
                }
            }).detach();
        }
    }

    Headset* GetHeadset() { return g_headset; }

    bool InitHeadset()
    {
        const auto& s = GetSettings();
        if (!s.vrEnabled) { REX::INFO("headset: [VR] bEnabled=0, staying flat"); return false; }
        static OpenVRHeadset openvr;
        static FakeHeadset fake;
        Headset* chosen = nullptr;
        if (s.fakeHeadset) chosen = &fake;
        else if (s.backend == "openvr") chosen = &openvr;
        else if (s.backend == "openxr") chosen = OpenXRHeadset();
        else if (s.backend == "none") { REX::INFO("headset: [VR] sBackend=none, staying flat"); return false; }
        else { REX::ERROR("headset: unknown [VR] sBackend '{}' (openvr, openxr or none)", s.backend); return false; }
        std::string error;
        if (!chosen->Init(error)) {
            REX::ERROR("headset: {} failed: {}{}", chosen->Name(), error, s.requireHeadset ? " (bRequireHeadset=1)" : ", carrying on flat");
            if (s.requireHeadset) REX::FAIL("NGVR: the headset is required ([VR] bRequireHeadset=1) and {} failed: {}", chosen->Name(), error);
            return false;
        }
        g_headset = chosen;
        if (s.shutdownOnQuit || s.quickExit) WatchForQuit(chosen);
        return true;
    }

    void ShutdownHeadset()
    {
        if (g_headset) { g_headset->Shutdown(); g_headset = nullptr; }
    }
}
