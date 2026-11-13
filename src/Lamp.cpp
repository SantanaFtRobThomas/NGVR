#include "Lamp.h"

#include "Config.h"
#include "Hands.h"

#include <mutex>

// The game keeps the light as PlayerCharacter::niPipboyLight, a light of its own with no parent (" PtLight"), and each frame copies a
// node's rotation onto it that follows the player's heading alone: in power armor (phc0) its first row lay along the heading, its last
// straight up, whichever way the head looked, as NGVR keeps the player's pitch level. The armor's headlamp, which takes the Pip-Boy
// light's place (PipboyLightOverride_DO; defaultPowerArmorHeadlampLight, 0B48A0, is a spotlight without shadows, 70 degrees across),
// shines along that row, so it followed the head left and right but not up and down (the user's play test, 2026-11-13). The game's copy is in the player's UpdateActor3DPosition (Actor's virtual 0x12A, 0x140d7c430 in 1.11.240,
// the store at 0x140d7d16b), on a job thread: a hardware write watch on the light's world y.y found it (phw0), 315 writes in 3 s,
// one a frame, besides NGVR's own. A write from the render thread alone was lost to it (phc2). So the axes are worked out on the
// render thread and put on the light right after the game's copy, each frame: along the gaze, upright as the head is.
namespace ngvr::lamp
{
    namespace
    {
        std::mutex     g_lock;
        RE::NiMatrix3  g_rotate;
        bool           g_have = false;

        REL::THookVFT<void(RE::PlayerCharacter*)>* g_hook = nullptr;

        void Apply(RE::PlayerCharacter* a_player)
        {
            auto* light = a_player ? a_player->niPipboyLight.get() : nullptr;
            if (!light) return;
            RE::NiMatrix3 r;
            {
                std::scoped_lock lock(g_lock);
                if (!g_have) return;
                r = g_rotate;
            }
            light->local.rotate = r;
            light->world.rotate = r;
            static bool s_said = false;
            if (!s_said) {
                s_said = true;
                REX::INFO("lamp: the Pip-Boy light '{}' turned to the head's gaze ({:.2f} {:.2f} {:.2f}) after the game placed it ([Pipboy] bLightFollowsHead)",
                    light->name.c_str(), r.entry[0][0], r.entry[0][1], r.entry[0][2]);
            }
        }

        void HookedUpdate3DPosition(RE::PlayerCharacter* a_player)
        {
            (*g_hook)(a_player);
            if (GetSettings().pipboyLightFollowsHead) Apply(a_player);
        }
    }

    void Update()
    {
        const auto& s = GetSettings();
        if (!s.pipboyLightFollowsHead) return;
        const auto& at = hands::LastTargets();
        if (!at.valid) return;
        // Its rows are its axes, as the game's camera's are (RowsToMat in Stereo.cpp): with the game's own, level, row 0 lay along the
        // heading, row 1 to the left and row 2 straight up (phc3), and the light shines along row 0. Laid out as columns, the first
        // build tipped that row up as the head went down, and the lamp lit nothing (phc8 against phc9, no lamp: 0 added anywhere).
        const auto forward = math::Normalized(at.gazeForward);
        auto right = math::Cross(forward, at.gazeUp);
        if (math::Length(right) < 1e-4f) return;
        right = math::Normalized(right);
        const auto up = math::Cross(right, forward);
        RE::NiMatrix3 r;
        r.entry[0] = { forward.x, forward.y, forward.z, 0 };
        r.entry[1] = { -right.x, -right.y, -right.z, 0 };   // left
        r.entry[2] = { up.x, up.y, up.z, 0 };
        std::scoped_lock lock(g_lock);
        g_rotate = r;
        g_have = true;
    }

    void Install()
    {
        // Actor's virtual 0x12A, UpdateActor3DPosition (RE/A/Actor.h), in the player's own table only.
        static REL::THookVFT<void(RE::PlayerCharacter*)> hook{ "PlayerCharacter::UpdateActor3DPosition", REL::Offset{ RE::VTABLE::PlayerCharacter[0].offset() },
            0x12A, &HookedUpdate3DPosition };
        g_hook = &hook;
        hook.Init();
        const bool ok = hook.Enable();
        REX::INFO("lamp: PlayerCharacter::UpdateActor3DPosition vtable hook {} ([Pipboy] bLightFollowsHead={})", ok ? "installed" : "FAILED",
            GetSettings().pipboyLightFollowsHead ? 1 : 0);
    }
}
