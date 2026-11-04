#include "Camera.h"
#include "Config.h"
#include "MathLogic.h"

namespace ngvr
{
    namespace
    {
        std::mutex g_poseMutex;
        Frame      g_frame;

        // NiMatrix3 keeps the local axes as its rows (row-vector convention: world = local * M), seen in the game on
        // 2026-11-04: the camera root's rows were (right, forward, up) and the NiCamera's (forward, up, right). MathLogic
        // works with column vectors, so the stored matrix is transposed on the way in and out.
        math::Mat3 ToMat(const RE::NiMatrix3& m)
        {
            math::Mat3 r;
            for (int i = 0; i < 3; ++i) { r.m[0][i] = m.entry[i].x; r.m[1][i] = m.entry[i].y; r.m[2][i] = m.entry[i].z; }
            return r;
        }
        void FromMat(const math::Mat3& r, RE::NiMatrix3& m)
        {
            for (int i = 0; i < 3; ++i) { m.entry[i].x = r.m[0][i]; m.entry[i].y = r.m[1][i]; m.entry[i].z = r.m[2][i]; }
        }
        std::string Row(const RE::NiMatrix3& m, int i) { return std::format("[{:+.3f} {:+.3f} {:+.3f}]", m.entry[i].x, m.entry[i].y, m.entry[i].z); }
        std::string Mat(const RE::NiMatrix3& m) { return Row(m, 0) + Row(m, 1) + Row(m, 2); }

        void LogCameraTree(RE::PlayerCamera* a_cam)
        {
            auto* root = a_cam->cameraRoot.get();
            auto* worldCam = RE::Main::WorldRootCamera();
            REX::INFO("camera: root {:p} '{}' parent {:p}; world camera {:p} '{}' parent {:p}; state {}",
                static_cast<void*>(root), root ? root->name.c_str() : "-", root ? static_cast<void*>(root->parent) : nullptr,
                static_cast<void*>(worldCam), worldCam ? worldCam->name.c_str() : "-", worldCam ? static_cast<void*>(worldCam->parent) : nullptr,
                a_cam->currentState ? static_cast<int>(a_cam->currentState->id.get()) : -1);
            if (root) {
                for (const auto& c : root->children)
                    REX::INFO("camera:   child {:p} '{}'", static_cast<void*>(c.get()), c ? c->name.c_str() : "-");
                REX::INFO("camera: root local rot {} trans ({:.1f} {:.1f} {:.1f}); world rot {} trans ({:.1f} {:.1f} {:.1f})",
                    Mat(root->local.rotate), root->local.translate.x, root->local.translate.y, root->local.translate.z,
                    Mat(root->world.rotate), root->world.translate.x, root->world.translate.y, root->world.translate.z);
            }
            if (worldCam) {
                REX::INFO("camera: world camera world rot {} trans ({:.1f} {:.1f} {:.1f}); frustum l {:.3f} r {:.3f} t {:.3f} b {:.3f} n {:.1f} f {:.0f}",
                    Mat(worldCam->world.rotate), worldCam->world.translate.x, worldCam->world.translate.y, worldCam->world.translate.z,
                    worldCam->viewFrustum.left, worldCam->viewFrustum.right, worldCam->viewFrustum.top, worldCam->viewFrustum.bottom,
                    worldCam->viewFrustum.near, worldCam->viewFrustum.far);
            }
            if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                const auto& a = player->data.angle;
                REX::INFO("camera: player angle ({:.3f} {:.3f} {:.3f}) rad, heading {:.1f} deg", a.x, a.y, a.z, math::Deg(a.z));
            }
        }

        // Snap turn: a flick of the right stick past fSnapTurnThreshold turns the player by iSnapTurnDegrees once; the
        // stick has to come back under the threshold before the next. The camera follows through the heading below.
        bool g_snapArmed = true;
        void SnapTurn(const Frame& a_frame)
        {
            const auto& s = GetSettings();
            if (s.snapTurnDegrees <= 0) return;
            const float x = a_frame.hand[1].stickX;
            if (std::fabs(x) < s.snapTurnThreshold) { g_snapArmed = true; return; }
            if (!g_snapArmed) return;
            g_snapArmed = false;
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) return;
            // The engine's heading is clockwise from north; stick right turns right (clockwise).
            player->data.angle.z += math::Rad(static_cast<float>(s.snapTurnDegrees)) * (x > 0 ? 1.0f : -1.0f);
            while (player->data.angle.z > math::kPi) player->data.angle.z -= 2 * math::kPi;
            while (player->data.angle.z < -math::kPi) player->data.angle.z += 2 * math::kPi;
            REX::DEBUG("camera: snap turn {} to heading {:.1f}", x > 0 ? "right" : "left", math::Deg(player->data.angle.z));
        }

        void ApplyHeadset(RE::PlayerCamera* a_cam)
        {
            const auto& s = GetSettings();
            if (!s.headTracking) return;
            const Frame frame = GetLatestFrame();
            SnapTurn(frame);
            const Pose pose = frame.head;
            if (!pose.valid) return;
            auto* root = a_cam->cameraRoot.get();
            if (!root) return;

            const math::CameraAxes axes{ s.cameraForwardAxis, s.cameraUpAxis, s.cameraRightAxis };
            // The game's own look direction this frame gives the heading the headset's forward is laid onto.
            const math::Mat3 gameRot = ToMat(root->world.rotate);
            const float heading = math::HeadingOf(math::Mul(gameRot, math::AxisVec(axes.forward)));

            math::Mat3 hmd;
            std::memcpy(hmd.m, pose.rot, sizeof hmd.m);
            math::Gaze gz = math::GazeOf(hmd);
            const math::Mat3 turn = math::RotZ(-heading);
            gz.forward = math::Mul(turn, gz.forward);
            gz.up = math::Mul(turn, gz.up);
            gz.right = math::Mul(turn, gz.right);
            const math::Mat3 world = math::CameraRotation(gz, axes);

            // world = parentWorld * local
            math::Mat3 local = world;
            if (root->parent) local = math::Mul(math::Transpose(ToMat(root->parent->world.rotate)), world);
            FromMat(local, root->local.rotate);
            // Height: the headset's height above the floor plus fHeightOffset, over the player's feet (the game's own
            // eye height otherwise). The root's parent has no offset here (its world equals its local).
            if (s.heightFromHeadset) {
                if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                    const float units = math::kUnitsPerMetre * s.worldScale;
                    root->local.translate.z = player->data.location.z + (pose.pos[1] + s.heightOffset) * units;
                }
            }
            if (s.skipCameraUpdatePass) return;
            RE::NiUpdateData data;
            root->UpdateDownwardPass(data, 0);
            // The render camera may not hang off the root: set it as well.
            if (auto* worldCam = RE::Main::WorldRootCamera(); worldCam && worldCam->parent != root) {
                FromMat(world, worldCam->world.rotate);
                worldCam->UpdateWorldData(&data);
            }
        }

        REL::THookVFT<void(RE::PlayerCamera*)>* g_updateHook = nullptr;
        REL::THook<void(RE::PlayerCamera*)>*    g_callHookA = nullptr;
        REL::THook<void(RE::PlayerCamera*)>*    g_callHookB = nullptr;
        std::uint32_t g_frames = 0, g_viaVft = 0, g_viaA = 0, g_viaB = 0;

        void AfterUpdate(RE::PlayerCamera* a_cam)
        {
            ++g_frames;
            if (g_frames == 1 || g_frames % 1200 == 0)
                REX::INFO("camera: update {} (via vtable {}, call site A {}, call site B {})", g_frames, g_viaVft, g_viaA, g_viaB);
            const bool logFrame = GetSettings().logCamera && (g_frames == 1 || g_frames == 120 || g_frames % 1200 == 0);
            if (logFrame) { REX::INFO("camera: frame {} before", g_frames); LogCameraTree(a_cam); }
            ApplyHeadset(a_cam);
            if (logFrame) { REX::INFO("camera: frame {} after", g_frames); LogCameraTree(a_cam); }
        }

        void HookedUpdate(RE::PlayerCamera* a_cam) { (*g_updateHook)(a_cam); ++g_viaVft; AfterUpdate(a_cam); }
        void HookedCallA(RE::PlayerCamera* a_cam) { (*g_callHookA)(a_cam); ++g_viaA; AfterUpdate(a_cam); }
        void HookedCallB(RE::PlayerCamera* a_cam) { (*g_callHookB)(a_cam); ++g_viaB; AfterUpdate(a_cam); }
    }

    void SetLatestFrame(const Frame& a_frame) { std::scoped_lock l(g_poseMutex); g_frame = a_frame; }
    Frame GetLatestFrame() { std::scoped_lock l(g_poseMutex); return g_frame; }

    bool InstallCameraHook()
    {
        // TESCamera's virtual table: 0 dtor, 1 SetCameraRoot, 2 SetEnabled, 3 Update (RE/T/TESCamera.h).
        static REL::THookVFT<void(RE::PlayerCamera*)> hook{ "PlayerCamera::Update", REL::Offset{ RE::VTABLE::PlayerCamera[0].offset() }, 3, &HookedUpdate };
        g_updateHook = &hook;
        hook.Init();
        bool ok = hook.Enable();
        REX::INFO("camera: PlayerCamera::Update vtable hook {}", ok ? "installed" : "FAILED");
        // The game also calls PlayerCamera::Update (0x140827c80 in 1.11.240, the vtable's slot 3) directly, bypassing the
        // vtable, from two places in PlayerCamera's own code: re/text.asm `call 0x140827c80` at 0x141026035 and 0x1410273a6.
        if (REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 }) {
            static REL::THook<void(RE::PlayerCamera*)> callA{ "PlayerCamera::Update call A", REL::Offset{ 0x1026035 }, 0, &HookedCallA };
            static REL::THook<void(RE::PlayerCamera*)> callB{ "PlayerCamera::Update call B", REL::Offset{ 0x10273a6 }, 0, &HookedCallB };
            g_callHookA = &callA;
            g_callHookB = &callB;
            callA.Init();
            callB.Init();
            const bool a = callA.Enable(), b = callB.Enable();
            REX::INFO("camera: direct call hooks A {} B {}", a ? "installed" : "FAILED", b ? "installed" : "FAILED");
            ok = ok && a && b;
        } else {
            REX::WARN("camera: direct call sites of PlayerCamera::Update are only known for 1.11.240; head tracking may not apply");
        }
        return ok;
    }
}
