#include "Keyboard.h"
#include "KeyboardLogic.h"
#include "Config.h"
#include "Menu.h"
#include "MenuRef.h"

#include <atomic>
#include <chrono>
#include <format>
#include <mutex>
#include <string>

namespace ngvr::keyboard
{
    namespace
    {
        // The request, as BSPCVirtualKeyboardDevice's show (vtable slot 6, 0x141677000) reads it: the text there now at +0 (Steam's
        // pchExistingText), the callback for Done at +8, the one for a close at +0x18, their first argument at +0x20, the length limit
        // at +0x28 (unCharMax). Flat's Steam handler (0x1411c4440) calls done(user, text) when the text was submitted, and
        // cancel(nullptr, nullptr) when it wasn't. The user data is the menu that asked. The weapon bench's (ExamineMenu, built at
        // 0x140a5ee99, measured in kbd1): done 0x140a5fd00 keeps the text in the menu (+0x5f1) and flags it (+0x5ec) for the menu to
        // take; cancel 0x140a5fd60 does nothing without its menu, and with it calls the movie's CancelVirtualKeyboardNameEdit with the
        // old name (the edit over, the name as it was). SPECIALMenu's (the character's name, built at 0x140afe38d): done 0x140afe5d0,
        // cancel 0x140afe5f0, the same way.
        struct TextRequest
        {
            const char*   text;
            void*         done;
            void*         unk10;
            void*         cancel;
            void*         user;
            std::uint32_t limit;
        };
        using DoneFn = void (*)(void*, const char*);
        using CancelFn = void (*)(void*, void*);

        struct Asked
        {
            DoneFn      done = nullptr;
            CancelFn    cancel = nullptr;
            void*       user = nullptr;
            std::string menu;   // the open menu that asked (its IMenu is user)
        };
        std::mutex        g_lock;
        Asked             g_asked;   // under g_lock
        std::atomic<bool> g_up{ false };
        std::atomic<bool> g_own{ false };   // [Input] bOwnKeyboard: the one up is NGVR's (Menu.cpp), not the headset's
        Hold              g_hold;    // the frame thread's
        // [Input] bOwnKeyboard: the controllers as they were before the hold, for NGVR's keyboard, which the laser and trigger type on: the
        // newest frame's, which SetLatestFrame numbers only after the hold (kbo1: a frame's own number never matched, no key pressed).
        std::mutex        g_rawLock;
        Controller        g_raw[2]{};
        REL::THookVFT<void(void*, TextRequest*)>* g_hook = nullptr;

        // The open menu whose IMenu is a_user, held; none for none.
        menus::MenuRef OpenMenuOf(const void* a_user)
        {
            auto* ui = RE::UI::GetSingleton();
            if (!ui || !a_user) return {};
            for (auto& m : menus::Stack(ui))
                if (m && m.get() == a_user) return m;
            return {};
        }
        std::string MenuOf(const void* a_user)
        {
            const auto m = OpenMenuOf(a_user);
            return m && m->menuName.c_str() ? m->menuName.c_str() : "";
        }

        // On the UI's thread (F4SE's UI tasks, where the menus' movies are called): the answer given to the menu that asked, if it's
        // still the one open.
        void Give(const Asked& a_asked, int a_result, const std::string& a_text)
        {
            const auto menu = OpenMenuOf(a_asked.user);
            if (!menu || a_asked.menu.empty() || (menu->menuName.c_str() ? menu->menuName.c_str() : "") != a_asked.menu) {
                REX::INFO("keyboard: {} closed before the answer could go to it: nothing given", a_asked.menu);
                return;
            }
            if (a_result == 1) {
                // The bench's done only keeps the text and flags it; the menu's next frame (AdvanceMovie, 0x140a5e23f) ends the edit with
                // the movie's AbortTextEditing, and the edit's end renames only when the movie's name field holds a new name
                // (ExamineMenu.swf's enteringText setter, SetName with the field's text; the SetName handler at 0x140a5ec34 renames
                // with it). Nothing typed there, so the field gets the text first, through the movie's own onVirtualKeyboardResult,
                // as FO4VR's bench does (Fallout4VR.exe 0x140b38683, then AbortTextEditing at 0x140b386da). kbd1: without this, Done
                // left the old name. A laser over another row as the keyboard goes doesn't take the name away: the bench's AdvanceMovie
                // ends the edit before its movie handles the mouse queued meanwhile (exr9 still, exr10 moving: the edited rifle renamed,
                // then the row under the laser selected).
                const bool bench = reinterpret_cast<std::uintptr_t>(a_asked.done) == REL::Offset{ 0xa5fd00 }.address();
                bool field = false;
                if (bench && menu->menuObj.IsObject()) {
                    Scaleform::GFx::Value arg(a_text.c_str());
                    field = menu->menuObj.Invoke("onVirtualKeyboardResult", nullptr, &arg, 1);
                }
                REX::INFO("keyboard: Done: '{}' given to {}{}", a_text, a_asked.menu,
                    bench ? (field ? ", its name field set first" : "; its name field could NOT be set, so the name may stay") : "");
                if (a_asked.done) a_asked.done(a_asked.user, a_text.c_str());
                return;
            }
            // Closed without Done. The weapon bench's and SPECIALMenu's cancels end the name edit with the old name only when they're
            // given their menu; flat's Steam handler gives them none (a Steam Deck's closed keyboard leaves the edit open). Any other
            // asker's, as flat's handler calls it.
            const auto cancel = reinterpret_cast<std::uintptr_t>(a_asked.cancel);
            const bool known = cancel == REL::Offset{ 0xa5fd60 }.address() || cancel == REL::Offset{ 0xafe5f0 }.address();
            REX::INFO("keyboard: closed without Done: {}", known ? std::format("{}'s name edit ended, the old name back", a_asked.menu) : std::string("the game's cancel, as Steam's handler calls it"));
            if (a_asked.cancel) a_asked.cancel(known ? a_asked.user : nullptr, nullptr);
        }

        void HookedTextInput(void* a_this, TextRequest* a_request)
        {
            const auto& s = GetSettings();
            // The function asks Steam only while the BSSteamSystemUtility (its getter 0x1411c3f70) has byte +0x1f8 set: what
            // ISteamUtils010::IsSteamRunningOnSteamDeck answered as it started (0x1411c45f4; "Steam Deck found!").
            static REL::Relocation<std::byte* (*)()> s_steam{ REL::Offset{ 0x11c3f70 } };
            const std::byte* steam = s_steam();
            const bool deck = steam && steam[0x1f8] != std::byte{ 0 };
            if (s.logTextInput)
                REX::INFO("debug: the game asks for on-screen text input (BSPCVirtualKeyboardDevice): now '{}', at most {} characters; {}",
                    a_request && a_request->text ? a_request->text : "", a_request ? a_request->limit : 0,
                    !steam ? "no Steam utilities" : deck ? "on a Steam Deck, so it asks Steam's keyboard" : "not on a Steam Deck, so it asks nobody");
            (*g_hook)(a_this, a_request);
            if (s.logTextInput) REX::INFO("debug: the text input request handed on");
            if (!s.keyboard || deck || !a_request) return;
            const std::string menu = MenuOf(a_request->user);
            if (menu.empty()) {
                REX::WARN("keyboard: the game asks for text for {}, not an open menu: no keyboard ([Input] bKeyboard)", a_request->user);
                return;
            }
            auto* hs = GetHeadset();
            const std::string text = a_request->text ? a_request->text : "";
            const std::string description = menu == "ExamineMenu" ? "Rename" : menu;
            const bool own = s.keyboardOwn;
            if (own) {
                menu::OpenKeys(description, text, a_request->limit);   // [Input] bOwnKeyboard
            } else if (!hs || !hs->ShowKeyboard(description, text, a_request->limit)) {
                REX::INFO("keyboard: {} asks for text, '{}': the headset's runtime has no keyboard ([Input] bKeyboard)", menu, text);
                return;
            }
            g_own = own;
            {
                std::scoped_lock l(g_lock);
                g_asked = Asked{ reinterpret_cast<DoneFn>(a_request->done), reinterpret_cast<CancelFn>(a_request->cancel), a_request->user, menu };
            }
            g_up = true;
            REX::INFO("keyboard: {} asks for text, '{}', at most {}: the keyboard is coming up; the controllers reach nothing in the game "
                      "till it goes (done {:#x}, cancel {:#x}) ([Input] bKeyboard)",
                menu, text, a_request->limit, reinterpret_cast<std::uintptr_t>(a_request->done), reinterpret_cast<std::uintptr_t>(a_request->cancel));
            if (own) REX::INFO("keyboard: it's NGVR's own ([Input] bOwnKeyboard)");
        }
    }

    void Install()
    {
        const auto& s = GetSettings();
        if (!s.keyboard && !s.logTextInput) return;
        if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) { REX::WARN("keyboard: the text request is only known for 1.11.240"); return; }
        const auto vtable = REL::Relocation<std::uintptr_t>{ REL::Offset{ RE::VTABLE::BSPCVirtualKeyboardDevice[0].offset() } }.address();
        const auto slot = *reinterpret_cast<const std::uintptr_t*>(vtable + 6 * sizeof(void*));
        const auto expected = REL::Relocation<std::uintptr_t>{ REL::Offset{ 0x1677000 } }.address();
        if (slot != expected) { REX::WARN("keyboard: BSPCVirtualKeyboardDevice's slot 6 is {:#x}, not {:#x}: not hooked", slot, expected); return; }
        static REL::THookVFT<void(void*, TextRequest*)> hook{ "BSPCVirtualKeyboardDevice show", REL::Offset{ RE::VTABLE::BSPCVirtualKeyboardDevice[0].offset() }, 6, &HookedTextInput };
        g_hook = &hook;
        REX::INFO("keyboard: the game's text request {} ([Input] bKeyboard {}, [Debug] bLogTextInput {})", hook.Init() && hook.Enable() ? "hooked" : "FAILED",
            s.keyboard ? 1 : 0, s.logTextInput ? 1 : 0);
    }

    void Update(Frame& a_frame)
    {
        // [Input] fKeyboardGripsClose: both grips held this long while the keyboard is up take it down, as a close: the way out if the
        // runtime never says it went.
        const float escape = GetSettings().keyboardGripsClose;
        static std::chrono::steady_clock::time_point s_gripsSince{};
        const bool grips = (a_frame.hand[0].buttons & VrButton::kGrip) && (a_frame.hand[1].buttons & VrButton::kGrip);
        if (!g_up || !grips) s_gripsSince = {};
        else if (s_gripsSince == std::chrono::steady_clock::time_point{}) s_gripsSince = std::chrono::steady_clock::now();
        if (g_up) {
            auto* hs = GetHeadset();
            const bool own = g_own;
            Asked asked;
            { std::scoped_lock l(g_lock); asked = g_asked; }
            auto* ui = RE::UI::GetSingleton();
            const auto hide = [&](std::string_view a_why) { if (own) menu::CloseKeys(a_why); else if (hs) hs->HideKeyboard(); };
            if (!hs && !own) {
                g_up = false;
            } else if (ui && !menus::IsOpen(ui, RE::BSFixedString{ asked.menu.c_str() })) {
                hide("the menu that asked closed");
                g_up = false;
                REX::INFO("keyboard: {} closed while the keyboard was up: taken down, nothing given", asked.menu);
            } else if (grips && escape > 0 && std::chrono::steady_clock::now() - s_gripsSince > std::chrono::duration<float>(escape)) {
                hide("both grips");
                g_up = false;
                REX::INFO("keyboard: both grips held {:.1f} s: taken down, as closed ([Input] fKeyboardGripsClose)", escape);
                if (auto* task = F4SE::GetTaskInterface()) task->AddUITask([asked] { Give(asked, 2, {}); });
            } else if (std::string text; const int result = own ? menu::KeysResult(text) : hs->KeyboardResult(text)) {
                g_up = false;
                if (auto* task = F4SE::GetTaskInterface()) task->AddUITask([asked, result, text] { Give(asked, result, text); });
                else REX::WARN("keyboard: no F4SE task interface: the answer can't reach the game");
            }
        }
        const bool up = g_up;
        static bool s_holding = false;
        if (up && g_own) {
            std::scoped_lock l(g_rawLock);
            g_raw[0] = a_frame.hand[0];
            g_raw[1] = a_frame.hand[1];
        }
        for (int i = 0; i < 2; ++i) {
            auto& h = a_frame.hand[i];
            Pad p{ h.buttons, h.trigger, h.grip, h.stickX, h.stickY };
            Filter(g_hold, p, i, up);
            h.buttons = p.buttons; h.trigger = p.trigger; h.grip = p.grip; h.stickX = p.stickX; h.stickY = p.stickY;
        }
        if (const bool holding = up || Holding(g_hold); holding != s_holding) {
            s_holding = holding;
            REX::INFO("keyboard: the controllers {}", holding ? "held from the game" : "reach the game again");
        }
    }

    bool Up() { return g_up; }

    void Unfilter(Frame& a_frame)
    {
        if (!g_up || !g_own) return;
        std::scoped_lock l(g_rawLock);
        for (int i = 0; i < 2; ++i) {
            a_frame.hand[i].buttons = g_raw[i].buttons;
            a_frame.hand[i].trigger = g_raw[i].trigger;
            a_frame.hand[i].grip = g_raw[i].grip;
            a_frame.hand[i].stickX = g_raw[i].stickX;
            a_frame.hand[i].stickY = g_raw[i].stickY;
        }
    }
}
