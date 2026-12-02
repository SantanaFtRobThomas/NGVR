#include "Minigames.h"
#include "Config.h"
#include "Lockpick.h"

#include <atomic>
#include <chrono>
#include <cstring>
#include <format>
#include <string>

namespace ngvr::minigames
{
    namespace
    {
        bool At(std::uintptr_t a_offset, std::uintptr_t a_expected) { return a_offset == a_expected; }
        std::uintptr_t OffsetOf(std::uint64_t a_id) { return REL::ID{ a_id }.address() - REX::FModule::GetExecutingModule().GetBaseAddress(); }

        // Each game function used here, by its Address Library ID, at the offset read in text.asm: none is called unless all match.
        struct Known { std::uint64_t id; std::uintptr_t offset; const char* what; };
        constexpr Known kKnown[]{
            { 2209069, 0x6cea10, "CanHackGateCheck" },
            { 2197777, 0x442430, "BGSTerminal::GetHackDifficultyLockLevel" },
            { 2209076, 0x6ced10, "GetExperienceReward" },
            { 2230428, 0xca71b0, "Actor::RewardExperience" },
            { 2249707, 0x1086570, "UIUtils::PlayMenuSound" },
            { 2202651, 0x563650, "the reference's unlock" },
            { 2199751, 0x4a43d0, "the story event manager" },
            { 2232866, 0xd52190, "the TerminalHacked event" },
        };

        // ---- Lockpicking ----
        constexpr std::uintptr_t kLockAdvance = 0x106b200;     // LockpickingMenu::AdvanceMovie, IMenu slot 4
        constexpr std::uintptr_t kUnlockTime = 0x33130a0;      // the unlock's tick count, 0 till the lock turns all the way
        constexpr std::uintptr_t kLockTarget = 0x33130a8;      // the locked reference
        REL::THookVFT<void(RE::IMenu*, float, std::uint64_t)>* g_advance = nullptr;
        bool                      g_lockSkipHooked = false;   // [Lockpick] bSkip with the hook in
        std::atomic<std::int64_t> g_lockSkippedAt{ 0 };       // the last skip, steady ms; 0 once its tutorial box is answered
        std::int64_t              g_lockStampedAt = 0;        // this menu's unlock stamped, steady ms (the menu's thread)
        std::atomic<bool>         g_lockGaveUp{ false };      // this menu never closed after its stamp: shown as without bSkip

        std::int64_t NowMs()
        {
            return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        }

        void HookedLockAdvance(RE::IMenu* a_menu, float a_delta, std::uint64_t a_time)
        {
            auto* const target = *reinterpret_cast<RE::TESObjectREFR**>(REL::Offset{ kLockTarget }.address());
            // [Lockpick] bSkip: the menu opens only for a lock the player can pick, its target set first (OpenLockpickingMenu,
            // 0x14106b740), so none of it is shown or worked: no bVR, no bWorld copy (made the frame before the skip and left 250 ms in
            // the world: the play log of 2 December, item 61), its picture and lock hidden, the world drawn behind it (HideForSkip).
            auto& unlockTime = *reinterpret_cast<std::uint64_t*>(REL::Offset{ kUnlockTime }.address());
            if (unlockTime == 0) g_lockGaveUp = false;   // a new lock (OpenLockpickingMenu zeroes it, 0x14106b755), or not yet stamped
            bool skip = GetSettings().lockpickSkip && a_menu && target && !g_lockGaveUp;
            // The success runs the frame after the stamp. Should the menu still be up 2 s on, it's shown as without bSkip, not left
            // invisible, modal and pausing.
            if (skip && unlockTime != 0 && g_lockStampedAt && NowMs() - g_lockStampedAt > 2000) {
                g_lockGaveUp = true;
                skip = false;
                lockpick::ShowAfterSkip(a_menu);
                REX::WARN("minigames: the lock on {:08X} still up 2 s after its skip: its menu shown ([Lockpick] bSkip)", target->GetFormID());
            }
            if (!skip) {
                lockpick::OnAdvance(a_menu);   // [Lockpick] bVR, bLog
            } else {
                const bool ready = *reinterpret_cast<const bool*>(reinterpret_cast<const std::byte*>(a_menu) + 0x1b0);   // its 3D set up
                if (ready && unlockTime == 0) {
                    unlockTime = 1;   // the tick count (GetTickCount64, 0x1424402c8) at boot: past any fUnlockDoorDelay
                    g_lockSkippedAt = g_lockStampedAt = NowMs();
                    RE::UIUtils::PlayMenuSound("UILockpickingUnlock");
                    REX::INFO("minigames: the lock on {:08X} opened without the minigame: the game's own success follows ([Lockpick] bSkip)", target->GetFormID());
                }
            }
            (*g_advance)(a_menu, a_delta, a_time);
            if (skip) lockpick::HideForSkip(a_menu);   // [Lockpick] bSkip
            else lockpick::AfterAdvance(a_menu);       // [Lockpick] bWorld
        }

        // ---- Hacking ----
        constexpr std::uintptr_t kTerminalActivate = 0x4424e0;   // BGSTerminal::Activate, slot 0x40
        constexpr std::uintptr_t kHackGateCall = 0x4428ea;       // its call to CanHackGateCheck
        constexpr std::uintptr_t kHackXpBase = 0x2929750;        // the float hack success passes GetExperienceReward
        constexpr std::uintptr_t kHackEventIndex = 0x2f29ba0;    // BGSHackTerminal's story event index, as hack success reads it

        struct Activation { RE::BGSTerminal* terminal = nullptr; RE::TESObjectREFR* ref = nullptr; RE::TESObjectREFR* by = nullptr; bool gatePassed = false; };
        thread_local Activation t_activation;
        REL::THookVFT<bool(RE::BGSTerminal*, RE::TESObjectREFR*, RE::TESObjectREFR*, RE::TESBoundObject*, std::int32_t)>* g_activate = nullptr;
        REL::THook<bool(RE::LOCK_LEVEL)>* g_gate = nullptr;

        // The game's hack success (0x140b124f0's), for the terminal just activated, before its menu is up.
        void Hack(const Activation& a_a)
        {
            auto* const player = RE::PlayerCharacter::GetSingleton();
            const int level = static_cast<int>(a_a.terminal->GetHackDifficultyLockLevel(a_a.ref));
            const int difficulty = level >= 0 && level <= 3 ? level + 1 : 1;
            const float base = *reinterpret_cast<const float*>(REL::Offset{ kHackXpBase }.address());
            const float xp = RE::GamePlayFormulas::GetExperienceReward(RE::GamePlayFormulas::ExperienceActivity::kHackComputer,
                static_cast<RE::DifficultyLevel>(difficulty), base);
            player->RewardExperience(xp, false, nullptr, nullptr);
            RE::UIUtils::PlayMenuSound("UITerminalPasswordGood");
            static REL::Relocation<void (*)(RE::TESObjectREFR*)> unlock{ REL::ID{ 2202651 } };
            unlock(a_a.ref);
            static REL::Relocation<RE::BGSStoryEventManager* (*)()> manager{ REL::ID{ 2199751 } };
            const RE::BGSHackTerminal story(a_a.ref, 1);
            const std::uint32_t index = *reinterpret_cast<const std::uint32_t*>(REL::Offset{ kHackEventIndex }.address());
            if (auto* const m = manager()) m->AddEvent(index, &story);
            const RE::ObjectRefHandle handle = a_a.ref->GetHandle();
            static REL::Relocation<void (*)(const RE::ObjectRefHandle*)> hacked{ REL::ID{ 2232866 } };
            hacked(&handle);
            auto* const lock = a_a.ref->GetLock();
            REX::INFO("minigames: terminal {:08X} hacked without the minigame: hacking level {}, {:.0f} XP (base {:.1f}), {} ([Terminal] bSkipHacking)",
                a_a.ref->GetFormID(), level, xp, base, lock && (lock->flags & 1) ? "STILL LOCKED" : "unlocked");
        }

        bool HookedHackGate(RE::LOCK_LEVEL a_level)
        {
            const bool passes = (*g_gate)(a_level);
            auto& a = t_activation;
            if (passes && a.terminal && a.ref && a.by == RE::PlayerCharacter::GetSingleton()) a.gatePassed = true;
            if (!passes && a.ref && a.by == RE::PlayerCharacter::GetSingleton())
                REX::INFO("minigames: terminal {:08X}: hacking level {} is beyond the player's perks: the game's answer ([Terminal] bSkipHacking)",
                    a.ref->GetFormID(), static_cast<int>(a_level));
            return passes;
        }

        bool HookedTerminalActivate(RE::BGSTerminal* a_terminal, RE::TESObjectREFR* a_ref, RE::TESObjectREFR* a_by, RE::TESBoundObject* a_object, std::int32_t a_count)
        {
            const Activation was = t_activation;
            t_activation = { a_terminal, a_ref, a_by };
            const bool result = (*g_activate)(a_terminal, a_ref, a_by, a_object, a_count);
            const Activation done = t_activation;
            t_activation = was;
            // After Activate, not at the gate: its crime check for hacking (0x140442928 on) reads the lock after the gate, and the menu is
            // only queued here, set up hacked or not as the UI opens it (0x140b0ba14).
            if (result && done.gatePassed && GetSettings().terminalSkipHacking) {
                auto* const lock = done.ref->GetLock();
                if (lock && (lock->flags & 1)) Hack(done);
            }
            return result;
        }

        bool Calls(std::uintptr_t a_site, std::uint8_t a_op, std::uintptr_t a_target)
        {
            const auto at = REL::Offset{ a_site }.address();
            const auto* p = reinterpret_cast<const std::uint8_t*>(at);
            if (p[0] != a_op) return false;
            std::int32_t rel;
            std::memcpy(&rel, p + 1, 4);
            return at + 5 + rel == REL::Offset{ a_target }.address();
        }

        std::uintptr_t SlotTarget(std::uint64_t a_vtableId, std::size_t a_slot)
        {
            return *reinterpret_cast<const std::uintptr_t*>(REL::ID{ a_vtableId }.address() + a_slot * sizeof(void*)) - REX::FModule::GetExecutingModule().GetBaseAddress();
        }
    }

    void Install()
    {
        const auto& s = GetSettings();
        const bool lockFrames = s.lockpickSkip || s.lockpickVR || s.lockpickLog || s.lockpickWorld;   // the menu's frames: the skip, and Lockpick.cpp's
        if (!lockFrames && !s.terminalSkipHacking) return;
        if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) {
            REX::WARN("minigames: only known for 1.11.240: [Lockpick] bSkip, bVR and [Terminal] bSkipHacking do nothing");
            return;
        }
        if (lockFrames) {
            const auto vtable = RE::VTABLE::LockpickingMenu[0].id();
            if (!At(SlotTarget(vtable, 4), kLockAdvance)) {
                REX::WARN("minigames: LockpickingMenu's AdvanceMovie isn't where known ({:#x}): [Lockpick] bSkip and bVR do nothing", SlotTarget(vtable, 4));
            } else {
                static REL::THookVFT<void(RE::IMenu*, float, std::uint64_t)> advance{ "LockpickingMenu::AdvanceMovie", RE::VTABLE::LockpickingMenu[0], 4, &HookedLockAdvance };
                g_advance = &advance;
                const bool ok = advance.Init() && advance.Enable();
                REX::INFO("minigames: the lockpicking menu's frames ([Lockpick] bSkip {}, bVR {}, bLog {}): {}", s.lockpickSkip ? 1 : 0, s.lockpickVR ? 1 : 0,
                    s.lockpickLog ? 1 : 0, ok ? "hooked" : "FAILED");
                g_lockSkipHooked = ok && s.lockpickSkip;
                if (ok) lockpick::Install();
            }
        }
        if (s.terminalSkipHacking) {
            std::string wrong;
            for (const auto& k : kKnown)
                if (const auto at = OffsetOf(k.id); !At(at, k.offset)) wrong += std::format(" {} at {:#x}, not {:#x};", k.what, at, k.offset);
            const auto vtable = RE::VTABLE::BGSTerminal[0].id();
            if (!At(SlotTarget(vtable, 0x40), kTerminalActivate)) wrong += std::format(" BGSTerminal::Activate at {:#x};", SlotTarget(vtable, 0x40));
            if (!Calls(kHackGateCall, 0xE8, 0x6cea10)) wrong += " the gate's call;";
            if (!wrong.empty()) {
                REX::WARN("minigames: hacking isn't as known:{} [Terminal] bSkipHacking does nothing", wrong);
            } else {
                static REL::THookVFT<bool(RE::BGSTerminal*, RE::TESObjectREFR*, RE::TESObjectREFR*, RE::TESBoundObject*, std::int32_t)> activate{
                    "BGSTerminal::Activate", RE::VTABLE::BGSTerminal[0], 0x40, &HookedTerminalActivate };
                static REL::THook<bool(RE::LOCK_LEVEL)> gate{ "BGSTerminal::Activate: the hacking gate", REL::Offset{ kHackGateCall }, 0, &HookedHackGate };
                g_activate = &activate;
                g_gate = &gate;
                const bool ok = activate.Init() && gate.Init() && activate.Enable() && gate.Enable();
                REX::INFO("minigames: hacking skipped for a terminal you can hack ([Terminal] bSkipHacking): {}", ok ? "hooked" : "FAILED");
            }
        }
    }

    bool SkipsLocks() { return g_lockSkipHooked && !g_lockGaveUp.load(); }

    bool LockSkippedRecently()
    {
        const auto at = g_lockSkippedAt.load();
        return at != 0 && NowMs() - at < 5000;
    }

    void LockTutorialAnswered() { g_lockSkippedAt = 0; }
}
