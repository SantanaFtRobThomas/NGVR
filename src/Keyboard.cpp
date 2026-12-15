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
        // layout as BSPCVirtualKeyboardDevice's show (vtable slot 6, 0x141677000) reads it; flat's Steam handler 0x1411c4440 calls done and cancel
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
            std::string menu;
        };
        std::mutex        g_lock;
        Asked             g_asked;   // under g_lock
        std::atomic<bool> g_up{ false };
        std::atomic<bool> g_own{ false };
        Hold              g_hold;    // the frame thread's
        // pre-hold controllers for NGVR's keyboard; SetLatestFrame numbers frames only after the hold, so a frame's own number never matched
        std::mutex        g_rawLock;
        Controller        g_raw[2]{};
        REL::THookVFT<void(void*, TextRequest*)>* g_hook = nullptr;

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

        // on the UI's thread (F4SE's UI tasks), where the menus' movies are called
        void Give(const Asked& a_asked, int a_result, const std::string& a_text)
        {
            const auto menu = OpenMenuOf(a_asked.user);
            if (!menu || a_asked.menu.empty() || (menu->menuName.c_str() ? menu->menuName.c_str() : "") != a_asked.menu) {
                REX::INFO("keyboard: {} closed before the answer could go to it: nothing given", a_asked.menu);
                return;
            }
            if (a_result == 1) {
                // 0x140a5fd00, ExamineMenu's done, keeps only the text; the edit renames from the name field, so set it first (FO4VR 0x140b38683)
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
            // 0x140a5fd60 and 0x140afe5f0, the bench's and SPECIALMenu's cancels, end the edit only given their menu; flat's handler passes none
            const auto cancel = reinterpret_cast<std::uintptr_t>(a_asked.cancel);
            const bool known = cancel == REL::Offset{ 0xa5fd60 }.address() || cancel == REL::Offset{ 0xafe5f0 }.address();
            REX::INFO("keyboard: closed without Done: {}", known ? std::format("{}'s name edit ended, the old name back", a_asked.menu) : std::string("the game's cancel, as Steam's handler calls it"));
            if (a_asked.cancel) a_asked.cancel(known ? a_asked.user : nullptr, nullptr);
        }

        void HookedTextInput(void* a_this, TextRequest* a_request)
        {
            const auto& s = GetSettings();
            // flat asks Steam only on a Deck: BSSteamSystemUtility (getter 0x1411c3f70) +0x1f8, set from IsSteamRunningOnSteamDeck at 0x1411c45f4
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
                menu::OpenKeys(description, text, a_request->limit);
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
        // a way out if the runtime never says the keyboard went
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
