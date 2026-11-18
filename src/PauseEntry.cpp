// PauseEntry.cpp - see PauseEntry.h. The pause menu is MainMenu.swf with PauseMode set, the MainMenu object at root.Menu_mc. Its list
// is Menu_mc.MainPanel_mc.List_mc, a BSScrollingList whose entryList holds { text, index } objects, filled by MainMenu.InitList as the
// menu opens and again as it comes back from its panels. A press dispatches "BSScrollingList::itemPress", which the menu's onMainListItemPress answers by the selected
// entry's index; an index it doesn't know only updates the buttons. So the entry is put back whenever it's missing, and a listener
// of NGVR's on the list answers its index: the game resumed as the menu's own cancel does (BGSCodeObj.onContinuePress), and NGVR's
// menu opened when the pause menu has gone, since it won't open over a game menu.
#include "PauseEntry.h"
#include "PauseEntryLogic.h"
#include "Config.h"
#include "GfxValue.h"
#include "Menu.h"
#include "MenuRef.h"
#include "Panel.h"

#include <atomic>
#include <chrono>
#include <string>
#include <vector>

namespace ngvr::pauseentry
{
    namespace
    {
        using GV = Scaleform::GFx::Value;
        using Clock = std::chrono::steady_clock;

        std::atomic<bool> g_asked{ false };            // a UI task is waiting
        Scaleform::GFx::Movie* g_listened = nullptr;   // the pause menu's movie NGVR listens to; the UI thread's
        int g_puts = 0;                                // the entry put in this opening: the first, then again after InitList
        std::atomic<bool> g_waiting{ false };          // pressed: NGVR's menu opens when the pause menu has gone (read at Present)
        Clock::time_point g_pressedAt{};               // the UI thread's

        bool List(Scaleform::GFx::Movie* a_movie, GV& a_list)
        {
            return a_movie && a_movie->GetVariable(&a_list, "root.Menu_mc.MainPanel_mc.List_mc") && a_list.IsObject();
        }

        // The listener: the selected entry's index is the entry's, so it was the press.
        class Pressed : public Scaleform::GFx::FunctionHandler
        {
        public:
            void Call(const Params& a_params) override
            {
                GV list, selected, index;
                if (!List(a_params.movie, list) || !list.GetMember("selectedEntry", &selected) || !selected.IsObject() ||
                    !selected.GetMember("index", &index) || static_cast<int>(gfx::Num(index, -1)) != kIndex)
                    return;
                if (g_waiting.exchange(true)) return;   // pressed already: a second listener of an opening, or a second press
                g_pressedAt = Clock::now();
                REX::INFO("pause menu: '{}' pressed: the game resumed, NGVR's menu opens as the pause menu goes", GetSettings().menuPauseEntryText);
                GV code;
                if (a_params.movie->GetVariable(&code, "root.Menu_mc.BGSCodeObj") && code.IsObject()) {
                    code.Invoke("PlayOKSound");
                    code.Invoke("onContinuePress");
                }
            }
        };
        Pressed* g_pressed = nullptr;   // made once, as the pause menu first opens (Scaleform's heap), and kept

        void Listen(Scaleform::GFx::Movie* a_movie, GV& a_list)
        {
            if (a_movie == g_listened) return;
            if (!g_pressed) {
                g_pressed = new Pressed();
                g_pressed->AddRef();   // NGVR's own reference, never let go
            }
            GV fn;
            a_movie->CreateFunction(&fn, g_pressed);
            GV args[2]{ GV("BSScrollingList::itemPress"), fn };
            if (a_list.Invoke("addEventListener", nullptr, args, 2)) {
                g_listened = a_movie;
                REX::INFO("pause menu: listening to its list (movie {})", static_cast<void*>(a_movie));
            }
        }

        // The entry put in the list if it isn't there.
        void Put(Scaleform::GFx::Movie* a_movie, GV& a_list)
        {
            GV entries;
            if (!a_list.GetMember("entryList", &entries) || !entries.IsArray()) return;
            const std::uint32_t count = entries.GetArraySize();
            std::vector<std::string> texts;
            for (std::uint32_t i = 0; i < count; ++i) {
                GV entry, text, index;
                if (!entries.GetElement(i, &entry) || !entry.IsObject()) continue;
                if (entry.GetMember("index", &index) && static_cast<int>(gfx::Num(index, -1)) == kIndex) return;   // there
                texts.push_back(entry.GetMember("text", &text) && text.IsString() ? text.GetString() : "");
            }
            const int at = InsertAt(texts);
            if (at < 0) return;
            const std::string& label = GetSettings().menuPauseEntryText;
            GV entry;
            a_movie->CreateObject(&entry);
            if (!entry.IsObject()) return;
            entry.SetMember("text", GV(label.c_str()));
            entry.SetMember("index", GV(kIndex));
            GV args[3]{ GV(at), GV(0), entry };
            if (!entries.Invoke("splice", nullptr, args, 3)) return;
            a_list.Invoke("InvalidateData");
            if (++g_puts <= 5) REX::INFO("pause menu: '{}' put in its list at {} of {}{}", label, at, count + 1, g_puts > 1 ? " again" : "");
        }

        void Tick()
        {
            const auto& s = GetSettings();
            if (g_waiting) {
                const double waited = std::chrono::duration<double>(Clock::now() - g_pressedAt).count();
                switch (Next(waited, menu::IsOpen(), panel::Up(), 3.0)) {
                case Step::Open:
                    menu::Toggle();
                    REX::INFO("pause menu: NGVR's menu opened {:.2f} s after the press", waited);
                    g_waiting = false;
                    break;
                case Step::Done: g_waiting = false; break;
                case Step::GiveUp:
                    REX::INFO("pause menu: a game menu still up {:.1f} s after the press: NGVR's menu not opened", waited);
                    g_waiting = false;
                    break;
                case Step::Wait: break;
                }
            }
            if (!s.menuEnabled || !s.menuPauseEntry) return;
            auto* ui = RE::UI::GetSingleton();
            const auto pause = ui ? menus::GetOpen(ui, "PauseMenu") : menus::MenuRef{};
            auto* movie = pause ? pause->uiMovie.get() : nullptr;
            if (!movie) {
                g_listened = nullptr;   // the next opening is a new movie, or the same one to listen to again
                g_puts = 0;
                return;
            }
            // the pause menu's movie is the main menu's: not its main menu (PauseMode, if the movie lets it be read)
            GV pauseMode;
            if (movie->GetVariable(&pauseMode, "root.Menu_mc.PauseMode") && pauseMode.IsBoolean() && !pauseMode.GetBoolean()) return;
            GV list;
            if (!List(movie, list)) return;
            Listen(movie, list);
            Put(movie, list);
        }
    }

    void Update()
    {
        const auto& s = GetSettings();
        if (!g_waiting && (!s.menuEnabled || !s.menuPauseEntry)) return;
        if (g_asked.exchange(true)) return;
        auto* task = F4SE::GetTaskInterface();
        if (!task) { g_asked = false; return; }
        task->AddUITask([] { Tick(); g_asked = false; });
    }
}
