#include "Actions.h"
#include "ActionsLogic.h"
#include "Camera.h"
#include "Config.h"

#include <array>
#include <atomic>
#include <chrono>
#include <format>
#include <intrin.h>
#include <new>
#include <string>

// Each frame the game's input event queue hands its new events, made by its devices from the keyboard, mouse and pad, to each receiver
// of them: PlayerControls and MenuControls, both BSInputEventReceiver, whose slot 0 is PerformInputProcessing(the first new event).
// The queue (0x143273ae0, set by its constructor 0x141672a30, which pools 30 ButtonEvents) calls each through 0x141673ae0: it walks
// its list from +0x1480 past the events older than the receiver's count, sets that to its own (+0x1490), and calls slot 0 (measured:
// both called from 0x141673b74). Each receiver walks the list and offers every event to each handler, unless the event's handled is 2
// (stop); the handler's CanProcess decides by the user event, its OnButtonEvent and the rest by the event's type (decompiled:
// PlayerControls' 0x140ddbe50 and its step per event 0x140ddc350, MenuControls' 0x141074af0). PlayerControls makes ButtonEvents of its
// own on the stack, with timeCode -1, and passes the events on to a third receiver, at +0x38 of what looks like PlayerCamera.
//
// The pad's own events, measured (bLogInputEvents, evl1): one per frame while a button is down, device 2, the XInput bit as the code
// (Y 0x8000 'Jump', A 0x1000 'Activate'), value 1, held rising from 0; one as it's let go, value 0 and the whole time held. PlayerControls
// gets each first and leaves it handled 1 (continue) for MenuControls. NGVR's events are made the same and put before the game's first
// new event, once a frame for each receiver, the same objects for both so a handled one stays handled.
//
// Scenes and menus turn groups of actions off through BSInputEnableManager, and the handlers ask it themselves before they act: the
// POV handler at 0x140dda436 calls 0x141668c20 (ID 2268248) with its group 0x20 and acts only on true; the look handler at 0x140ddf39d
// calls 0x141668d20 (ID 2268249). Both IDs sit beside the manager's own AllocateNewLayer (2268244) and EnableUserEvent (2268263). So an
// event of NGVR's, like the pad's, leaves disabled false. CommonLibF4's layout of the manager doesn't fit 1.11.240: read from it, the
// cached flags were 0 with play going on, and its layers 100 zeros.
//
// The vtables in 1.11.240, each from the address library and, independently, from its own RTTI (the complete object locator before it,
// offset 0, so slot 0 is PerformInputProcessing): PlayerControls 0x142571a30 (ID 1410640, .?AVPlayerControls@@ at 0x14300c320),
// MenuControls 0x1425b1ca8 (ID 897854, .?AVMenuControls@@ at 0x143075258), ButtonEvent 0x142538af8 (ID 1072871, .?AVButtonEvent@@ at
// 0x142ff84d0).
namespace ngvr::actions
{
    namespace
    {
        using Receive = void(RE::BSInputEventReceiver*, const RE::InputEvent*);
        REL::THookVFT<Receive>* g_player = nullptr;
        REL::THookVFT<Receive>* g_menu = nullptr;
        std::atomic<int> g_logged{ 0 };
        constexpr int kMaxLogged = 600;

        // What the XInput side wants held, by slot, as the pad button whose gameplay action to send.
        std::array<std::atomic<std::uint32_t>, kSlots> g_padBit{};
        std::array<std::atomic<bool>, kSlots>          g_down{};
        std::atomic<bool>                              g_sending{ false };

        // The main thread's side.
        struct Slot
        {
            std::uint32_t      padBit = 0;    // what it was resolved for
            RE::BSFixedString  userEvent;     // the game's gameplay action on that pad button, empty if none
            std::uint32_t      groups = 0;    // its enable groups
            Track              track;
            RE::ButtonEvent*   event = nullptr;
        };
        std::array<Slot, kSlots> g_slots{};
        alignas(RE::ButtonEvent) std::byte g_raw[kSlots][sizeof(RE::ButtonEvent)];
        std::array<RE::ButtonEvent*, kSlots> g_batch{};
        int           g_batchCount = 0;
        std::uint64_t g_batchSerial = ~0ull;
        std::uint64_t g_delivered[2]{ ~0ull, ~0ull };

        double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

        // A ButtonEvent of NGVR's own, the game's vtable on it, its fields as the queue's constructor leaves its pooled ones.
        RE::ButtonEvent* MakeEvent(int a_slot)
        {
            auto* e = new (g_raw[a_slot]) RE::ButtonEvent();
            *reinterpret_cast<std::uintptr_t*>(e) = RE::VTABLE::ButtonEvent[0].address();
            e->device = RE::INPUT_DEVICE::kGamepad;
            e->deviceID = 0;
            e->eventType = RE::INPUT_EVENT_TYPE::kButton;
            e->next = nullptr;
            e->timeCode = static_cast<std::uint32_t>(-1);
            e->handled = RE::InputEvent::HANDLED_RESULT::kUnhandled;
            return e;
        }

        // The gameplay action the game's control map puts on a pad button, and its enable groups.
        void Resolve(Slot& a_slot, std::uint32_t a_padBit)
        {
            a_slot.padBit = a_padBit;
            a_slot.userEvent = RE::BSFixedString{};
            a_slot.groups = 0;
            auto* const map = RE::ControlMap::GetSingleton();
            const auto* const context = map ? map->controlMaps[std::to_underlying(RE::UserEvents::INPUT_CONTEXT_ID::kMainGameplay)] : nullptr;
            if (!context || a_padBit == 0) return;
            for (const auto& m : context->deviceMappings[std::to_underlying(RE::INPUT_DEVICE::kGamepad)]) {
                if (static_cast<std::uint32_t>(m.inputKey) != a_padBit) continue;
                a_slot.userEvent = m.eventID;
                a_slot.groups = static_cast<std::uint32_t>(m.userEventGroupFlag.underlying());
                REX::INFO("actions: the pad's {:#x} is '{}' in gameplay, groups {:#x}", a_padBit, m.eventID.c_str(), a_slot.groups);
                return;
            }
            REX::INFO("actions: the pad's {:#x} has no gameplay action", a_padBit);
        }

        bool InGameplay()
        {
            auto* const map = RE::ControlMap::GetSingleton();
            if (!map || map->contextPriorityStack.empty()) return false;
            const auto top = map->contextPriorityStack.back().get();
            static int s_said = -2;
            if (static_cast<int>(top) != s_said) {
                s_said = static_cast<int>(top);
                REX::INFO("actions: the game's input context is now {} ({} deep)", s_said, map->contextPriorityStack.size());
            }
            return top == RE::UserEvents::INPUT_CONTEXT_ID::kMainGameplay;
        }

        // Once a frame, at whichever receiver comes first: each slot's event for this frame, if it has one.
        void Build()
        {
            const auto serial = GetLatestFrame().serial;
            if (serial == g_batchSerial) return;
            g_batchSerial = serial;
            g_batchCount = 0;
            const auto& s = GetSettings();
            const bool sending = s.sendActions && InGameplay();
            g_sending = sending;
            const double now = Now();
            // For tests: the player's weapon out or away, which a held ReadyWeapon changes.
            if (s.logInputEvents) {
                static int s_drawn = -1;
                auto* const player = RE::PlayerCharacter::GetSingleton();
                const int drawn = player && player->GetWeaponMagicDrawn() ? 1 : 0;
                if (drawn != s_drawn) { s_drawn = drawn; REX::INFO("actions: the player's weapon is {}", drawn ? "drawn" : "away"); }
            }
            for (int i = 0; i < kSlots; ++i) {
                auto& slot = g_slots[i];
                const auto bit = g_padBit[i].load();
                if (bit != slot.padBit) Resolve(slot, bit);
                const bool down = sending && g_down[i].load() && !slot.userEvent.empty();
                const Step step = StepTrack(slot.track, down, now);
                if (!step.emit) continue;
                if (!slot.event) slot.event = MakeEvent(i);
                auto* e = slot.event;
                e->strUserEvent = slot.userEvent;
                e->idCode = static_cast<std::int32_t>(slot.padBit);
                e->disabled = false;   // as the pad's own: the handlers ask the enable manager themselves
                e->value = step.value;
                e->heldDownSecs = step.held;
                e->handled = RE::InputEvent::HANDLED_RESULT::kUnhandled;
                e->next = nullptr;
                g_batch[g_batchCount++] = e;
                if ((step.value == 0.0f || step.held == 0.0f) && g_logged < kMaxLogged) {
                    ++g_logged;
                    REX::INFO("actions: '{}' {}{}", slot.userEvent.c_str(), step.value != 0.0f ? "pressed" : "let go after ",
                        step.value != 0.0f ? std::string{} : std::format("{:.2f} s", step.held));
                }
            }
        }

        // NGVR's events for this frame before the receiver's first new one, once for each receiver.
        const RE::InputEvent* WithOurs(int a_receiver, const RE::InputEvent* a_head)
        {
            Build();
            if (g_delivered[a_receiver] == g_batchSerial) return a_head;
            g_delivered[a_receiver] = g_batchSerial;
            if (g_batchCount == 0 || GetSettings().skipActionEvents) return a_head;
            for (int i = 0; i < g_batchCount; ++i) g_batch[i]->next = i + 1 < g_batchCount ? g_batch[i + 1] : const_cast<RE::InputEvent*>(a_head);
            return g_batch[0];
        }

        // [Debug] bLogInputEvents: who calls each receiver, and each button event while one is down and as it's let go.
        void LogEvents(const char* a_who, const RE::InputEvent* a_head, void* a_caller)
        {
            static void* s_caller[2]{};
            const int which = a_who[0] == 'P' ? 0 : 1;
            if (s_caller[which] != a_caller) {
                s_caller[which] = a_caller;
                REX::INFO("actions: {} called from {:#x}", a_who, reinterpret_cast<std::uintptr_t>(a_caller));
            }
            for (auto* e = a_head; e && g_logged < kMaxLogged; e = e->next) {
                const auto type = e->eventType.get();
                if (type == RE::INPUT_EVENT_TYPE::kButton) {
                    const auto* b = static_cast<const RE::ButtonEvent*>(e);
                    if (b->value == 0.0f && b->heldDownSecs == 0.0f) continue;
                    // A held button: its first three events and then every tenth.
                    if (b->value != 0.0f && b->heldDownSecs > 0.02f && (e->timeCode % 10) != 0 && e->timeCode != static_cast<std::uint32_t>(-1)) continue;
                    ++g_logged;
                    REX::INFO("actions: {} event {:#x} button device {} id {} code {:#x} '{}'{} value {:.2f} held {:.3f} time {} handled {}", a_who,
                        reinterpret_cast<std::uintptr_t>(e), static_cast<int>(e->device.get()), e->deviceID, b->idCode, b->QRawUserEvent().c_str(),
                        b->disabled ? " disabled" : "", b->value, b->heldDownSecs, e->timeCode, static_cast<int>(e->handled.get()));
                } else if (type == RE::INPUT_EVENT_TYPE::kThumbstick) {
                    static int s_sticks = 0;
                    if (s_sticks >= 6) continue;
                    ++s_sticks;
                    ++g_logged;
                    const auto* id = static_cast<const RE::IDEvent*>(e);
                    REX::INFO("actions: {} event {:#x} thumbstick device {} code {:#x} '{}' time {}", a_who, reinterpret_cast<std::uintptr_t>(e),
                        static_cast<int>(e->device.get()), id->idCode, id->QRawUserEvent().c_str(), e->timeCode);
                }
            }
        }

        void HookedPlayer(RE::BSInputEventReceiver* a_this, const RE::InputEvent* a_head)
        {
            const auto* head = GetSettings().sendActions ? WithOurs(0, a_head) : a_head;
            if (GetSettings().logInputEvents) LogEvents("PlayerControls", head, _ReturnAddress());
            (*g_player)(a_this, head);
        }

        void HookedMenu(RE::BSInputEventReceiver* a_this, const RE::InputEvent* a_head)
        {
            const auto* head = GetSettings().sendActions ? WithOurs(1, a_head) : a_head;
            if (GetSettings().logInputEvents) LogEvents("MenuControls", head, _ReturnAddress());
            (*g_menu)(a_this, head);
        }
    }

    void Hold(int a_slot, std::uint32_t a_padBit, bool a_down)
    {
        if (a_slot < 0 || a_slot >= kSlots) return;
        g_padBit[a_slot] = a_padBit;
        g_down[a_slot] = a_down;
    }

    bool Sending() { return g_sending.load(); }

    void Install()
    {
        const auto& s = GetSettings();
        if (!s.logInputEvents && !s.sendActions) return;
        static REL::THookVFT<Receive> player{ "PlayerControls::PerformInputProcessing", REL::Offset{ RE::VTABLE::PlayerControls[0].offset() }, 0, &HookedPlayer };
        static REL::THookVFT<Receive> menu{ "MenuControls::PerformInputProcessing", REL::Offset{ RE::VTABLE::MenuControls[0].offset() }, 0, &HookedMenu };
        g_player = &player;
        g_menu = &menu;
        player.Init();
        menu.Init();
        const bool a = player.Enable(), b = menu.Enable();
        REX::INFO("actions: PlayerControls and MenuControls input hooks {} {}; bSendActions={}", a ? "installed" : "FAILED", b ? "installed" : "FAILED",
            s.sendActions ? 1 : 0);
    }
}
