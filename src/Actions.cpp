#include "Actions.h"
#include "Forever.h"
#include "ActionsLogic.h"
#include "Camera.h"
#include "CallSite.h"
#include "Config.h"
#include "Debug.h"
#include "InputLogic.h"
#include "MenuRef.h"
#include "RouteLogic.h"
#include "Vats.h"

#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <format>
#include <intrin.h>
#include <mutex>
#include <new>
#include <string>
#include <windows.h>

// the queue 0x143273ae0 calls each receiver's slot 0 through 0x141673ae0; vtables PlayerControls id 1410640, MenuControls id 897854, ButtonEvent id 1072871
namespace ngvr::actions
{
    namespace
    {
        using Receive = void(RE::BSInputEventReceiver*, const RE::InputEvent*);
        REL::THookVFT<Receive>* g_player = nullptr;
        REL::THookVFT<Receive>* g_menu = nullptr;
        std::atomic<int> g_logged{ 0 };
        constexpr int kMaxLogged = 600;

        // the XInput side writes each slot's held state here and reads back whether it goes as an action
        std::array<std::atomic<bool>, kSlots>          g_down{};
        std::array<std::atomic<bool>, kSlots>          g_pressed{};
        std::array<std::atomic<bool>, kSlots>          g_takes{};
        std::atomic<bool>                              g_inPlay{ false };
        std::atomic<int>                               g_top{ -1 };
        std::atomic<int>                               g_stack[kStackKept]{};
        std::atomic<int>                               g_stackSize{ 0 };
        std::atomic<std::uint32_t>                     g_contextPads[route::kContexts]{};
        std::atomic<bool>                              g_contextPadsRead{ false };
        // indexed by pad bit, triggers 16 and 17; written once, before g_contextPadsRead is set
        int                                            g_contextKeys[route::kContexts][18]{};
        std::array<std::atomic<std::uint32_t>, kSlots> g_fallback{};
        std::array<std::atomic<std::uint32_t>, kSlots> g_promptPad{};
        std::array<std::atomic<bool>, kSlots>          g_melee{};
        std::atomic<std::uint32_t>                     g_jumpPad{ 0 };
        std::atomic<std::uint32_t>                     g_jumpCode{ 0 };
        std::atomic<bool>                              g_airborne{ false };

        // the main thread's side
        struct Slot
        {
            std::string        text;
            bool               resolved = false;
            RE::BSFixedString  userEvent;
            RE::INPUT_DEVICE   device = RE::INPUT_DEVICE::kGamepad;
            std::uint32_t      code = 0;
            Track              track;
            Repress            repress;
            bool               toPrompt = false;
            RE::ButtonEvent*   event = nullptr;
            RE::ButtonEvent*   eventJet = nullptr;
            bool                            down = false;
            std::array<Seen, 3>             seen{};
            std::array<RE::ButtonEvent*, 3> own{};
            std::array<std::uint64_t, 3>    ownSerial{ ~0ull, ~0ull, ~0ull };
            std::array<std::uint64_t, 3>    pressSerial{ ~0ull, ~0ull, ~0ull };
        };
        std::array<Slot, kSlots>& g_slots = Forever<std::array<Slot, kSlots>>();
        alignas(RE::ButtonEvent) std::byte g_raw[kSlots][sizeof(RE::ButtonEvent)];
        alignas(RE::ButtonEvent) std::byte g_rawJet[kSlots][sizeof(RE::ButtonEvent)];
        alignas(RE::ButtonEvent) std::byte g_rawOwn[3][kSlots][sizeof(RE::ButtonEvent)];
        std::array<RE::ButtonEvent*, kSlots> g_batch{};
        std::array<RE::ButtonEvent*, kSlots> g_batchJet{};
        int           g_batchCount = 0;
        std::uint64_t g_batchSerial = ~0ull;
        std::uint64_t g_delivered[3]{ ~0ull, ~0ull, ~0ull };

        double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

        const std::string& SlotText(const Settings& a_s, int a_slot)
        {
            return a_slot < 12 ? a_s.map[a_slot] : a_slot == kFlickUp ? a_s.turnStickUp : a_s.turnStickDown;
        }

        // fields as the queue's constructor leaves its pooled ButtonEvents
        RE::ButtonEvent* MakeEvent(int a_slot, bool a_jet = false, int a_receiver = -1)
        {
            auto* e = new (a_receiver >= 0 ? g_rawOwn[a_receiver][a_slot] : a_jet ? g_rawJet[a_slot] : g_raw[a_slot]) RE::ButtonEvent();
            *reinterpret_cast<std::uintptr_t*>(e) = RE::VTABLE::ButtonEvent[0].address();
            e->device = RE::INPUT_DEVICE::kGamepad;
            e->deviceID = 0;
            e->eventType = RE::INPUT_EVENT_TYPE::kButton;
            e->next = nullptr;
            e->timeCode = static_cast<std::uint32_t>(-1);
            e->handled = RE::InputEvent::HANDLED_RESULT::kUnhandled;
            return e;
        }

        void CheckList(const RE::ControlMap::InputContext& a_context)
        {
            static bool s_done = false;
            if (s_done) return;
            s_done = true;
            const RE::BSFixedString jump{ "Jump" };
            for (const auto& m : a_context.deviceMappings[std::to_underlying(RE::INPUT_DEVICE::kGamepad)])
                if (m.eventID == jump && static_cast<std::uint32_t>(m.inputKey) != 0xff) {
                    g_jumpPad = input::PadBitOfGameCode(static_cast<std::uint32_t>(m.inputKey));
                    g_jumpCode = static_cast<std::uint32_t>(m.inputKey);
                }
            std::string missing;
            for (const auto name : kGameplayActions) {
                const RE::BSFixedString wanted{ std::string(name) };
                bool found = false;
                for (const auto& device : a_context.deviceMappings)
                    for (const auto& m : device) found = found || (m.eventID == wanted && static_cast<std::uint32_t>(m.inputKey) != 0xff);
                if (!found) missing += std::format(" {}", name);
            }
            if (missing.empty()) REX::INFO("actions: the game's gameplay map has every action the Controls page offers");
            else REX::WARN("actions: the game's gameplay map has no key for these, which do nothing as a control:{}", missing);
        }

        // 0xff in the map is no key
        void Resolve(int a_index, Slot& a_slot, const std::string& a_text)
        {
            a_slot.text = a_text;
            a_slot.resolved = false;
            a_slot.userEvent = RE::BSFixedString{};
            a_slot.code = 0;
            g_fallback[a_index] = 0;
            g_melee[a_index] = false;
            auto* const map = RE::ControlMap::GetSingleton();
            const auto* const context = map ? map->controlMaps[std::to_underlying(RE::UserEvents::INPUT_CONTEXT_ID::kMainGameplay)] : nullptr;
            if (!context) return;   // tried again next frame
            CheckList(*context);
            a_slot.resolved = true;
            if (a_text.empty() || a_text == "none") return;
            const auto& pad = context->deviceMappings[std::to_underlying(RE::INPUT_DEVICE::kGamepad)];
            if (const auto bit = input::PadBitOf(a_text); bit != 0) {
                const auto code = input::GameCodeOf(bit);
                for (const auto& m : pad) {
                    if (static_cast<std::uint32_t>(m.inputKey) != code) continue;
                    a_slot.userEvent = m.eventID;
                    a_slot.device = RE::INPUT_DEVICE::kGamepad;
                    a_slot.code = code;
                    g_melee[a_index] = m.eventID == RE::BSFixedString{ "Melee" };
                    REX::INFO("actions: {} is the pad's {}, '{}' in play", a_index, a_text, m.eventID.c_str());
                    return;
                }
                REX::INFO("actions: {} is the pad's {}, which has no action in play: it stays the pad's", a_index, a_text);
                return;
            }
            const RE::BSFixedString wanted{ a_text };
            constexpr RE::INPUT_DEVICE kOrder[]{ RE::INPUT_DEVICE::kGamepad, RE::INPUT_DEVICE::kKeyboard, RE::INPUT_DEVICE::kMouse };
            for (const auto device : kOrder) {
                for (const auto& m : context->deviceMappings[std::to_underlying(device)]) {
                    if (m.eventID != wanted || static_cast<std::uint32_t>(m.inputKey) == 0xff) continue;
                    a_slot.userEvent = m.eventID;
                    a_slot.device = device;
                    a_slot.code = static_cast<std::uint32_t>(m.inputKey);
                    g_melee[a_index] = m.eventID == RE::BSFixedString{ "Melee" };
                    if (device == RE::INPUT_DEVICE::kGamepad) g_fallback[a_index] = input::PadBitOfGameCode(a_slot.code);
                    REX::INFO("actions: {} is '{}', sent as the {}'s {:#x}", a_index, m.eventID.c_str(),
                        device == RE::INPUT_DEVICE::kGamepad ? "pad" : device == RE::INPUT_DEVICE::kKeyboard ? "keyboard" : "mouse", a_slot.code);
                    return;
                }
            }
            REX::WARN("actions: {} is '{}', which isn't an action in the game's gameplay map: it does nothing", a_index, a_text);
        }

        // id 2229640 (0x140c5bdb0): controller state 1 or 2; the jetpack's handler id 2226248 calls it at +0x32 (re/text.asm 0x140b80532)
        bool PlayerAirborne()
        {
            static const bool s_ok = [] {
                const auto at = REL::ID{ 2226248 }.address() + 0x32;
                const auto to = REL::ID{ 2229640 }.address();
                const bool ok = callsite::Is(at, to);
                if (ok) REX::INFO("actions: the jetpack's handler calls the in-the-air check at {:#x}: bJetpackOnHold can use it", to);
                else REX::WARN("actions: the jetpack's handler doesn't call {:#x} where it should: bJetpackOnHold does nothing", to);
                return ok;
            }();
            auto* const player = RE::PlayerCharacter::GetSingleton();
            if (!s_ok || !player) return false;
            static REL::Relocation<bool (*)(RE::Actor*)> jumpingOrInAir{ REL::ID{ 2229640 } };
            return jumpingOrInAir(player);
        }

        // vtable id 878136 (0x142549a00, RTTI offset 0xB8): slot 1 CanProcess 0x140b80440, slot 8 OnButtonEvent 0x140b80500
        using JetCanProcess = bool(void*, const RE::InputEvent*);
        using JetOnButton = void(void*, const RE::ButtonEvent*);
        REL::THookVFT<JetCanProcess>* g_jetCan = nullptr;
        REL::THookVFT<JetOnButton>*   g_jetButton = nullptr;
        std::atomic<int>              g_jetLogged{ 0 };

        bool JetCan(void* a_this, const RE::InputEvent* a_e)
        {
            const bool takes = (*g_jetCan)(a_this, a_e);
            if (a_e && a_e->eventType.get() == RE::INPUT_EVENT_TYPE::kButton && g_jetLogged < 80) {
                const auto* const b = static_cast<const RE::ButtonEvent*>(a_e);
                if (b->QRawUserEvent() == RE::BSFixedString{ "Jump" }) {
                    ++g_jetLogged;
                    REX::INFO("actions: the jetpack's handler offered 'Jump' value {:.0f} held {:.3f}: {}", b->value, b->heldDownSecs, takes ? "takes it" : "doesn't");
                }
            }
            return takes;
        }

        void JetButton(void* a_this, const RE::ButtonEvent* a_e)
        {
            if (a_e && g_jetLogged < 80) {
                ++g_jetLogged;
                REX::INFO("actions: the jetpack's handler gets value {:.0f} held {:.3f}; the player in the air {}", a_e->value, a_e->heldDownSecs, PlayerAirborne());
            }
            (*g_jetButton)(a_this, a_e);
        }

        bool InGameplay()
        {
            auto* const map = RE::ControlMap::GetSingleton();
            if (!map || map->contextPriorityStack.empty()) return false;
            const auto top = map->contextPriorityStack.back().get();
            g_top = static_cast<int>(top);
            // the whole stack, as a menu's own context can sit under an overlay's
            const int n = static_cast<int>(map->contextPriorityStack.size());
            std::string all;
            bool changed = n != g_stackSize.load();
            for (int i = 0; i < n; ++i) {
                const int c = static_cast<int>(map->contextPriorityStack[i].get());
                if (i < kStackKept) {
                    changed = changed || g_stack[i].load() != c;
                    g_stack[i] = c;
                }
                all += std::format("{}{}", i ? " " : "", c);
            }
            g_stackSize = std::min(n, kStackKept);
            if (changed) REX::INFO("actions: the game's input context is now {} ({} deep: {})", static_cast<int>(top), n, all);
            return top == RE::UserEvents::INPUT_CONTEXT_ID::kMainGameplay;
        }

        void LogMap()
        {
            static bool s_done = false;
            auto* const map = RE::ControlMap::GetSingleton();
            const auto* const context = map ? map->controlMaps[std::to_underlying(RE::UserEvents::INPUT_CONTEXT_ID::kMainGameplay)] : nullptr;
            if (s_done || !context) return;
            s_done = true;
            static const char* const kDevice[3]{ "keyboard", "mouse", "pad" };
            for (int d = 0; d < 3; ++d) {
                std::string line;
                for (const auto& m : context->deviceMappings[d])
                    line += std::format(" {}={:#x}/{:#x}", m.eventID.c_str(), static_cast<std::uint32_t>(m.inputKey), static_cast<std::uint32_t>(m.userEventGroupFlag.underlying()));
                REX::INFO("actions: gameplay map, {} ({}):{}", kDevice[d], context->deviceMappings[d].size(), line);
            }
            for (int c = 1; c < std::to_underlying(RE::UserEvents::INPUT_CONTEXT_ID::kTotal); ++c) {
                const auto* const menuMap = map->controlMaps[c];
                if (!menuMap) continue;
                for (int d = 0; d < 3; ++d) {
                    std::string line;
                    for (const auto& m : menuMap->deviceMappings[d]) line += std::format(" {}={:#x}", m.eventID.c_str(), static_cast<std::uint32_t>(m.inputKey));
                    if (!line.empty()) REX::INFO("actions: context {} map, {} ({}):{}", c, kDevice[d], menuMap->deviceMappings[d].size(), line);
                }
            }
        }

        void ReadContextPads()
        {
            if (g_contextPadsRead.load()) return;
            auto* const map = RE::ControlMap::GetSingleton();
            if (!map || !map->controlMaps[1]) return;
            std::string line;
            for (int c = 0; c < route::kContexts && c < std::to_underlying(RE::UserEvents::INPUT_CONTEXT_ID::kTotal); ++c) {
                std::uint32_t pads = 0;
                std::string keys;
                if (const auto* const m = map->controlMaps[c])
                    for (const auto& e : m->deviceMappings[std::to_underlying(RE::INPUT_DEVICE::kGamepad)]) {
                        const std::uint32_t bit = input::PadBitOfGameCode(static_cast<std::uint32_t>(e.inputKey));
                        if (bit == 0) continue;
                        pads |= bit;
                        const int b = std::countr_zero(bit);
                        if (b >= 18 || g_contextKeys[c][b] != 0) continue;
                        for (const auto& k : m->deviceMappings[std::to_underlying(RE::INPUT_DEVICE::kKeyboard)])
                            if (k.eventID == e.eventID && static_cast<std::uint32_t>(k.inputKey) != 0xff) {
                                // left or right Shift, Ctrl and Alt as the keyboard sends them, made the either-side key
                                int vk = static_cast<int>(k.inputKey);
                                if (vk >= 0xA0 && vk <= 0xA5) vk = 0x10 + (vk - 0xA0) / 2;
                                g_contextKeys[c][b] = vk;
                                keys += std::format(" {}={:#x}", e.eventID.c_str(), vk);
                                break;
                            }
                    }
                g_contextPads[c] = pads;
                if (pads && route::IsMenuContext(c)) line += std::format(" {} {:#x}{}", c, pads, keys.empty() ? std::string() : " (keys" + keys + ")");
            }
            g_contextPadsRead = true;
            REX::INFO("actions: the menus' contexts' pad buttons ([Input] bMenuLayout):{}", line);
        }

        int PromptSlot(const Settings& a_s)
        {
            if (a_s.promptControl.empty()) return -1;
            static constexpr const char* kNames[12]{ "righttrigger", "lefttrigger", "rightgrip", "leftgrip", "righta", "rightb", "lefta", "leftb",
                "rightstickclick", "leftstickclick", "rightmenu", "leftmenu" };
            std::string_view name = a_s.promptControl;
            if (name.starts_with('s')) name.remove_prefix(1);
            for (int i = 0; i < 12; ++i)
                if (name == kNames[i]) return i;
            static bool s_warned = false;
            if (!std::exchange(s_warned, true)) REX::WARN("actions: [Input] sPromptControl={} is none of the controls, so the prompt's own control answers it", a_s.promptControl);
            return -1;
        }

        std::uint32_t PadBitOfEvent(const RE::BSFixedString& a_event)
        {
            auto* const map = RE::ControlMap::GetSingleton();
            const auto* const context = map ? map->controlMaps[std::to_underlying(RE::UserEvents::INPUT_CONTEXT_ID::kMainGameplay)] : nullptr;
            if (!context) return 0;
            for (const auto& m : context->deviceMappings[std::to_underlying(RE::INPUT_DEVICE::kGamepad)])
                if (m.eventID == a_event && static_cast<std::uint32_t>(m.inputKey) != 0xff) return input::PadBitOfGameCode(static_cast<std::uint32_t>(m.inputKey));
            return 0;
        }

        // current prompt at PromptMenu +0x100 (null from its constructor 0x140af2680), its user event at +0x10
        RE::BSFixedString PromptEvent()
        {
            static const RE::BSFixedString& kPromptMenu = Forever<RE::BSFixedString>("PromptMenu");
            const auto menu = menus::Get(RE::UI::GetSingleton(), kPromptMenu);
            if (!menu) return {};
            const auto prompt = *reinterpret_cast<const std::uintptr_t*>(reinterpret_cast<std::uintptr_t>(&*menu) + 0x100);
            if (!prompt) return {};
            return *reinterpret_cast<const RE::BSFixedString*>(prompt + 0x10);
        }

        int g_promptKeep = -1;   // under g_lock with the rest of Build's state, as receivers run on workers too
        alignas(RE::ButtonEvent) std::byte g_rawPrompt[sizeof(RE::ButtonEvent)];

        RE::BSInputEventUser* PromptHandler(const menus::MenuRef& a_menu)
        {
            if (!a_menu) return nullptr;
            auto* const user = static_cast<RE::BSInputEventUser*>(a_menu.get());
            static int s_ok = -1;
            if (s_ok < 0) {
                const auto& module = REX::FModule::GetExecutingModule();
                const auto base = module.GetBaseAddress();
                const auto* const vtable = *reinterpret_cast<const std::uintptr_t* const*>(user);
                s_ok = module.GetFileVersion() == REL::Version{ 1, 11, 240, 0 } && vtable[1] == base + 0xaf30a0 && vtable[8] == base + 0xaf3100;
                if (s_ok)
                    REX::INFO("actions: the game's prompt gets its answer as an event of its own, straight to PromptMenu's input handler ([Input] bPromptByEvent)");
                else
                    REX::WARN("actions: PromptMenu's input handler isn't the one known ({:#x} {:#x}): the prompt's answer goes as the pad's button ([Input] bPromptByEvent)",
                        vtable[1] - base, vtable[8] - base);
            }
            return s_ok ? user : nullptr;
        }

        bool PromptTakesEvents()
        {
            static const RE::BSFixedString& kPromptMenu = Forever<RE::BSFixedString>("PromptMenu");
            return PromptHandler(menus::Get(RE::UI::GetSingleton(), kPromptMenu)) != nullptr;
        }

        // the UI feeds PromptMenu's handler, which our events never reach, so call slot 1 (0x140af30a0) and 8 (0x140af3100)
        bool SendPrompt(const RE::BSFixedString& a_event, int a_slot, float a_value, float a_held)
        {
            static const RE::BSFixedString& kPromptMenu = Forever<RE::BSFixedString>("PromptMenu");
            const auto menu = menus::Get(RE::UI::GetSingleton(), kPromptMenu);
            auto* const user = PromptHandler(menu);
            if (!user || !user->inputEventHandlingEnabled) return false;
            static RE::ButtonEvent* const s_e = [] {
                auto* e = new (g_rawPrompt) RE::ButtonEvent();
                *reinterpret_cast<std::uintptr_t*>(e) = RE::VTABLE::ButtonEvent[0].address();
                return e;
            }();
            auto* const e = s_e;
            e->device = RE::INPUT_DEVICE::kGamepad;
            e->deviceID = 0;
            e->eventType = RE::INPUT_EVENT_TYPE::kButton;
            e->next = nullptr;
            e->timeCode = static_cast<std::uint32_t>(-1);
            e->strUserEvent = a_event;
            e->idCode = static_cast<std::int32_t>(g_slots[a_slot].code);
            e->disabled = false;
            e->value = a_value;
            e->heldDownSecs = a_held;
            e->handled = RE::InputEvent::HANDLED_RESULT::kUnhandled;
            if (!user->ShouldHandleEvent(e)) return false;
            user->OnButtonEvent(e);
            return e->handled == RE::InputEvent::HANDLED_RESULT::kStop;
        }

        // a press down as the prompt came up isn't its answer: the control may have been doing its own job
        void FeedPrompt(const RE::BSFixedString& a_prompt, int a_slot, bool a_keep, double a_now)
        {
            static int s_slot = -1;
            static bool s_down = false, s_pressed = false, s_armed = false, s_ran = false;
            static double s_since = 0;
            const auto pressedNow = [](int i) { return g_pressed[i].load() || g_down[i].load(); };   // the flicks have only Hold's
            if (g_promptKeep >= 0 && !pressedNow(g_promptKeep)) g_promptKeep = -1;
            const bool held = a_slot >= 0 && g_down[a_slot].load();
            const bool pressed = a_slot >= 0 && pressedNow(a_slot);
            if (a_slot != s_slot) {
                s_slot = a_slot;
                s_down = held;
                s_pressed = pressed;
                s_armed = !pressed;
                s_ran = false;
                if (a_slot >= 0 && pressed)
                    REX::INFO("actions: control {} was already held as the game's prompt '{}' came up: not its answer till it's let go ([Input] bPromptByEvent)", a_slot, a_prompt.c_str());
            }
            if (a_slot < 0) return;
            if (pressed && !s_pressed) { s_armed = true; s_ran = false; }
            s_pressed = pressed;
            const bool wasDown = std::exchange(s_down, held);
            if (held && !wasDown) s_since = a_now;
            if (!s_armed || (!held && !wasDown)) return;
            if (held && a_keep) g_promptKeep = a_slot;
            const float secs = held && !wasDown ? 0.0f : static_cast<float>(a_now - s_since);
            const bool ran = SendPrompt(a_prompt, a_slot, held ? 1.0f : 0.0f, secs);
            if (ran && !s_ran) REX::INFO("actions: control {} held {:.2f} s{}: the game's prompt '{}' ran ([Input] bPromptByEvent)", a_slot, secs, held ? "" : " and let go", a_prompt.c_str());
            if (!held && !ran && !s_ran) REX::INFO("actions: control {} let go after {:.2f} s: short of the game's prompt '{}', nothing done ([Input] bPromptByEvent)", a_slot, secs, a_prompt.c_str());
            s_ran = s_ran || ran;
        }

        // the game's Pip-Boy hold lights no lamp while the prompt waits, so turn it after fPipboyLightDelay unless the game has
        void PromptLamp(const Settings& a_s, int a_promptSlot, const RE::BSFixedString& a_prompt, double a_now)
        {
            static int    s_slot = -1;
            static double s_at = 0;
            static bool   s_done = false, s_lightWas = false, s_waitWas = false;
            static const RE::BSFixedString& kPipboy = Forever<RE::BSFixedString>("Pipboy");
            const bool waiting = a_s.promptLamp && a_promptSlot >= 0 && a_prompt == kPipboy;
            const bool waitWas = std::exchange(s_waitWas, waiting);
            int held = -1;
            if (waiting)
                for (int i = 0; i < kSlots; ++i)
                    if (i != a_promptSlot && g_slots[i].userEvent == kPipboy && g_down[i].load()) { held = i; break; }
            auto* const player = RE::PlayerCharacter::GetSingleton();
            if (held < 0 || !player) { s_slot = -1; return; }
            // a hold begun before the prompt is the game's: it lit the lamp, and NGVR's turn put it out again
            if (held != s_slot) { s_slot = held; s_at = a_now; s_done = !waitWas; s_lightWas = player->IsPipboyLightOn(); return; }
            if (s_done) return;
            static RE::Setting* const s_delay = RE::GetINISetting("fPipboyLightDelay:Controls");
            const double delay = s_delay && s_delay->GetType() == RE::Setting::SETTING_TYPE::kFloat ? s_delay->GetFloat() : 0.5;
            if (a_now - s_at < delay) return;
            s_done = true;
            const bool on = player->IsPipboyLightOn();
            if (on != s_lightWas) { REX::INFO("actions: the lamp held through the game's prompt: the game turned it {} itself ([Input] bPromptLamp)", on ? "on" : "off"); return; }
            player->ShowPipboyLight(!on, false);
            REX::INFO("actions: control {} ('Pipboy') held {:.2f} s while the game's prompt waits for it: the lamp turned {} ([Input] bPromptLamp; the game's delay {:.2f} s); now {}",
                held, a_now - s_at, on ? "off" : "on", delay, player->IsPipboyLightOn() ? "on" : "off");
        }

        // once a frame, at whichever receiver comes first
        void Build()
        {
            const auto serial = GetLatestFrame().serial;
            if (serial == g_batchSerial) return;
            g_batchSerial = serial;
            g_batchCount = 0;
            const auto& s = GetSettings();
            if (s.logInputEvents) LogMap();
            ReadContextPads();
            const bool play = InGameplay();
            g_inPlay = play;
            const bool sending = s.sendActions && play;
            // in VATS the trigger goes as its play action, since VATS's own map makes it Pick, queuing an attack
            const bool vatsFire = s.sendActions && !play && vats::TriggerFires();
            // a vertibird's context sits over play's; through the pad, a door gun trigger pull was once lost whole
            constexpr int kFlight = static_cast<int>(RE::UserEvents::INPUT_CONTEXT_ID::kVertibird);
            const bool flight = s.sendActions && s.flightActions && !play && Flying();
            const std::uint32_t flightPads = flight ? g_contextPads[kFlight].load() : 0;
            // left to the pad, as the prompt hears the pad's events, not ours
            const RE::BSFixedString prompt = s.sendActions && s.promptOnPad && play ? PromptEvent() : RE::BSFixedString{};
            // the one set to the prompt's action keeps it: B's hold is the lamp, and a dark level-up would confuse
            int promptSlot = prompt.empty() ? -1 : PromptSlot(s);
            const std::uint32_t promptBit = promptSlot >= 0 ? PadBitOfEvent(prompt) : 0;
            if (promptBit == 0) promptSlot = -1;
            const bool byEvent = !prompt.empty() && s.promptByEvent && PromptTakesEvents();
            int feedSlot = -1;
            static const RE::BSFixedString& kPrimaryAttack = Forever<RE::BSFixedString>("PrimaryAttack");
            const double now = Now();
            PromptLamp(s, promptSlot, prompt, now);
            if (s.logInputEvents) {
                static int s_drawn = -1;
                auto* const player = RE::PlayerCharacter::GetSingleton();
                const int drawn = player && player->GetWeaponMagicDrawn() ? 1 : 0;
                if (drawn != s_drawn) { s_drawn = drawn; REX::INFO("actions: the player's weapon is {}", drawn ? "drawn" : "away"); }
            }
            for (int i = 0; i < kSlots; ++i) {
                auto& slot = g_slots[i];
                const auto& text = SlotText(s, i);
                if (!slot.resolved || text != slot.text) Resolve(i, slot, text);
                const bool has = !slot.userEvent.empty();
                const bool toPrompt = promptSlot >= 0 ? i == promptSlot : has && !prompt.empty() && slot.userEvent == prompt;
                // the pad's bit stays in g_promptPad so the glyph the game draws for the prompt names that control
                g_promptPad[i] = i == promptSlot ? promptBit : 0;
                if (toPrompt != slot.toPrompt) {
                    slot.toPrompt = toPrompt;
                    if (promptSlot >= 0 || !toPrompt && !s.promptControl.empty())
                        REX::INFO("actions: control {} ('{}') {} ([Input] sPromptControl)", i, slot.userEvent.c_str(),
                            !toPrompt ? std::string("back as it was, the prompt gone")
                            : byEvent ? std::format("answers the game's prompt '{}' while it waits, as an event to the prompt itself ([Input] bPromptByEvent)", prompt.c_str())
                                      : std::format("presses the pad's {:#x}, the prompt's '{}', while the game's prompt waits", promptBit, prompt.c_str()));
                    else
                        REX::INFO("actions: '{}' {} ([Input] bPromptOnPad)", slot.userEvent.c_str(),
                            !toPrompt ? "back to an action, the prompt gone"
                            : byEvent ? "goes as its action and to the game's prompt itself while the prompt waits ([Input] bPromptByEvent)"
                                      : "goes as the pad's button while the game's prompt waits for it");
                }
                if (byEvent && toPrompt) feedSlot = i;
                const bool kept = i == g_promptKeep;
                const bool ownOff = (toPrompt && (!byEvent || promptSlot >= 0)) || kept;
                const bool slotSends = (sending && !ownOff) || (vatsFire && slot.userEvent == kPrimaryAttack) ||
                    (flight && !kept && FlightSends(slot.device == RE::INPUT_DEVICE::kGamepad ? input::PadBitOfGameCode(slot.code) : 0, flightPads));
                g_takes[i] = (slotSends && has) || (byEvent && toPrompt) || (kept && s.sendActions);
                bool down = slotSends && has && g_down[i].load();
                slot.down = down;
                if (s.stepEachReceiver) continue;   // each receiver steps it at its own turn (WithOwn)
                static const RE::BSFixedString& kJump = Forever<RE::BSFixedString>("Jump");
                if (s.jetpackOnHold && has && slot.userEvent == kJump) {
                    const bool held = down;
                    down = StepRepress(slot.repress, held, g_airborne.load());
                    if (held && !down && g_logged < kMaxLogged) {
                        ++g_logged;
                        REX::INFO("actions: 'Jump' held into the air: let go for a frame and pressed again, the jetpack's start");
                    }
                }
                const Step step = StepTrack(slot.track, down, now);
                if (!step.emit) continue;
                if (!slot.event) slot.event = MakeEvent(i);
                auto* e = slot.event;
                e->strUserEvent = slot.userEvent;
                e->device = slot.device;
                e->idCode = static_cast<std::int32_t>(slot.code);
                e->disabled = false;   // as the pad's own: the handlers ask the enable manager themselves
                e->value = step.value;
                e->heldDownSecs = step.held;
                e->handled = RE::InputEvent::HANDLED_RESULT::kUnhandled;
                e->next = nullptr;
                // own copies: the jetpack's receiver may run on another thread, and relinking shared events could cut PlayerControls' walk short
                if (!slot.eventJet) slot.eventJet = MakeEvent(i, true);
                auto* j = slot.eventJet;
                j->strUserEvent = e->strUserEvent;
                j->device = e->device;
                j->idCode = e->idCode;
                j->disabled = false;
                j->value = e->value;
                j->heldDownSecs = e->heldDownSecs;
                j->handled = RE::InputEvent::HANDLED_RESULT::kUnhandled;
                j->next = nullptr;
                g_batchJet[g_batchCount] = j;
                g_batch[g_batchCount++] = e;
                if ((step.value == 0.0f || step.held == 0.0f) && g_logged < kMaxLogged) {
                    ++g_logged;
                    REX::INFO("actions: '{}' {}{}", slot.userEvent.c_str(), step.value != 0.0f ? "pressed" : "let go after ",
                        step.value != 0.0f ? std::string{} : std::format("{:.2f} s", step.held));
                }
            }
            FeedPrompt(prompt, feedSlot, feedSlot >= 0 && feedSlot == promptSlot, now);
        }

        constexpr const char* kReceiver[3]{ "PlayerControls", "MenuControls", "JetpackEffect's receiver" };

        // an event takes the handled the other receiver left on the same step, as the pad's one shared object would
        const RE::InputEvent* WithOwn(int a_receiver, RE::BSInputEventReceiver* a_this, const RE::InputEvent* a_head)
        {
            const auto& s = GetSettings();
            const double now = Now();
            const bool airborne = g_airborne.load();
            static const RE::BSFixedString& kJump = Forever<RE::BSFixedString>("Jump");
            RE::ButtonEvent* first = nullptr;
            RE::ButtonEvent* last = nullptr;
            for (int i = 0; i < kSlots; ++i) {
                auto& slot = g_slots[i];
                const bool jet = s.jetpackOnHold && !slot.userEvent.empty() && slot.userEvent == kJump;
                bool upForJet = false;
                const Step step = StepSeen(slot.seen[a_receiver], slot.down, jet, airborne, now, &upForJet);
                if (upForJet && a_receiver == 0 && g_logged < kMaxLogged) {
                    ++g_logged;
                    REX::INFO("actions: 'Jump' held into the air: let go for a frame and pressed again, the jetpack's start");
                }
                if (!step.emit) continue;
                auto*& e = slot.own[a_receiver];
                if (!e) e = MakeEvent(i, false, a_receiver);
                e->strUserEvent = slot.userEvent;
                e->device = slot.device;
                e->idCode = static_cast<std::int32_t>(slot.code);
                e->disabled = false;
                e->value = step.value;
                e->heldDownSecs = step.held;
                e->handled = RE::InputEvent::HANDLED_RESULT::kUnhandled;
                if (a_receiver < 2) {
                    const int other = 1 - a_receiver;
                    const auto* o = slot.own[other];
                    if (o && slot.ownSerial[other] == g_batchSerial && o->value == e->value && (o->heldDownSecs == 0.0f) == (e->heldDownSecs == 0.0f))
                        e->handled = o->handled;
                }
                slot.ownSerial[a_receiver] = g_batchSerial;
                e->timeCode = a_this->currInputTimeCount;
                e->next = nullptr;
                if (last) last->next = e;
                else first = e;
                last = e;
                const bool pressed = step.value != 0.0f && step.held == 0.0f;
                if (pressed) slot.pressSerial[a_receiver] = g_batchSerial;
                if ((step.value == 0.0f || pressed) && a_receiver == 0 && g_logged < kMaxLogged) {
                    ++g_logged;
                    REX::INFO("actions: '{}' {}{}", slot.userEvent.c_str(), pressed ? "pressed" : "let go after ",
                        pressed ? std::string{} : std::format("{:.2f} s", step.held));
                }
                if (pressed && a_receiver < 2 && slot.seen[1 - a_receiver].track.was && slot.pressSerial[1 - a_receiver] != g_batchSerial && g_logged < kMaxLogged) {
                    ++g_logged;
                    REX::INFO("actions: {} first sees '{}' a frame after {}: given it pressed, 0 held", kReceiver[a_receiver], slot.userEvent.c_str(),
                        kReceiver[1 - a_receiver]);
                }
                if (s.logInputEvents && a_receiver == 0) {
                    static int s_frames = 0;
                    if (s_frames++ < 300)
                        REX::INFO("actions: to PlayerControls '{}' value {:.0f} held {:.3f} time {} (serial {})", e->QRawUserEvent().c_str(), e->value,
                            e->heldDownSecs, e->timeCode, g_batchSerial);
                }
            }
            if (!first) return a_head;
            last->next = const_cast<RE::InputEvent*>(a_head);
            return first;
        }

        // events take the receiver's count as their time, as the pad's do; the queue just set it (0x141673ae0)
        const RE::InputEvent* WithOurs(int a_receiver, RE::BSInputEventReceiver* a_this, const RE::InputEvent* a_head)
        {
            Build();
            if (g_delivered[a_receiver] == g_batchSerial) return a_head;
            g_delivered[a_receiver] = g_batchSerial;
            // with fDryPressesAfterSeconds passed, presses are still made and logged, just not sent
            const bool dry = DryPresses(), skip = GetSettings().skipActionEvents || dry;
            if (GetSettings().stepEachReceiver) {
                if (skip && !dry) return a_head;
                const auto* const head = WithOwn(a_receiver, a_this, a_head);
                return dry ? a_head : head;
            }
            if (g_batchCount == 0 || skip) return a_head;
            auto& batch = a_receiver == 2 ? g_batchJet : g_batch;
            for (int i = 0; i < g_batchCount; ++i) {
                batch[i]->next = i + 1 < g_batchCount ? batch[i + 1] : const_cast<RE::InputEvent*>(a_head);
                batch[i]->timeCode = a_this->currInputTimeCount;
            }
            if (GetSettings().logInputEvents && a_receiver == 0) {
                static int s_frames = 0;
                for (int i = 0; i < g_batchCount && s_frames < 300; ++i, ++s_frames)
                    REX::INFO("actions: to PlayerControls '{}' value {:.0f} held {:.3f} time {} (serial {})", g_batch[i]->QRawUserEvent().c_str(),
                        g_batch[i]->value, g_batch[i]->heldDownSecs, g_batch[i]->timeCode, g_batchSerial);
            }
            return batch[0];
        }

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

        void LogTaken(const char* a_who, const RE::InputEvent* a_head, const RE::InputEvent* a_theirs)
        {
            for (auto* e = a_head; e && e != a_theirs && g_logged < kMaxLogged; e = e->next) {
                if (e->eventType.get() != RE::INPUT_EVENT_TYPE::kButton) continue;
                const auto* b = static_cast<const RE::ButtonEvent*>(e);
                if (b->value != 0.0f && b->heldDownSecs != 0.0f) continue;
                ++g_logged;
                REX::INFO("actions: {} left '{}' {} handled {}", a_who, b->QRawUserEvent().c_str(), b->value != 0.0f ? "pressed" : "let go",
                    static_cast<int>(e->handled.get()));
            }
        }

        // the receivers run on the main thread and on workers and share Build's state; never seen overlapping, locked anyway
        std::mutex       g_lock;
        std::atomic<int> g_inside{ 0 };
        std::atomic<int> g_overlaps{ 0 };
        struct Inside
        {
            explicit Inside(int a_who)
            {
                static std::atomic<int> s_threadLogs{ 0 };
                static std::atomic<DWORD> s_thread[3]{};
                const DWORD id = GetCurrentThreadId();
                if (s_thread[a_who].exchange(id) != id && s_threadLogs.fetch_add(1) < 12)
                    REX::INFO("actions: {} runs on thread {}", kReceiver[a_who], id);
                if (g_inside.fetch_add(1) > 0 && g_overlaps.fetch_add(1) < 8)
                    REX::WARN("actions: {} began on thread {} while another receiver was still running", kReceiver[a_who], id);
            }
            ~Inside() { g_inside.fetch_sub(1); }
        };

        std::atomic<bool>          g_moveOn{ false };
        std::atomic<bool>          g_moveRest{ false };
        std::atomic<float>         g_moveX{ 0 }, g_moveY{ 0 };
        // the ThumbstickEvent vtable comes from a passing pad event, until then the address library's id 528982
        std::uintptr_t             g_stickVtable = 0;
        RE::ThumbstickEvent*       g_move = nullptr;
        alignas(RE::ThumbstickEvent) std::byte g_rawMove[sizeof(RE::ThumbstickEvent)];

        const RE::InputEvent* WithMove(RE::BSInputEventReceiver* a_this, const RE::InputEvent* a_head)
        {
            if (!g_stickVtable) {
                for (auto* e = a_head; e; e = e->next) {
                    if (e->eventType.get() != RE::INPUT_EVENT_TYPE::kThumbstick) continue;
                    g_stickVtable = *reinterpret_cast<const std::uintptr_t*>(e);
                    REX::INFO("actions: the pad's stick events have vtable {:#x}; the address library's ThumbstickEvent is {:#x}", g_stickVtable,
                        RE::VTABLE::ThumbstickEvent[0].address());
                    break;
                }
            }
            const bool on = g_moveOn.load();
            if (!on && !g_moveRest.exchange(false)) return a_head;
            if (!g_move) {
                g_move = new (g_rawMove) RE::ThumbstickEvent();
                g_move->strUserEvent = RE::BSFixedString{ "Move" };
                g_move->idCode = RE::ThumbstickEvent::THUMBSTICK_ID::kLeft;
            }
            auto* const e = g_move;
            *reinterpret_cast<std::uintptr_t*>(e) = g_stickVtable ? g_stickVtable : RE::VTABLE::ThumbstickEvent[0].address();
            e->device = RE::INPUT_DEVICE::kGamepad;
            e->deviceID = 0;
            e->eventType = RE::INPUT_EVENT_TYPE::kThumbstick;
            e->disabled = false;
            e->handled = RE::InputEvent::HANDLED_RESULT::kUnhandled;
            e->timeCode = a_this->currInputTimeCount;
            e->xValue = on ? g_moveX.load() : 0.0f;
            e->yValue = on ? g_moveY.load() : 0.0f;
            e->prevDir = e->currDir;
            e->currDir = std::abs(e->xValue) < 0.5f && std::abs(e->yValue) < 0.5f ? RE::DIRECTION_VAL::kNone
                       : std::abs(e->xValue) > std::abs(e->yValue)       ? (e->xValue > 0 ? RE::DIRECTION_VAL::kRight : RE::DIRECTION_VAL::kLeft)
                                                                          : (e->yValue > 0 ? RE::DIRECTION_VAL::kUp : RE::DIRECTION_VAL::kDown);
            e->next = const_cast<RE::InputEvent*>(a_head);
            return e;
        }

        // sent to PlayerControls alone, as the pad's Y at a wireable thing is the workshop's Attach Wire, not a jump
        std::atomic<bool>  g_playerJump{ false };
        Track              g_playerJumpTrack[2];
        RE::ButtonEvent*   g_playerJumpEvent[2]{};
        alignas(RE::ButtonEvent) std::byte g_rawPlayerJump[2][sizeof(RE::ButtonEvent)];

        const RE::InputEvent* WithPlayerJump(RE::BSInputEventReceiver* a_this, const RE::InputEvent* a_head, int a_jet = 0)
        {
            const Step step = StepTrack(g_playerJumpTrack[a_jet], g_playerJump.load(), Now());
            if (!step.emit) return a_head;
            if (!g_playerJumpEvent[a_jet]) {
                g_playerJumpEvent[a_jet] = new (g_rawPlayerJump[a_jet]) RE::ButtonEvent();
                g_playerJumpEvent[a_jet]->strUserEvent = RE::BSFixedString{ "Jump" };
            }
            auto* const e = g_playerJumpEvent[a_jet];
            *reinterpret_cast<std::uintptr_t*>(e) = RE::VTABLE::ButtonEvent[0].address();
            e->device = RE::INPUT_DEVICE::kGamepad;
            e->deviceID = 0;
            e->eventType = RE::INPUT_EVENT_TYPE::kButton;
            e->idCode = static_cast<std::int32_t>(g_jumpCode.load() ? g_jumpCode.load() : 0x8000);
            e->disabled = false;
            e->handled = RE::InputEvent::HANDLED_RESULT::kUnhandled;
            e->timeCode = a_this->currInputTimeCount;
            e->value = step.value;
            e->heldDownSecs = step.held;
            e->next = const_cast<RE::InputEvent*>(a_head);
            if ((step.value == 0.0f || step.held == 0.0f) && GetSettings().workshopLog)
                REX::INFO("actions: 'Jump' {} to {} ([Workshop] bOffTriggerWires)", step.value != 0.0f ? "pressed" : "let go",
                    a_jet ? "the jetpack's receiver" : "PlayerControls alone");
            return e;
        }

        void HookedPlayer(RE::BSInputEventReceiver* a_this, const RE::InputEvent* a_head)
        {
            const Inside inside{ 0 };
            const RE::InputEvent* head = a_head;
            g_airborne = GetSettings().jetpackOnHold && PlayerAirborne();
            {
                const std::scoped_lock lock{ g_lock };
                Build();   // each control's action read from the map, for PadFallback even when none is sent
                if (GetSettings().sendActions) head = WithOurs(0, a_this, a_head);
            }
            head = WithMove(a_this, head);
            head = WithPlayerJump(a_this, head);
            if (GetSettings().logInputEvents) { LogMap(); LogEvents("PlayerControls", head, _ReturnAddress()); }
            (*g_player)(a_this, head);
            if (GetSettings().logInputEvents) LogTaken("PlayerControls", head, a_head);
        }

        void HookedMenu(RE::BSInputEventReceiver* a_this, const RE::InputEvent* a_head)
        {
            const Inside inside{ 1 };
            const RE::InputEvent* head = a_head;
            {
                const std::scoped_lock lock{ g_lock };
                Build();
                if (GetSettings().sendActions) head = WithOurs(1, a_this, a_head);
            }
            if (GetSettings().logInputEvents) LogEvents("MenuControls", head, _ReturnAddress());
            (*g_menu)(a_this, head);
            if (GetSettings().logInputEvents) LogTaken("MenuControls", head, a_head);
        }

        // the jetpack hears Jump through its own receiver: vtable id 220155 (0x1425499f0), slot 0 id 2219708 (0x1409a37c0)
        REL::THookVFT<Receive>* g_jet = nullptr;
        void HookedJet(RE::BSInputEventReceiver* a_this, const RE::InputEvent* a_head)
        {
            const Inside inside{ 2 };
            const RE::InputEvent* head = a_head;
            {
                const std::scoped_lock lock{ g_lock };
                Build();
                if (GetSettings().sendActions) head = WithOurs(2, a_this, a_head);
            }
            head = WithPlayerJump(a_this, head, 1);   // [Workshop] bOffTriggerWires: the flick's Jump, as the pad's Y reached it
            (*g_jet)(a_this, head);
        }
    }

    void Hold(int a_slot, bool a_down)
    {
        if (a_slot >= 0 && a_slot < kSlots) g_down[a_slot] = a_down;
    }

    void Pressed(int a_slot, bool a_down)
    {
        if (a_slot >= 0 && a_slot < kSlots) g_pressed[a_slot] = a_down;
    }

    bool Takes(int a_slot) { return a_slot >= 0 && a_slot < kSlots && g_takes[a_slot].load(); }
    bool InPlay() { return g_inPlay.load(); }
    int  TopContext() { return g_top.load(); }
    bool Flying() { return g_top.load() == static_cast<int>(RE::UserEvents::INPUT_CONTEXT_ID::kVertibird); }
    int MenuKey(std::uint32_t a_pad)
    {
        if (!g_contextPadsRead.load() || a_pad == 0) return 0;
        const int b = std::countr_zero(a_pad);
        if (b >= 18) return 0;
        int stack[kStackKept];
        const int n = ContextStack(stack);
        for (int i = n - 1; i >= 0; --i) {
            const int c = stack[i];
            if (c < 0 || c >= route::kContexts || !route::IsMenuContext(c) || (g_contextPads[c].load() & a_pad) == 0) continue;
            if (g_contextKeys[c][b] != 0) return g_contextKeys[c][b];
        }
        return 0;
    }
    std::uint32_t MenuButtons()
    {
        int stack[kStackKept];
        const int n = ContextStack(stack);
        route::ContextPads pads{};
        for (int c = 0; c < route::kContexts; ++c) pads[c] = g_contextPads[c].load();
        return route::MenuButtons(pads, stack, n);
    }
    int  ContextStack(int (&a_out)[kStackKept])
    {
        const int n = g_stackSize.load();
        for (int i = 0; i < n; ++i) a_out[i] = g_stack[i].load();
        return n;
    }

    std::uint32_t PadFallback(int a_slot)
    {
        if (a_slot < 0 || a_slot >= kSlots) return 0;
        const auto prompt = g_promptPad[a_slot].load();
        return prompt ? prompt : g_fallback[a_slot].load();
    }
    std::uint32_t PromptPad(int a_slot) { return a_slot >= 0 && a_slot < kSlots ? g_promptPad[a_slot].load() : 0; }
    bool          IsMelee(int a_slot) { return a_slot >= 0 && a_slot < kSlots && g_melee[a_slot].load(); }
    std::uint32_t JumpPadBit() { return g_jumpPad.load(); }
    void          JumpToPlayer(bool a_down) { g_playerJump = a_down; }
    bool          Airborne() { return g_airborne.load(); }

    void Move(bool a_on, float a_x, float a_y)
    {
        if (!a_on && g_moveOn.load()) g_moveRest = true;
        g_moveX = a_x;
        g_moveY = a_y;
        g_moveOn = a_on;
    }

    void Install()
    {
        const auto& s = GetSettings();
        if (!s.inputEnabled && !s.logInputEvents) return;
        static REL::THookVFT<Receive> player{ "PlayerControls::PerformInputProcessing", REL::Offset{ RE::VTABLE::PlayerControls[0].offset() }, 0, &HookedPlayer };
        static REL::THookVFT<Receive> menu{ "MenuControls::PerformInputProcessing", REL::Offset{ RE::VTABLE::MenuControls[0].offset() }, 0, &HookedMenu };
        g_player = &player;
        g_menu = &menu;
        player.Init();
        menu.Init();
        const bool a = player.Enable(), b = menu.Enable();
        REX::INFO("actions: PlayerControls and MenuControls input hooks {} {}; bSendActions={}", a ? "installed" : "FAILED", b ? "installed" : "FAILED",
            s.sendActions ? 1 : 0);
        {
            const auto receiver = RE::VTABLE::JetpackEffect[1].address();
            const auto slot0 = *reinterpret_cast<const std::uintptr_t*>(receiver);
            if (slot0 != REL::ID{ 2219708 }.address()) {
                REX::WARN("actions: JetpackEffect's receiver vtable slot 0 is {:#x}, not the receiver's walk: NGVR's actions won't reach the jetpack", slot0);
            } else {
                static REL::THookVFT<Receive> jet{ "JetpackEffect's PerformInputProcessing", REL::Offset{ RE::VTABLE::JetpackEffect[1].offset() }, 0, &HookedJet };
                g_jet = &jet;
                jet.Init();
                REX::INFO("actions: JetpackEffect's input receiver hook {}", jet.Enable() ? "installed" : "FAILED");
            }
        }
        if (s.logInputEvents) {
            const auto vtable = RE::VTABLE::JetpackEffect[2].address();
            const auto slot8 = *reinterpret_cast<const std::uintptr_t*>(vtable + 8 * sizeof(void*));
            if (slot8 != REL::ID{ 2226248 }.address()) {
                REX::WARN("actions: JetpackEffect's input vtable slot 8 is {:#x}, not its OnButtonEvent: its handler isn't logged", slot8);
                return;
            }
            static REL::THookVFT<JetCanProcess> can{ "JetpackEffect's CanProcess", REL::Offset{ RE::VTABLE::JetpackEffect[2].offset() }, 1, &JetCan };
            static REL::THookVFT<JetOnButton>   button{ "JetpackEffect's OnButtonEvent", REL::Offset{ RE::VTABLE::JetpackEffect[2].offset() }, 8, &JetButton };
            g_jetCan = &can;
            g_jetButton = &button;
            can.Init();
            button.Init();
            const bool c = can.Enable(), d = button.Enable();
            REX::INFO("actions: the jetpack's input handler logged ([Debug] bLogInputEvents): {} {}", c ? "installed" : "FAILED", d ? "installed" : "FAILED");
        }
    }
}
