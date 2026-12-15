#include "Lamp.h"

#include "Config.h"
#include "Hands.h"

#include <mutex>

// the game turns the light each frame on a job thread (store 0x140d7d16b), so a render-thread write alone was lost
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
        // rows are its axes, as the game's camera's: row 0 forward is the beam, row 1 left, row 2 up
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
        // virtual 0x12A of Actor, UpdateActor3DPosition (RE/A/Actor.h), hooked in the player's own table only
        static REL::THookVFT<void(RE::PlayerCharacter*)> hook{ "PlayerCharacter::UpdateActor3DPosition", REL::Offset{ RE::VTABLE::PlayerCharacter[0].offset() },
            0x12A, &HookedUpdate3DPosition };
        g_hook = &hook;
        hook.Init();
        const bool ok = hook.Enable();
        REX::INFO("lamp: PlayerCharacter::UpdateActor3DPosition vtable hook {} ([Pipboy] bLightFollowsHead={})", ok ? "installed" : "FAILED",
            GetSettings().pipboyLightFollowsHead ? 1 : 0);
    }
}
