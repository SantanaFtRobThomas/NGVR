#include "Camera.h"
#include "Config.h"
#include "MathLogic.h"

namespace ngvr
{
    namespace
    {
        std::mutex g_poseMutex;
        Pose       g_pose;

        math::Mat3 ToMat(const RE::NiMatrix3& m)
        {
            math::Mat3 r;
            for (int i = 0; i < 3; ++i) { r.m[i][0] = m.entry[i].x; r.m[i][1] = m.entry[i].y; r.m[i][2] = m.entry[i].z; }
            return r;
        }
        void FromMat(const math::Mat3& r, RE::NiMatrix3& m)
        {
            for (int i = 0; i < 3; ++i) { m.entry[i].x = r.m[i][0]; m.entry[i].y = r.m[i][1]; m.entry[i].z = r.m[i][2]; }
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

        void ApplyHeadset(RE::PlayerCamera* a_cam)
        {
            const auto& s = GetSettings();
            if (!s.headTracking) return;
            const Pose pose = GetLatestPose();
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
            RE::NiUpdateData data;
            root->UpdateDownwardPass(data, 0);
            // The render camera may not hang off the root: set it as well.
            if (auto* worldCam = RE::Main::WorldRootCamera(); worldCam && worldCam->parent != root) {
                FromMat(world, worldCam->world.rotate);
                worldCam->UpdateWorldData(&data);
            }
        }

        REL::THookVFT<void(RE::PlayerCamera*)>* g_updateHook = nullptr;
        std::uint32_t g_frames = 0;

        void HookedUpdate(RE::PlayerCamera* a_cam)
        {
            (*g_updateHook)(a_cam);
            ++g_frames;
            const bool logFrame = GetSettings().logCamera && (g_frames == 1 || g_frames == 120 || g_frames % 1200 == 0);
            if (logFrame) { REX::INFO("camera: frame {} before", g_frames); LogCameraTree(a_cam); }
            ApplyHeadset(a_cam);
            if (logFrame) { REX::INFO("camera: frame {} after", g_frames); LogCameraTree(a_cam); }
        }
    }

    void SetLatestPose(const Pose& a_pose) { std::scoped_lock l(g_poseMutex); g_pose = a_pose; }
    Pose GetLatestPose() { std::scoped_lock l(g_poseMutex); return g_pose; }

    bool InstallCameraHook()
    {
        // TESCamera's virtual table: 0 dtor, 1 SetCameraRoot, 2 SetEnabled, 3 Update (RE/T/TESCamera.h).
        static REL::THookVFT<void(RE::PlayerCamera*)> hook{ "PlayerCamera::Update", REL::Offset{ RE::VTABLE::PlayerCamera[0].offset() }, 3, &HookedUpdate };
        g_updateHook = &hook;
        hook.Init();
        const bool ok = hook.Enable();
        REX::INFO("camera: PlayerCamera::Update hook {}", ok ? "installed" : "FAILED");
        return ok;
    }
}
