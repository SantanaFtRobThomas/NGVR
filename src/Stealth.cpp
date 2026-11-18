#include "Stealth.h"
#include "Forever.h"

#include "Config.h"

#include <atomic>

// The game's stealth look is PlayerCharacter::SetRefraction (vtable slot 0xE8, TESObjectREFR's in RE/A/Actor.h's listing). In 1.11.240
// it's 0x140d5c8f0: the address library's ID 2232942, and independently the slot read from PlayerCharacter's vtable 0x14256c938 (ID
// 1400465, and the complete object locator before it names .?AVPlayerCharacter@@). It calls 0x142179c90 (ID 2316429) on the first-person
// 3D and the third-person 3D in turn: on each shape's shader property (BSGeometry +0x138, properties[1]) that sets flag 2, kTempRefraction,
// through BSShaderProperty::SetFlag (0x142169460, ID 2316281, CommonLibF4's ID::BSShaderProperty::SetFlag), and on a lighting shader
// also flag 13, kRefractionClamp, and the material's refraction power. Turning it off clears the same two flags. Here, after the game's
// call turns it on, the two flags come off every shape under the first-person WEAPON node, and again each frame while it stays on, for a
// weapon drawn or swapped under it. The arms keep the game's look unless bSolidArms takes it off everything in first person. On the fake
// headset the game's look leaves nothing of the arms or the Pip-Boy in either eye (sbs1), where the flat game shows a shimmer.
namespace ngvr::stealth
{
    namespace
    {
        REL::THookVFT<void(RE::PlayerCharacter*, bool, float)>* g_hook = nullptr;
        std::atomic<bool> g_on{ false };   // the game's last SetRefraction on the player turned it on
        int g_loggedClears = 0;

        constexpr auto kTemp = RE::BSShaderProperty::EShaderPropertyFlag::kTempRefraction;
        constexpr auto kClamp = RE::BSShaderProperty::EShaderPropertyFlag::kRefractionClamp;

        // Takes the game's refraction off every shape under a_node; how many had it.
        int ClearUnder(RE::NiAVObject* a_node, int a_depth)
        {
            if (!a_node || a_depth > 40) return 0;
            if (auto* const node = a_node->IsNode()) {
                int n = 0;
                for (auto& child : node->children) n += ClearUnder(child.get(), a_depth + 1);
                return n;
            }
            auto* const shape = a_node->IsGeometry();
            auto* const property = shape ? netimmerse_cast<RE::BSShaderProperty*>(shape->properties[1].get()) : nullptr;
            if (!property || !property->flags.all(kTemp)) return 0;
            property->SetFlag(kTemp, false);
            property->SetFlag(kClamp, false);
            return 1;
        }

        // The weapon's shapes, or with bSolidArms everything in first person: arms, hands, the Pip-Boy and the weapon.
        int ClearWeapon(RE::PlayerCharacter* a_player)
        {
            static const RE::BSFixedString& s_weapon = Forever<RE::BSFixedString>("WEAPON");
            auto* const fp = a_player ? a_player->firstPerson3D.get() : nullptr;
            if (!fp) return 0;
            return GetSettings().stealthSolidArms ? ClearUnder(fp, 0) : ClearUnder(fp->GetObjectByName(s_weapon), 0);
        }

        void LogClears(int a_count, const char* a_when)
        {
            if (a_count <= 0 || g_loggedClears >= 12) return;
            ++g_loggedClears;
            REX::INFO("stealth: the game's refraction taken off {} shapes {} ([Stealth] {})", a_count, a_when,
                GetSettings().stealthSolidArms ? "bSolidArms, everything in first person" : "bSolidWeapon, the weapon's");
        }

        void HookedSetRefraction(RE::PlayerCharacter* a_this, bool a_enable, float a_power)
        {
            (*g_hook)(a_this, a_enable, a_power);
            const bool was = g_on.exchange(a_enable);
            if (GetSettings().stealthLog && was != a_enable)
                REX::INFO("stealth: the game {} its refraction on you (power {:.2f})", a_enable ? "turned on" : "turned off", a_power);
            if (a_enable) LogClears(ClearWeapon(a_this), "as the game turned it on");
        }
    }

    void Install()
    {
        if (!GetSettings().stealthSolidWeapon && !GetSettings().stealthSolidArms) return;
        static REL::THookVFT<void(RE::PlayerCharacter*, bool, float)> hook{ "PlayerCharacter::SetRefraction",
            REL::Offset{ RE::VTABLE::PlayerCharacter[0].offset() }, 0xE8, &HookedSetRefraction };
        g_hook = &hook;
        hook.Init();
        const bool ok = hook.Enable();
        REX::INFO("stealth: PlayerCharacter::SetRefraction vtable hook {} ([Stealth] bSolidWeapon={}, bSolidArms={})", ok ? "installed" : "FAILED",
            GetSettings().stealthSolidWeapon ? 1 : 0, GetSettings().stealthSolidArms ? 1 : 0);
    }

    void Update()
    {
        if (!g_hook || !g_on.load(std::memory_order_relaxed)) return;
        LogClears(ClearWeapon(RE::PlayerCharacter::GetSingleton()), "on a weapon put in the hand since");
    }
}
