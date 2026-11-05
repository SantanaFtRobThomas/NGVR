#include "Workshop.h"
#include "Config.h"

#include "RE/W/Workshop.h"
#include "RE/W/WorkshopMenu.h"

#include <cstring>
#include <mutex>

namespace ngvr::workshop
{
    namespace
    {
        void InstallNoObjectLimit()
        {
            if (!GetSettings().workshopNoObjectLimit) { REX::INFO("workshop: [Workshop] bNoObjectLimit=0, settlements keep the game's object limit"); return; }
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) {
                REX::WARN("workshop: the object limit is only known for 1.11.240; settlements keep it");
                return;
            }
            // How full a settlement's budget is: max(draws / max draws, triangles / max triangles), capped at 1.0 (Address Library 2194881,
            // 0x14037d6c0 in 1.11.240; no name in CommonLibF4). Its only six callers are WorkshopMenu's (re/text.asm): the menu's input at
            // 0x140b2d771, 0x140b2d811 and 0x140b2d8a3, CheckAndSetItemForPlacement (2224991) at 0x140b2e98f, UpdateButtonText (2224992) at
            // 0x140b2ed39, each comparing it with 1.0, and 0x140b336d4, whose result goes to WorkshopMenu::lastBudget (+0x420), the meter.
            // Answering 0 passes every gate and empties the meter, while the game still counts what's built.
            const auto at = REL::Relocation<std::uintptr_t>{ REL::ID{ 2194881 } }.address();
            const std::uint8_t expected[]{ 0x8B, 0x05 };   // mov eax,[rip+...], the draw count
            if (std::memcmp(reinterpret_cast<const void*>(at), expected, sizeof expected) != 0) {
                REX::WARN("workshop: the budget function isn't where expected ({:#x}); settlements keep the object limit", at);
                return;
            }
            const std::uint8_t empty[]{ 0x0F, 0x57, 0xC0, 0xC3 };   // xorps xmm0,xmm0; ret
            if (!REL::WriteSafe(at, empty, sizeof empty)) { REX::WARN("workshop: couldn't write the budget function at {:#x}", at); return; }
            REX::INFO("workshop: no settlement object limit, the budget reads empty, at {:#x}", at);
        }

        std::mutex g_workshopMutex;
        RE::ObjectRefHandle g_workshop;

        const char* NameOf(RE::TESObjectREFR* a_ref)
        {
            auto* base = a_ref ? a_ref->GetObjectReference() : nullptr;
            const char* name = base ? RE::TESFullName::GetFullName(*base).data() : nullptr;
            return name && *name ? name : "(no name)";
        }

        struct PlacedLog final : RE::BSTEventSink<RE::Workshop::ItemPlacedEvent>
        {
            RE::BSEventNotifyControl ProcessEvent(const RE::Workshop::ItemPlacedEvent& a_event, RE::BSTEventSource<RE::Workshop::ItemPlacedEvent>*) override
            {
                auto* item = a_event.placedItem.get();
                REX::INFO("workshop: placed {} ({:08X}, base {:08X}) at {:.0f} {:.0f} {:.0f}", NameOf(item), item ? item->GetFormID() : 0,
                    item && item->GetObjectReference() ? item->GetObjectReference()->GetFormID() : 0, item ? item->data.location.x : 0.0f,
                    item ? item->data.location.y : 0.0f, item ? item->data.location.z : 0.0f);
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        struct ModeLog final : RE::BSTEventSink<RE::Workshop::WorkshopModeEvent>
        {
            RE::BSEventNotifyControl ProcessEvent(const RE::Workshop::WorkshopModeEvent& a_event, RE::BSTEventSource<RE::Workshop::WorkshopModeEvent>*) override
            {
                auto* w = a_event.workshop.get();
                REX::INFO("workshop: mode {} on {:08X}", a_event.start ? "started" : "ended", w ? w->GetFormID() : 0);
                std::scoped_lock l(g_workshopMutex);
                g_workshop = a_event.start && w ? w->GetHandle() : RE::ObjectRefHandle{};
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        // For the log: the workshop's own menu sounds, which say whether a press placed something (PutDown) or was refused (PutDownFail).
        REL::THook<void*(const char*)>* g_soundHook = nullptr;
        void* HookedSoundLookup(const char* a_name)
        {
            if (a_name && std::strncmp(a_name, "UIWorkshop", 10) == 0) REX::INFO("workshop: sound {}", a_name);
            return (*g_soundHook)(a_name);
        }

        double g_lastBudget = -1;
        bool g_menuSeen = false;
        float g_lastCount[4]{ -1, -1, -1, -1 };
    }

    void InstallPatches()
    {
        InstallNoObjectLimit();
    }

    void OnGameData()
    {
        if (!GetSettings().workshopLog) return;
        static PlacedLog placed;
        static ModeLog mode;
        RE::Workshop::RegisterForItemPlaced(&placed);
        RE::Workshop::RegisterForWorkshopModeEvent(&mode);
        // UIUtils::PlayMenuSound (Address Library 2249707, 0x141086570 in 1.11.240; WorkshopMenu calls it with the sounds' names, re/text.asm
        // 0x140b2d6a3 to 0x140b2d7da) still holds the name in rcx at its first call, +0xD. Only for the log, and only on 1.11.240.
        if (REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 }) {
            static REL::THook<void*(const char*)> sound{ "workshop log: menu sounds", REL::ID{ 2249707 }, 0xD, &HookedSoundLookup };
            g_soundHook = &sound;
            const bool ok = *reinterpret_cast<const std::uint8_t*>(REL::Relocation<std::uintptr_t>{ REL::ID{ 2249707 } }.address() + 0xD) == 0xE8 && sound.Init() && sound.Enable();
            REX::INFO("workshop: menu sound log {}", ok ? "on" : "FAILED");
        }
        if (auto* av = RE::ActorValue::GetSingleton()) {
            auto id = [](const RE::ActorValueInfo* a_info) { return a_info ? a_info->GetFormID() : 0u; };
            REX::INFO("workshop: the budget's actor values: current draws {:08X}, max draws {:08X}, current triangles {:08X}, max triangles {:08X}; player owned {:08X}",
                id(av->workshopCurrentDraws), id(av->workshopMaxDraws), id(av->workshopCurrentTriangles), id(av->workshopMaxTriangles), id(av->workshopPlayerOwned));
        }
        REX::INFO("workshop: logging workshop mode and what's placed");
    }

    void Update()
    {
        if (!GetSettings().workshopLog) return;
        auto* ui = RE::UI::GetSingleton();
        static const RE::BSFixedString menuName(RE::WorkshopMenu::MENU_NAME);
        auto menu = ui ? ui->GetMenu(menuName) : nullptr;
        auto* workshopMenu = menu ? static_cast<RE::WorkshopMenu*>(menu.get()) : nullptr;
        if (!workshopMenu) { if (g_menuSeen) REX::INFO("workshop: the menu is gone"); g_menuSeen = false; g_lastBudget = -1; return; }
        g_menuSeen = true;
        // The meter's value, which WorkshopMenu keeps from the budget function each frame (re/text.asm 0x140b336d4 to the compare at 0x140b33751).
        const double budget = static_cast<double>(workshopMenu->lastBudget);
        if (budget != g_lastBudget) REX::INFO("workshop: the meter reads {:.3f}", budget);
        g_lastBudget = budget;
        // What's being placed and whether it may go down: the placement status (Address Library 4797145, 0x1430f6ee6 in 1.11.240, written
        // with PlacementStatusValue's values by the placement solver, re/text.asm 0x140381d19 and the sites near it; docs/BASE-BUILDING.md).
        if (REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 }) {
            static std::int32_t lastStatus = -1;
            static std::uint32_t lastItem = 0xFFFFFFFF;
            static std::int32_t lastRow = -1;
            const std::int32_t status = *REL::Relocation<std::int8_t*>{ REL::ID{ 4797145 } }.get();
            const auto itemRef = RE::Workshop::GetPlacementItem()->get();
            const std::uint32_t item = itemRef ? itemRef->GetFormID() : 0;
            const std::int32_t row = *RE::Workshop::GetCurrentRow();
            if (status != lastStatus || item != lastItem || row != lastRow)
                REX::INFO("workshop: placing {:08X} {}, status {}, menu row {}", item, itemRef ? NameOf(itemRef.get()) : "(nothing)", status, row);
            lastStatus = status; lastItem = item; lastRow = row;
        }
        // The workshop's own count of what's built, which placing adds to whatever the meter says.
        RE::ObjectRefHandle handle;
        { std::scoped_lock l(g_workshopMutex); handle = g_workshop; }
        const auto workshop = handle.get();
        auto* av = RE::ActorValue::GetSingleton();
        if (!workshop || !av) return;
        RE::ActorValueInfo* const which[4]{ av->workshopCurrentDraws, av->workshopMaxDraws, av->workshopCurrentTriangles, av->workshopMaxTriangles };
        float now[4]{};
        for (int i = 0; i < 4; ++i) now[i] = which[i] ? workshop->GetActorValue(*which[i]) : -1;
        if (std::memcmp(now, g_lastCount, sizeof now) != 0)
            REX::INFO("workshop: {:08X} has {:.0f} draws of {:.0f}, {:.0f} triangles of {:.0f}", workshop->GetFormID(), now[0], now[1], now[2], now[3]);
        std::memcpy(g_lastCount, now, sizeof now);
    }
}
