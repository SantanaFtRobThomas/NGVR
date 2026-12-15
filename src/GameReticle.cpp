#include "GameReticle.h"
#include "Config.h"
#include "MenuRef.h"
#include "Stereo.h"

#include <atomic>
#include <chrono>
#include <cstdint>

namespace ngvr::gamereticle
{
    namespace
    {
        constexpr int kFrames = 21;              // ScopeMenu.swf's ScopeMenu clip (sprite 136): 21 frames
        std::atomic<int> g_want{ -1 };           // the frame the drawn scope wants, -1 none: Want, on the game's thread
        std::atomic<int> g_shown{ -1 };          // the frame the movie shows: the menu's advance
        bool             g_registered = false;
        bool             g_asked = false;        // the menu asked open, and not yet asked closed
        int              g_idle = 0;             // Wants in a row with none wanted
        std::chrono::steady_clock::time_point g_cycleStart{};

        // a fixed iGameReticleFrame wins, so the dump cycles only without one
        bool Cycling() { return GetSettings().dumpGameReticles && GetSettings().scopeGameReticleFrame < 0; }

        int CycleFrame()
        {
            const auto now = std::chrono::steady_clock::now();
            if (g_cycleStart == std::chrono::steady_clock::time_point{}) g_cycleStart = now;
            return static_cast<int>(std::chrono::duration<float>(now - g_cycleStart).count()) % kFrames;   // a second each
        }

        class Menu final : public RE::IMenu
        {
        public:
            Menu()
            {
                menuName = menus::kNgvrReticleMenu.data();
                // The game draws a menu only with kCustomRendering and the name of a renderer it draws (IMenu's
                // PassesRenderConditionText, 0x141b198e0, reason 4, as a renderer's draw of its menus asks, 0x141a81f20). In play that's
                // the HUD's, HUDScreenModel: FlatScreenModel, the flat menus', is off then (gov4's renderer lines). Stereo.cpp keeps what
                // this menu draws and puts the HUD's target back as it was.
                menuFlags.set(RE::UI_MENU_FLAGS::kAllowSaving, RE::UI_MENU_FLAGS::kCustomRendering);
                customRendererName = "HUDScreenModel";
                depthPriority = RE::UI_DEPTH_PRIORITY::kScope;
                inputEventHandlingEnabled = false;
                // As the game's ScopeMenu loads it (0x140afc190): BSScaleformManager's LoadMovie (ID 2287422, 0x141b1b1d0), the movie's
                // code object at _root.ScopeMenuInstance, NoBorder (3). Its eighth argument, which CommonLibF4's LoadMovie leaves out, is
                // the game's "narrower than ultrawide" (it loads ScopeMenuUW with ShowAll otherwise).
                using Load_t = bool(RE::BSScaleformManager*, RE::IMenu&, Scaleform::Ptr<Scaleform::GFx::Movie>&, const char*, const char*,
                    std::uint32_t, float, bool);
                static REL::Relocation<Load_t*> load{ RE::ID::BSScaleformManager::LoadMovie };
                auto* const manager = RE::BSScaleformManager::GetSingleton();
                m_loaded = manager && load(manager, *this, uiMovie, "ScopeMenu", "_root.ScopeMenuInstance", 3, 0.0f, true);
                REX::INFO("scope: [Scope] bGameReticle: the menu '{}' {} ScopeMenu's movie{}", menus::kNgvrReticleMenu,
                    m_loaded ? "loaded" : "could NOT load", m_loaded && !menuObj.IsObject() ? ", but has no _root.ScopeMenuInstance" : "");
            }

            void AdvanceMovie(float a_timeDelta, std::uint64_t a_time) override
            {
                Apply();
                RE::IMenu::AdvanceMovie(a_timeDelta, a_time);
            }

        private:
            // The frame wanted, through the movie's own SetOverlay, as ScopeMenu does at its open (0x140afc6c0); the Hold Breath hint off.
            void Apply()
            {
                if (!m_loaded || !menuObj.IsObject()) return;
                if (!m_hintHidden && m_hintTries < 600) {   // the movie's members exist only after its first advances
                    ++m_hintTries;
                    // The Hold Breath hint: its bar hidden, and its buttons too, as ScopeMenu.SetIsVita turns them (ButtonVisible).
                    Scaleform::GFx::Value hint, button, vita;
                    const bool bar = menuObj.GetMember("ButtonHintInstance", &hint) && hint.IsObject();
                    if (bar) {
                        hint.SetMember("visible", Scaleform::GFx::Value(false));
                        hint.SetMember("alpha", Scaleform::GFx::Value(0.0));
                    }
                    if (menuObj.GetMember("HoldBreathButton", &button) && button.IsObject()) button.SetMember("ButtonVisible", Scaleform::GFx::Value(false));
                    if (menuObj.GetMember("HoldBreathButtonForVita", &vita) && vita.IsObject()) vita.SetMember("ButtonVisible", Scaleform::GFx::Value(false));
                    m_hintHidden = bar;
                    if (bar || m_hintTries == 600)
                        REX::INFO("scope: [Scope] bGameReticle: the Hold Breath hint {} (after {} tries; its buttons {} {})", bar ? "hidden" : "NOT found", m_hintTries,
                            button.IsObject(), vita.IsObject());
                }
                if (m_said == 1 && !m_toldState) {   // once: how the game sees it, for a menu it never draws
                    m_toldState = true;
                    REX::INFO("scope: [Scope] bGameReticle: the menu's flags {:#x}, renderer '{}', advanced {}, can be visible {}, top menu test {}, "
                        "quads {}", menuFlags.underlying(), customRendererName.c_str(), hasDoneFirstAdvanceMovie, menuCanBeVisible, passesTopMenuTest,
                        hasQuadsForCumstomRenderer);
                }
                // [Debug] bDumpGameReticles: the game's count of this menu's advances without a draw (IMenu +0x5C), each 20 s: once
                // settled NGVR stops drawing it (Stereo.cpp's ReticleMenuRender).
                if (GetSettings().dumpGameReticles && ++m_advances % 1800 == 1)
                    REX::INFO("scope: [Scope] bGameReticle: advance {}, the game's count of advances without a draw {}", m_advances,
                        static_cast<std::uint32_t>(*reinterpret_cast<const volatile std::uint32_t*>(&advanceWithoutRenderCount)));
                const int want = Cycling() ? CycleFrame() : g_want.load();
                if (want < 0 || want == m_frame) return;
                Scaleform::GFx::Value arg(static_cast<std::int32_t>(want));
                const bool ok = menuObj.Invoke("SetOverlay", nullptr, &arg, 1);
                m_frame = want;
                g_shown = ok ? want : -1;
                if (m_said < 20) {
                    ++m_said;
                    REX::INFO("scope: [Scope] bGameReticle: the overlay's frame {}{}", want, ok ? "" : ": SetOverlay could NOT be called");
                }
            }

            bool m_loaded = false;
            bool m_hintHidden = false;
            bool m_toldState = false;
            int  m_hintTries = 0;
            std::uint64_t m_advances = 0;
            int  m_frame = -1;
            int  m_said = 0;
        };

        RE::IMenu* Create(const RE::UIMessage&) { return new Menu(); }

        void Ask(bool a_open)
        {
            auto* const queue = RE::UIMessageQueue::GetSingleton();
            if (!queue) return;
            queue->AddMessage(RE::BSFixedString(menus::kNgvrReticleMenu.data()), a_open ? RE::UI_MESSAGE_TYPE::kShow : RE::UI_MESSAGE_TYPE::kHide);
            g_asked = a_open;
            REX::INFO("scope: [Scope] bGameReticle: the menu asked {}", a_open ? "open" : "closed");
        }
    }

    void Register()
    {
        const auto& s = GetSettings();
        if (g_registered || (!s.scopeGameReticle && !s.dumpGameReticles)) return;
        auto* const ui = RE::UI::GetSingleton();
        if (!ui) {
            REX::WARN("scope: [Scope] bGameReticle: no UI yet, the menu not registered");
            return;
        }
        ui->RegisterMenu(menus::kNgvrReticleMenu.data(), &Create);
        g_registered = true;
        REX::INFO("scope: [Scope] bGameReticle: the menu '{}' registered", menus::kNgvrReticleMenu);
    }

    void Want(int a_frame)
    {
        if (!g_registered || !g_asked && !MenuDrawHooked()) return;   // unhooked, the game would draw it over the HUD
        if (Cycling()) a_frame = CycleFrame();
        g_want = a_frame;
        if (a_frame >= 0) {
            g_idle = 0;
            if (!g_asked) Ask(true);
        } else if (g_asked && ++g_idle > 90) {   // a gun put away for a moment, or the eye off the scope, keeps it
            Ask(false);
            g_shown = -1;
        }
    }

    int Shown() { return g_shown.load(); }
}
