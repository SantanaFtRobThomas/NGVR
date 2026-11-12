// Vats.cpp - [VATS]: the game's VATS, changed where FO4VR changed it. See Vats.h and HANDOFF, "VATS as FO4VR has it".
//
// The flat game's VATSMenu (1.11.240; vtable ID 853256, 0x1425418c0, RTTI .?AVVATSMenu@@) keeps its work in a private object, a
// VATSMenuPrivate::VatsMenuObj (vtable 0x142541a80, RTTI .?AVVatsMenuObj@VATSMenuPrivate@@), at the menu's +0xe8: built there by the
// menu's constructor (0x140b15284, 0x140b15368), read there by the menu's methods (0x140b15921, 0x140b159ef, 0x140b15da0). The object
// makes the input layer as it's built (0x140b176da): every user event off, then kVATS, kMenu and kLooking (0x80a) on, and kMovement
// with [VATS] bVATSMovementEvents. FO4VR 1.2.72's builds the same layer with kFighting as well (0x84a). The layer is kept at the
// object's +0x1508: made there by AllocateNewLayer (0x140b17383, 0x1416688c0), turned off there for its playback (0x140b19920), let go
// there as the object goes (0x140b17eec). BSInputEnableManager::EnableUserEvent is 2268263 (0x14166a620), called with the menu's
// sender, 2, as the object's own calls are. The manager's own record of the layer (its debug name, 'VATS Menu Input Layer', and its
// wrapper at the layer's ID) is checked before the layer is touched.
#include "Vats.h"
#include "Config.h"

#include <atomic>

namespace ngvr::vats
{
    namespace
    {
        constexpr std::uintptr_t kObjOffset = 0xe8;          // the menu's VatsMenuObj
        constexpr std::uintptr_t kObjVtable = 0x2541a80;     // VatsMenuObj's vtable, from the game's base
        constexpr std::uintptr_t kLayerOffset = 0x1508;      // the object's input layer

        std::atomic<bool> g_fires{ false };
        const void*       g_letThrough = nullptr;   // the menu whose layer has fighting let through
        bool              g_known = false;          // the build checked once: 1.11.240
        bool              g_ok = false;

        bool Known()
        {
            if (!g_known) {
                g_known = true;
                g_ok = REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 };
                if (!g_ok) REX::WARN("vats: VATSMenu's input layer is only known for 1.11.240; [VATS] bFire does nothing");
            }
            return g_ok;
        }

        // [VATS] bShowHands: the game culls the first person's root while VATS is up (vat1: 'skeleton.nif' culled, WEAPON not); FO4VR
        // keeps it drawn. Put back each frame after the game's update, before the eyes are drawn. The game shows it again as VATS goes.
        void ShowHands(const Settings& a_s, const char* a_where)
        {
            if (!a_s.vatsShowHands) return;
            auto* const player = RE::PlayerCharacter::GetSingleton();
            auto* const root = player ? player->firstPerson3D.get() : nullptr;
            if (!root || !root->GetAppCulled()) return;
            root->SetAppCulled(false);
            static int s_said = 0;
            if (a_s.vatsLog && s_said < 20) {
                ++s_said;
                REX::INFO("vats: the first person's root was culled in VATS {}; drawn again", a_where);
            }
        }
    }

    void Update()
    {
        const auto& s = GetSettings();
        static const RE::BSFixedString kVats{ "VATSMenu" };
        auto* const ui = RE::UI::GetSingleton();
        const bool open = ui && ui->GetMenuOpen(kVats);
        static bool s_wasOpen = false;
        if (!open) {
            if (s_wasOpen && s.vatsLog) REX::INFO("vats: VATSMenu gone");
            s_wasOpen = false;
            g_letThrough = nullptr;
            g_fires = false;
            return;
        }
        s_wasOpen = true;
        ShowHands(s, "after the camera's update");
        if (!s.vatsFire || !Known()) {
            g_fires = false;
            return;
        }
        const auto menu = ui->GetMenu(kVats);
        if (!menu) {
            g_fires = false;
            return;
        }
        if (menu.get() != g_letThrough) {
            const auto address = reinterpret_cast<std::uintptr_t>(menu.get());
            if (*reinterpret_cast<const std::uintptr_t*>(address) != RE::VTABLE::VATSMenu[0].address()) {
                REX::WARN("vats: VATSMenu isn't the game's own menu; fighting not let through");
                g_letThrough = menu.get();
                g_fires = false;
                return;
            }
            const auto obj = *reinterpret_cast<const std::uintptr_t*>(address + kObjOffset);
            if (!obj || *reinterpret_cast<const std::uintptr_t*>(obj) != REL::Offset{ kObjVtable }.address()) {
                REX::WARN("vats: VATSMenu's +{:#x} isn't its VatsMenuObj; fighting not let through", kObjOffset);
                g_letThrough = menu.get();
                g_fires = false;
                return;
            }
            auto* const layer = *reinterpret_cast<RE::BSInputEnableLayer**>(obj + kLayerOffset);
            auto* const manager = RE::BSInputEnableManager::GetSingleton();
            if (!layer || !manager) {
                REX::WARN("vats: VATSMenu has no input layer yet");
                g_fires = false;
                return;
            }
            // The manager keeps each layer's flags, wrapper and debug name at the layer's ID: the menu's must be the one it named.
            const auto id = layer->layerID;
            static const RE::BSFixedString kName{ "VATS Menu Input Layer" };
            const bool named = id < manager->debugNames.size() && id < manager->layerWrappers.size() && id < manager->layers.size() &&
                               manager->debugNames[id] == kName && manager->layerWrappers[id].get() == layer;
            if (!named) {
                REX::WARN("vats: VatsMenuObj's +{:#x} ({}, ID {}) isn't the manager's 'VATS Menu Input Layer'; fighting not let through",
                    kLayerOffset, static_cast<const void*>(layer), id);
                g_letThrough = menu.get();
                g_fires = false;
                return;
            }
            const auto before = manager->layers[id].inputUserEvents.underlying();
            const bool done = manager->EnableUserEvent(id, RE::UserEvents::USER_EVENT_FLAG::kFighting, true, RE::UserEvents::SENDER_ID::kMenu);
            REX::INFO("vats: VATSMenu up; fighting let through its input layer {} ({}: {:#x} to {:#x}), as FO4VR's: the trigger fires", id,
                done ? "done" : "refused", before, manager->layers[id].inputUserEvents.underlying());
            g_letThrough = menu.get();
        }
        g_fires = true;
    }

    void BeforeEyes()
    {
        const auto& s = GetSettings();
        if (!s.vatsShowHands) return;
        static const RE::BSFixedString kVats{ "VATSMenu" };
        auto* const ui = RE::UI::GetSingleton();
        if (ui && ui->GetMenuOpen(kVats)) ShowHands(s, "before the eyes");
    }

    bool TriggerFires() { return g_fires.load(); }
}
