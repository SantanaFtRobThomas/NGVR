#include "Stealth.h"
#include "Forever.h"

#include "Config.h"

#include <atomic>

// slot 0xE8 of PlayerCharacter's vtable 0x14256c938 (id 1400465) is SetRefraction, 0x140d5c8f0 (id 2232942); it sets kTempRefraction and kRefractionClamp
namespace ngvr::stealth
{
    namespace
    {
        REL::THookVFT<void(RE::PlayerCharacter*, bool, float)>* g_hook = nullptr;
        std::atomic<bool> g_on{ false };
        int g_loggedClears = 0;

        constexpr auto kTemp = RE::BSShaderProperty::EShaderPropertyFlag::kTempRefraction;
        constexpr auto kClamp = RE::BSShaderProperty::EShaderPropertyFlag::kRefractionClamp;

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
