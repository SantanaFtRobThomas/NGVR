#include "Panel.h"
#include "Camera.h"
#include "Lockpick.h"
#include "Book.h"
#include "CallSite.h"
#include "Forever.h"
#include "MenuRef.h"
#include "Hands.h"
#include "Rays.h"
#include "Terminal.h"
#include "Keyboard.h"
#include "Input.h"
#include "Menu.h"
#include "SideLogic.h"
#include "Blit.h"
#include "PoseMath.h"
#include "GfxValue.h"
#include "Config.h"
#include "Debug.h"
#include "MathLogic.h"
#include "UiLogic.h"
#include "UiSize.h"

#include <set>

#include "Scaleform/G/GFx_Viewport.h"

#include <chrono>
#include <deque>
#include <mutex>
#include <d3d11.h>
#undef ERROR

namespace ngvr::panel
{
    namespace
    {
        struct MenuShown
        {
            std::string menu;
            float part[4]{};
            std::chrono::steady_clock::time_point at{};
        };
        std::mutex g_menuShowsMutex;
        MenuShown  g_menuShows;

        // the UI thread notes it each frame the menu's up; only a note from the last half second counts
        bool MenuShows(std::string_view a_menu, float a_out[4])
        {
            std::scoped_lock l(g_menuShowsMutex);
            if (g_menuShows.menu != a_menu || std::chrono::steady_clock::now() - g_menuShows.at > std::chrono::milliseconds(500)) return false;
            std::copy(std::begin(g_menuShows.part), std::end(g_menuShows.part), a_out);
            return true;
        }

        // game takes cursor from WM_MOUSEMOVE (0x140c3aa16), buttons from WM_INPUT via hooked GetRawInputData (0x140c3a945 -> 0x1416754d0, usButtonFlags +0x1c)
        const auto kFakeRawInput = reinterpret_cast<HRAWINPUT>(static_cast<std::uintptr_t>(0x4E475652));   // "NGVR"
        using GetRawInputDataFn = UINT(WINAPI*)(HRAWINPUT, UINT, LPVOID, PUINT, UINT);
        GetRawInputDataFn g_getRawInputDataOld = nullptr;
        std::mutex g_queueMutex;
        struct FakeEvent { bool keyboard = false; RAWMOUSE mouse{}; RAWKEYBOARD key{}; };
        std::deque<FakeEvent> g_queue;

        UINT WINAPI HookedGetRawInputData(HRAWINPUT a_raw, UINT a_command, LPVOID a_data, PUINT a_size, UINT a_headerSize)
        {
            if (a_raw != kFakeRawInput) return g_getRawInputDataOld ? g_getRawInputDataOld(a_raw, a_command, a_data, a_size, a_headerSize) : static_cast<UINT>(-1);
            constexpr UINT kSize = sizeof(RAWINPUTHEADER) + sizeof(RAWMOUSE);   // the larger of the two, and what the game's buffer takes
            if (!a_size) return static_cast<UINT>(-1);
            if (!a_data) { *a_size = kSize; return 0; }
            if (*a_size < kSize) return static_cast<UINT>(-1);
            FakeEvent e{};
            {
                std::scoped_lock l(g_queueMutex);
                if (g_queue.empty()) return static_cast<UINT>(-1);
                e = g_queue.front();
                g_queue.pop_front();
            }
            auto* out = static_cast<RAWINPUT*>(a_data);
            std::memset(out, 0, kSize);
            out->header.dwSize = kSize;
            if (e.keyboard) { out->header.dwType = RIM_TYPEKEYBOARD; out->data.keyboard = e.key; }
            else { out->header.dwType = RIM_TYPEMOUSE; out->data.mouse = e.mouse; }
            return kSize;
        }

        HWND GameWindow()
        {
            auto* main = RE::Main::GetSingleton();
            return main ? reinterpret_cast<HWND>(main->hwnd) : nullptr;
        }

        void PostMouseFlags(USHORT a_flags, USHORT a_data = 0)
        {
            HWND hwnd = GameWindow();
            if (!hwnd) return;
            if (DryPresses()) {
                REX::INFO("panel: dry: the mouse's buttons {:#x} data {}", a_flags, static_cast<SHORT>(a_data));
                return;
            }
            FakeEvent e{};
            e.mouse.usFlags = MOUSE_MOVE_RELATIVE;
            e.mouse.usButtonFlags = a_flags;
            e.mouse.usButtonData = a_data;
            { std::scoped_lock l(g_queueMutex); g_queue.push_back(e); }
            PostMessageW(hwnd, WM_INPUT, RIM_INPUT, reinterpret_cast<LPARAM>(kFakeRawInput));
        }

        // game's keyboard device reads VKey at +0x1e and Flags at +0x1a (re/text.asm 0x141675140)
        void PostKey(int a_vk, bool a_down)
        {
            HWND hwnd = GameWindow();
            if (!hwnd || a_vk == 0) return;
            if (DryPresses()) {
                REX::INFO("panel: dry: key {:#x} {}", a_vk, a_down ? "down" : "up");
                return;
            }
            FakeEvent e{};
            e.keyboard = true;
            e.key.VKey = static_cast<USHORT>(a_vk);
            e.key.MakeCode = static_cast<USHORT>(MapVirtualKeyW(static_cast<UINT>(a_vk), MAPVK_VK_TO_VSC));
            e.key.Flags = a_down ? RI_KEY_MAKE : RI_KEY_BREAK;
            // without E0 the game reads these as number-pad keys: 0x141675140 switches on it for virtual keys 0x0C to 0x2E
            if (a_vk >= VK_PRIOR && a_vk <= VK_DOWN || a_vk == VK_INSERT || a_vk == VK_DELETE) e.key.Flags |= RI_KEY_E0;
            e.key.Message = a_down ? WM_KEYDOWN : WM_KEYUP;
            { std::scoped_lock l(g_queueMutex); g_queue.push_back(e); }
            PostMessageW(hwnd, WM_INPUT, RIM_INPUT, reinterpret_cast<LPARAM>(kFakeRawInput));
        }

        void PostCursor(int a_x, int a_y)
        {
            if (HWND hwnd = GameWindow()) PostMessageW(hwnd, WM_MOUSEMOVE, uisize::kCursorInUiPixels, MAKELPARAM(a_x, a_y));
        }

        ui::PanelPose  g_pose;
        ui::PanelPose  g_wristPose;
        Screen         g_screen;
        Screen         g_paper;
        ui::PanelRect  g_paperShown{};
        ui::PanelRect  g_shown;
        ui::PanelRect  g_part;
        std::string    g_partMenu;
        bool           g_framed = false;
        ui::Frame      g_frame;
        ui::PanelRect  g_frameRect;
        bool           g_wrist = false;
        float          g_wristGrow = 0;
        bool           g_movieDown = false;
        bool           g_up = false, g_placed = false;
        ui::PanelHit   g_hit;
        math::Vec3     g_laserFrom, g_laserTo;
        bool           g_laserShows = false;
        ui::Cursor     g_cursor;
        bool           g_haveCursor = false;
        ui::ClickHold  g_hold;
        bool           g_clickDown = false;
        bool           g_padSqueeze = false;
        std::atomic<int> g_clickHand{ -1 };
        std::atomic<int> g_stickHand{ -1 };
        std::atomic<bool> g_mouseMode{ false };
        std::atomic<bool> g_inArmor{ false };   // [UI] bPowerArmorColour: InPowerArmorNow, as the UI thread last read it
        std::atomic<bool> g_armorLaserOnly{ false };   // [Laser] bPipboyArmorLaserOnly: on, and InPowerArmorNow, as the UI thread last read it
        bool              g_clickWithheld = false;   // bPipboyArmorLaserOnly kept the press now down from the game, so its release goes too
        std::uint64_t  g_updates = 0;
        // mipmapped since at [Pipboy] fScreenScale=2 it's drawn at about half its size; made once a frame for both eyes
        blit::MipCopy  g_screenMips;
        std::uint64_t  g_screenMipsAt = ~0ull;

        // with [Pipboy] bScreenEffects=0 the picture is grey, since the game's effect is also what colours it
        const float* PipboyColour()
        {
            if (GetSettings().powerArmorColour && InPowerArmor()) return PowerArmorColour();
            static float colour[4]{ 0.08f, 1.0f, 0.09f, 1.0f };   // the game's defaults, if a setting isn't found
            static RE::Setting* const rgb[3]{ RE::GetINISetting("fPipboyEffectColorR:Pipboy"), RE::GetINISetting("fPipboyEffectColorG:Pipboy"),
                RE::GetINISetting("fPipboyEffectColorB:Pipboy") };
            for (int i = 0; i < 3; ++i) if (rgb[i]) colour[i] = std::clamp(rgb[i]->GetFloat(), 0.0f, 1.0f);
            return colour;
        }
        // a frozen menu shows the world as one flat picture; counts drop too, as its close finds the flags off
        void LiveWorld(RE::UI* a_ui, RE::IMenu* a_menu, const std::string& a_name, std::set<std::string>& a_live, std::set<std::string>& a_said)
        {
            const bool frozen = a_menu->menuFlags.any(RE::UI_MENU_FLAGS::kFreezeFrameBackground, RE::UI_MENU_FLAGS::kFreezeFramePause);
            if (!frozen) return;
            if (!ui::NameInList(GetSettings().liveWorldMenus, a_name)) {
                if (a_said.insert(a_name).second)
                    REX::INFO("panel: '{}' freezes the world behind it into one picture (flags {:#x}); [UI] sLiveWorldMenus would keep it drawn", a_name,
                        static_cast<std::uint32_t>(a_menu->menuFlags.underlying()));
                return;
            }
            if (!a_live.insert(a_name).second) return;
            const auto before = a_menu->menuFlags.underlying();
            if (a_menu->menuFlags.all(RE::UI_MENU_FLAGS::kFreezeFrameBackground) && a_ui->freezeFrameMenuBG > 0) {
                a_menu->menuFlags.reset(RE::UI_MENU_FLAGS::kFreezeFrameBackground);
                --a_ui->freezeFrameMenuBG;
            }
            if (a_menu->menuFlags.all(RE::UI_MENU_FLAGS::kFreezeFramePause) && a_ui->freezeFramePause > 0) {
                a_menu->menuFlags.reset(RE::UI_MENU_FLAGS::kFreezeFramePause);
                --a_ui->freezeFramePause;
            }
            REX::INFO("panel: '{}' opened: its flags {:#x} now {:#x}, the world drawn behind it (the UI's freeze counts now {} and {}) ([UI] sLiveWorldMenus)", a_name,
                static_cast<std::uint32_t>(before), static_cast<std::uint32_t>(a_menu->menuFlags.underlying()), a_ui->freezeFrameMenuBG, a_ui->freezeFramePause);
        }

        void LookOnUiThread()
        {
            const auto& s = GetSettings();
            g_inArmor = s.powerArmorColour && InPowerArmorNow();
            g_armorLaserOnly = s.laserPipboyArmorLaserOnly && InPowerArmorNow();
            static std::set<std::string> s_closing;
            auto* game = RE::UI::GetSingleton();
            if (!game) return;
            static std::set<std::string> s_live, s_frozenSaid;
            std::set<std::string> up;
            for (const auto& m : menus::Stack(game)) {
                if (!m) continue;
                const std::string name(m->menuName.c_str());
                up.insert(name);
                LiveWorld(game, m.get(), name, s_live, s_frozenSaid);
                const bool boot = s.skipPipboyBoot && name == "PipboyOpeningSequenceMenu";
                if (!boot && !ui::NameInList(s.closeMenus, name)) continue;
                if (s_closing.insert(name).second) {
                    const bool queued = QueueMenuMessage(name.c_str(), static_cast<int>(RE::UI_MESSAGE_TYPE::kHide));
                    REX::INFO("panel: '{}' opened: closed ({}){}", name, boot ? "[UI] bSkipPipboyBoot" : "[UI] sCloseMenus", queued ? "" : ", but there's no message queue");
                }
            }
            std::erase_if(s_closing, [&](const std::string& a_name) { return !up.contains(a_name); });
            std::erase_if(s_live, [&](const std::string& a_name) { return !up.contains(a_name); });
        }
        const float* ScreenTint()
        {
            const auto& s = GetSettings();
            return s.pipboyScreenEffects || !s.pipboyTintScreen ? nullptr : PipboyColour();
        }

        ID3D11Texture2D* ScreenShown(ID3D11DeviceContext* a_ctx)
        {
            if (g_screenMipsAt != g_updates) {
                g_screenMipsAt = g_updates;
                return blit::WithMips(a_ctx, g_screen.tex, g_screenMips);
            }
            return GetSettings().uiMips && g_screenMips.tex ? g_screenMips.tex : g_screen.tex;
        }
        // in Settings::map's order; in the mouse mode each sends the key its input::Route gives
        constexpr std::uint32_t kControlBit[12]{ kTrigger, kTrigger, kGrip, kGrip, kA, kB, kA, kB, kStickClick, kStickClick, kMenu, kMenu };
        int            g_keyDown[12]{};
        std::uint32_t  g_lastButtons[2]{};
        bool           g_haveButtons = false;
        struct Tap { int vk; std::chrono::steady_clock::time_point until; };
        std::vector<Tap> g_taps;                   // keys down for a moment: the game polls, and a press and release together are nothing
        ui::StickStep  g_stepX, g_stepY, g_stepWheel;
        std::chrono::steady_clock::time_point g_lastUpdate{};
        std::string    g_lastMenus;
        bool           g_backdrop = true;
        ui::HoverGate  g_hover;
        std::string    g_hoverTop;                 // the menu in use when the gate last looked: a new one keeps its own choice
        std::vector<std::string> g_padDown;
        std::string    g_padSaid;
        int            g_rehover = 0;
        std::string    g_focusMenu;
        int            g_focusLooks = 0;
        std::chrono::steady_clock::time_point g_focusAt{};

        void ReleaseKeys()
        {
            for (auto& k : g_keyDown) {
                if (k != 0) PostKey(k, false);
                k = 0;
            }
            for (const auto& tap : g_taps) PostKey(tap.vk, false);
            g_taps.clear();
            g_haveButtons = false;
            g_stepX = {}; g_stepY = {}; g_stepWheel = {};
        }

        // any button release ends the splash: MainMenu::OnButtonEvent 0x141070d80, BSSteamSystemUtility getter 0x1411c3f70 +0x110 clear, MainMenu +0x29b set
        bool SplashWaits()
        {
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) return false;
            static const RE::BSFixedString kMainMenu{ "MainMenu" };
            const auto menu = menus::GetOpen(RE::UI::GetSingleton(), kMainMenu);
            if (!menu) return false;
            static REL::Relocation<std::byte* (*)()> s_steam{ REL::Offset{ 0x11c3f70 } };
            const std::byte* steam = s_steam();
            return steam && steam[0x110] == std::byte{ 0 } && reinterpret_cast<const std::byte*>(menu.get())[0x29b] != std::byte{ 0 };
        }

        // a press is Shift held because MainMenu.swf's onKeyUp takes only Enter, so Shift does nothing but end the splash
        void SplashKey(const Frame& a_frame)
        {
            static bool s_down = false, s_said = false;
            const bool any = AnyPressed(a_frame.hand[0].buttons, a_frame.hand[1].buttons);
            if (!s_down && any && GetSettings().splashAnyButton && SplashWaits()) {
                PostKey(VK_SHIFT, true);
                s_down = true;
                if (!s_said) { s_said = true; REX::INFO("panel: the main menu's \"Press any button\" waits: a press is Shift, so it starts ([Input] bSplashAnyButton)"); }
            } else if (s_down && !any) {
                PostKey(VK_SHIFT, false);
                s_down = false;
            }
        }

        bool KeysFromControllers(const Frame& a_frame, float a_seconds)
        {
            bool stepped = false;
            const auto& s = GetSettings();
            input::NoteMenuPresses(a_frame);   // the game doesn't poll the pad in this mode
            const route::Uses keys = input::MouseRoute();
            for (int i = 0; i < 12; ++i) {
                const int hand = s.controlHand[i];
                const bool now = (a_frame.hand[hand].buttons & kControlBit[i]) != 0;
                const bool was = (g_lastButtons[hand] & kControlBit[i]) != 0;
                // the press that opened the menu is still held as it arrives, so only presses made in this mode count
                if (now && !was && g_haveButtons && keys[i].via == route::Via::Key && keys[i].key != 0 && g_keyDown[i] == 0) {
                    PostKey(keys[i].key, true);
                    g_keyDown[i] = keys[i].key;
                    if (s.logInputEvents) REX::INFO("panel: control {} sends the key {:#x} ({})", i, keys[i].key, route::kWhyNames[static_cast<int>(keys[i].why)]);
                } else if (!now && g_keyDown[i] != 0) {
                    PostKey(g_keyDown[i], false);
                    g_keyDown[i] = 0;
                }
            }
            const auto now = std::chrono::steady_clock::now();
            std::erase_if(g_taps, [&](const Tap& a_tap) { if (now < a_tap.until) return false; PostKey(a_tap.vk, false); return true; });
            auto tap = [&](int a_vk) { PostKey(a_vk, true); g_taps.push_back({ a_vk, now + std::chrono::milliseconds(s.laserTapMs) }); };
            const auto l = input::MenuStickWith(a_frame, input::StickRole::Move);
            if (const int x = ui::StepFromStick(g_stepX, l.x, a_seconds); x != 0) { tap(x > 0 ? VK_RIGHT : VK_LEFT); stepped = true; }
            if (const int y = ui::StepFromStick(g_stepY, l.y, a_seconds); y != 0) { tap(y > 0 ? VK_UP : VK_DOWN); stepped = true; }
            if (const int w = ui::StepFromStick(g_stepWheel, input::MenuStickWith(a_frame, input::StickRole::Turn).y, a_seconds); w != 0) {
                PostMouseFlags(RI_MOUSE_WHEEL, static_cast<USHORT>(static_cast<SHORT>(w > 0 ? WHEEL_DELTA : -WHEEL_DELTA)));
                stepped = true;
            }
            for (int h = 0; h < 2; ++h) g_lastButtons[h] = a_frame.hand[h].buttons;
            g_haveButtons = true;
            return stepped;
        }

        // perk chart's PerkGrid ignores arrow keys on a PC's platform, which the mouse mode is, so the stick calls MoveGrid
        std::atomic<float> g_gridDx{ 0 }, g_gridDy{ 0 };
        void MovePerkGrid(const Frame& a_frame, float a_seconds, const Settings& a_s)
        {
            const auto l = input::MenuStickWith(a_frame, input::StickRole::Move);
            const auto past = [&](float v) { return std::abs(v) <= a_s.stickDeadzone ? 0.0f : v; };
            const float x = past(l.x), y = past(l.y);
            if (x == 0 && y == 0) return;
            // pushed right shows what's to the right, so the grid moves left; pushed down, it moves up
            g_gridDx = g_gridDx + -x * a_s.laserPerkChartStickSpeed * a_seconds;
            g_gridDy = g_gridDy + y * a_s.laserPerkChartStickSpeed * a_seconds;
            static std::atomic<bool> s_asked{ false };
            if (s_asked.exchange(true)) return;
            auto* task = F4SE::GetTaskInterface();
            if (!task) { s_asked = false; return; }
            task->AddUITask([] {
                using GV = Scaleform::GFx::Value;
                const double dx = g_gridDx.exchange(0), dy = g_gridDy.exchange(0);
                s_asked = false;
                auto menu = menus::Get(RE::UI::GetSingleton(), RE::BSFixedString("LevelUpMenu"));
                auto* movie = menu ? menu->uiMovie.get() : nullptr;
                GV grid;
                static int s_said = 0;
                if (!movie || !movie->GetVariable(&grid, "root.Menu_mc.GridView_mc") || !grid.IsObject()) {
                    if (s_said++ < 3) REX::WARN("panel: the perk chart's grid isn't at root.Menu_mc.GridView_mc; [Laser] fPerkChartStickSpeed does nothing");
                    return;
                }
                GV args[3]{ GV(dx), GV(dy), GV(false) };
                const bool ok = grid.Invoke("MoveGrid", nullptr, args, 3);
                using Clock = std::chrono::steady_clock;
                static Clock::time_point s_logged{};
                if (const auto now = Clock::now(); !ok || now - s_logged > std::chrono::milliseconds(500)) {
                    s_logged = now;
                    GV gx, gy;
                    grid.GetMember("x", &gx);
                    grid.GetMember("y", &gy);
                    REX::INFO("panel: the perk chart's grid moved by ({:.0f} {:.0f}){}, now at ({:.0f} {:.0f}) ([Laser] fPerkChartStickSpeed)", dx, dy,
                        ok ? "" : ": MoveGrid FAILED", gfx::Num(gx), gfx::Num(gy));
                }
            });
        }

        // a step "*" is any child, as the Pip-Boy's page is an instance the movie names itself; UI thread only
        bool ShowsAlong(Scaleform::GFx::Value& a_at, std::string_view a_path)
        {
            using GV = Scaleform::GFx::Value;
            if (a_path.empty()) return true;
            const auto num = [](const GV& a_v) { return gfx::Num(a_v); };
            const auto shows = [&](GV& a_v) {
                GV visible, alpha;
                a_v.GetMember("visible", &visible);
                a_v.GetMember("alpha", &alpha);
                return (!visible.IsBoolean() || visible.GetBoolean()) && (alpha.IsUndefined() || num(alpha) > 0.01);
            };
            const auto dot = a_path.find('.');
            const std::string step(a_path.substr(0, dot));
            const auto rest = dot == std::string_view::npos ? std::string_view{} : a_path.substr(dot + 1);
            if (step == "*") {
                GV count;
                const int children = a_at.GetMember("numChildren", &count) ? static_cast<int>(num(count)) : 0;
                for (int i = 0; i < children; ++i) {
                    GV child, index(i);
                    if (a_at.Invoke("getChildAt", &child, &index, 1) && child.IsObject() && shows(child) && ShowsAlong(child, rest)) return true;
                }
                return false;
            }
            GV next;
            if (!a_at.GetMember(step.c_str(), &next) || !next.IsObject()) {
                GV name(step.c_str());
                if (!a_at.Invoke("getChildByName", &next, &name, 1) || !next.IsObject()) return false;
            }
            return shows(next) && ShowsAlong(next, rest);
        }

        // a frame or two old: the UI thread's last look, false until the first comes back
        bool ElementsShow(const std::string& a_menu, const std::vector<std::string>& a_elements)
        {
            static std::atomic<bool> s_asked{ false };
            static std::mutex        s_lock;
            static std::string       s_for;
            static bool              s_shows = false;
            if (a_elements.empty()) return false;
            std::string key = a_menu;
            for (const auto& e : a_elements) key += '|' + e;
            bool shows = false;
            {
                std::scoped_lock l(s_lock);
                shows = s_for == key && s_shows;
            }
            if (!s_asked.exchange(true)) {
                auto* task = F4SE::GetTaskInterface();
                if (!task) { s_asked = false; return shows; }
                task->AddUITask([a_menu, a_elements, key] {
                    bool any = false;
                    auto* ui = RE::UI::GetSingleton();
                    auto menu = menus::Get(ui, RE::BSFixedString(a_menu));
                    Scaleform::GFx::Value root;
                    if (auto* movie = menu ? menu->uiMovie.get() : nullptr; movie && movie->GetVariable(&root, "root") && root.IsObject())
                        for (const auto& e : a_elements) any = any || ShowsAlong(root, e);
                    {
                        std::scoped_lock l(s_lock);
                        s_for = key;
                        s_shows = any;
                    }
                    s_asked = false;
                });
            }
            return shows;
        }

        std::string FocusPath(const Scaleform::GFx::Value& a_obj)
        {
            using GV = Scaleform::GFx::Value;
            std::string path;
            GV at = a_obj;
            for (int i = 0; i < 8 && at.IsObject(); ++i) {
                GV name, parent;
                at.GetMember("name", &name);
                path = (name.IsString() ? std::string(name.GetString()) : std::string("?")) + (path.empty() ? "" : "." + path);
                if (!at.GetMember("parent", &parent)) break;
                at = parent;
            }
            return path;
        }

        // read on the UI thread, one look in flight at a time
        void WatchFocus(const std::string& a_menu)
        {
            static std::atomic<bool> s_asked{ false };
            if (a_menu.empty() || s_asked.exchange(true)) return;
            auto* task = F4SE::GetTaskInterface();
            if (!task) { s_asked = false; return; }
            task->AddUITask([a_menu] {
                static std::string s_said;
                using GV = Scaleform::GFx::Value;
                std::string path = "none";
                auto* ui = RE::UI::GetSingleton();
                auto menu = menus::Get(ui, RE::BSFixedString(a_menu));
                GV root, stage, focus;
                if (auto* movie = menu ? menu->uiMovie.get() : nullptr; movie && movie->GetVariable(&root, "root") && root.IsObject() &&
                    root.GetMember("stage", &stage) && stage.IsObject() && stage.GetMember("focus", &focus) && focus.IsObject())
                    path = FocusPath(focus);
                const std::string said = a_menu + ": " + path;
                if (said != s_said) { REX::INFO("panel: the keyboard's focus in {}", said); s_said = said; }
                s_asked = false;
            });
        }

        // a click leaves Scaleform's focus on a Pip-Boy sub-tab label the page never takes back, so the stick did nothing
        void FocusToList(const std::string& a_menu, bool a_log)
        {
            auto* task = F4SE::GetTaskInterface();
            if (!task || a_menu.empty()) return;
            task->AddUITask([a_menu, a_log] {
                using GV = Scaleform::GFx::Value;
                auto* ui = RE::UI::GetSingleton();
                auto menu = menus::Get(ui, RE::BSFixedString(a_menu));
                auto* movie = menu ? menu->uiMovie.get() : nullptr;
                GV root, stage, focus;
                if (!movie || !movie->GetVariable(&root, "root") || !root.IsObject() || !root.GetMember("stage", &stage) || !stage.IsObject())
                    return;
                stage.GetMember("focus", &focus);
                const auto num = [](const GV& a) { return gfx::Num(a); };
                const auto hidden = [](const GV& a) { GV v; return a.GetMember("visible", &v) && v.IsBoolean() && !v.GetBoolean(); };
                const auto isList = [](const GV& a) { GV e, i; return a.GetMember("entryList", &e) && e.IsArray() && a.GetMember("selectedIndex", &i) && !i.IsUndefined(); };
                const char* why = nullptr;
                if (!focus.IsObject()) {
                    why = "nothing";
                } else if (GV on; !focus.GetMember("stage", &on) || !on.IsObject()) {
                    why = "off the stage";
                } else {
                    GV at = focus;
                    for (int i = 0; i < 32 && at.IsObject() && !why; ++i) {
                        if (hidden(at)) why = "hidden";
                        GV parent;
                        if (!at.GetMember("parent", &parent)) break;
                        at = parent;
                    }
                    GV type, html;
                    if (!why && focus.GetMember("type", &type) && type.IsString() && std::string_view(type.GetString()) != "input" &&
                        focus.GetMember("htmlText", &html) && html.IsString())
                        why = "a label";
                }
                const std::string was = focus.IsObject() ? FocusPath(focus) : "none";
                if (!why) {
                    if (a_log) REX::INFO("panel: after the click the keyboard's focus in {} is {}, left there", a_menu, was);
                    return;
                }
                std::vector<GV> lists;
                int looked = 0;
                std::function<void(GV&, int)> look = [&](GV& a_obj, int a_depth) {
                    GV count;
                    const int n = a_obj.GetMember("numChildren", &count) ? static_cast<int>(num(count)) : 0;
                    for (int i = 0; i < n && looked < 4000 && lists.size() < 8; ++i) {
                        GV index(i), child;
                        if (!a_obj.Invoke("getChildAt", &child, &index, 1) || !child.IsObject()) continue;
                        ++looked;
                        if (hidden(child)) continue;
                        if (isList(child)) { lists.push_back(child); continue; }
                        if (a_depth < 16) look(child, a_depth + 1);
                    }
                };
                look(root, 0);
                GV mx, my;
                stage.GetMember("mouseX", &mx);
                stage.GetMember("mouseY", &my);
                const GV* pick = lists.empty() ? nullptr : &lists.front();
                for (auto& l : lists) {
                    GV args[3] = { GV(num(mx)), GV(num(my)), GV(true) }, hit;
                    if (l.Invoke("hitTestPoint", &hit, args, 3) && hit.IsBoolean() && hit.GetBoolean()) { pick = &l; break; }
                }
                if (pick) stage.SetMember("focus", *pick);
                if (a_log) {
                    std::string all;
                    for (const auto& l : lists) all += (all.empty() ? "" : ", ") + FocusPath(l);
                    REX::INFO("panel: after the click the keyboard's focus in {} was {} ({}); {}; lists on show: {}", a_menu, was, why,
                        pick ? "given to " + FocusPath(*pick) : std::string("none to give it to"), all.empty() ? "none" : all);
                }
            });
        }

        bool TellMovie(const std::string& a_menu, float a_u, float a_v, bool a_down)
        {
            auto* uiSingleton = RE::UI::GetSingleton();
            const RE::BSFixedString name(a_menu);
            auto menu = menus::Get(uiSingleton, name);
            auto* movie = menu ? menu->uiMovie.get() : nullptr;
            if (!movie) return false;
            Scaleform::GFx::Viewport vp;
            movie->GetViewport(&vp);
            const float x = a_u * static_cast<float>(vp.bufferWidth) - static_cast<float>(vp.left);
            const float y = a_v * static_cast<float>(vp.bufferHeight) - static_cast<float>(vp.top);
            movie->NotifyMouseState(x, y, DryClick(a_down, "a menu's movie") ? 1u : 0u, 0);
            return true;
        }

        // game ignores hint clicks (Book.swf's onTakeButton and onBackButton are empty), so a clicked hint holds its pad button 0.12 s
        std::atomic<std::uint32_t> g_hintBit{ 0 };
        std::atomic<std::int64_t>  g_hintUntil{ 0 };   // steady_clock ticks

        // names from Book.swf's NameToTextMap; triggers as 0x10000 (LT) and 0x20000 (RT), 0 for d-pad pairs and sticks
        std::uint32_t HintPadBit(std::string_view a_name)
        {
            static constexpr std::pair<std::string_view, std::uint32_t> kNames[] = {
                { "A", 0x1000 }, { "B", 0x2000 }, { "X", 0x4000 }, { "Y", 0x8000 }, { "L1", 0x0100 }, { "R1", 0x0200 }, { "L2", 0x10000 },
                { "R2", 0x20000 }, { "L2_Alt", 0x10000 }, { "R2_Alt", 0x20000 }, { "L3", 0x0040 }, { "R3", 0x0080 }, { "Start", 0x0010 },
                { "Select", 0x0020 },
            };
            // the button bar's hints have the bare name: its TAKE was "A"
            for (const std::string_view pre : { "Xenon_", "PSN_", "" }) {
                if (!a_name.starts_with(pre)) continue;
                const auto rest = a_name.substr(pre.size());
                for (const auto& [name, bit] : kNames) if (rest == name) return bit;
            }
            return 0;
        }

        // on the UI thread after a click's release; BSButtonHint.bMouseOver comes from its own rollover at TellMovie's point
        void PressHintUnderLaser(const std::vector<std::string>& a_menus, bool a_log)
        {
            auto* task = F4SE::GetTaskInterface();
            if (!task) return;
            task->AddUITask([a_menus, a_log] {
                using GV = Scaleform::GFx::Value;
                const auto num = [](const GV& a_v) { return gfx::Num(a_v); };
                const auto shows = [&](GV a_at) {
                    for (int i = 0; i < 32 && a_at.IsObject(); ++i) {
                        GV visible, alpha, parent;
                        a_at.GetMember("visible", &visible);
                        a_at.GetMember("alpha", &alpha);
                        if ((visible.IsBoolean() && !visible.GetBoolean()) || (!alpha.IsUndefined() && num(alpha) <= 0.01)) return false;
                        if (!a_at.GetMember("parent", &parent)) break;
                        a_at = parent;
                    }
                    return true;
                };
                std::string seen;
                for (const auto& m : a_menus) {
                    auto menu = menus::Get(RE::UI::GetSingleton(), RE::BSFixedString(m));
                    auto* movie = menu ? menu->uiMovie.get() : nullptr;
                    GV root;
                    if (!movie || !movie->GetVariable(&root, "root") || !root.IsObject()) continue;
                    std::vector<GV> hints;
                    int looked = 0;
                    std::function<void(GV&, int)> look = [&](GV& a_obj, int a_depth) {
                        GV count;
                        const int n = a_obj.GetMember("numChildren", &count) ? static_cast<int>(num(count)) : 0;
                        for (int i = 0; i < n && looked < 4000; ++i) {
                            GV index(i), child, over;
                            if (!a_obj.Invoke("getChildAt", &child, &index, 1) || !child.IsObject()) continue;
                            ++looked;
                            if (child.GetMember("bMouseOver", &over) && over.IsBoolean()) { hints.push_back(child); continue; }
                            if (a_depth < 12) look(child, a_depth + 1);
                        }
                    };
                    look(root, 0);
                    GV stage, mx, my;
                    const bool mouse = root.GetMember("stage", &stage) && stage.IsObject() && stage.GetMember("mouseX", &mx) && stage.GetMember("mouseY", &my) &&
                        mx.IsNumber() && my.IsNumber();
                    if (a_log && mouse) seen += std::format("{}{}'s mouse ({:.0f} {:.0f})", seen.empty() ? "" : "; ", m, num(mx), num(my));
                    for (auto& h : hints) {
                        GV over, button, text, disabled;
                        h.GetMember("bMouseOver", &over);
                        h.GetMember("ControllerButton", &button);
                        h.GetMember("ButtonText", &text);
                        h.GetMember("ButtonDisabled", &disabled);
                        const std::string name = button.IsString() ? button.GetString() : "";
                        const std::string label = text.IsString() ? text.GetString() : "";
                        const bool under = over.IsBoolean() && over.GetBoolean();
                        std::string box;
                        if (mouse) {
                            GV rect, x, y, w, ht;
                            if (a_log && h.Invoke("getBounds", &rect, &stage, 1) && rect.IsObject() && rect.GetMember("x", &x) && rect.GetMember("y", &y) &&
                                rect.GetMember("width", &w) && rect.GetMember("height", &ht))
                                box = std::format(" at ({:.0f} {:.0f} {:.0f} {:.0f})", num(x), num(y), num(w), num(ht));
                        }
                        if (a_log) seen += std::format("{}{} '{}' {}{}{}", seen.empty() ? "" : ", ", m, label, name, box, under ? " (under)" : "");
                        if (!under) continue;
                        const bool off = (disabled.IsBoolean() && disabled.GetBoolean()) || !shows(h);
                        const std::uint32_t bit = off ? 0u : HintPadBit(name);
                        REX::INFO("panel: the click let go on {}'s hint '{}' ({}): {} ([Laser] sHintClickMenus)", m, label, name,
                            bit ? std::format("its button {:#x} pressed", bit) : off ? std::string("off, nothing pressed") : std::string("no pad button for it"));
                        if (bit) {
                            g_hintBit = bit;
                            g_hintUntil = (std::chrono::steady_clock::now() + std::chrono::milliseconds(120)).time_since_epoch().count();
                        }
                        return;
                    }
                }
                if (a_log) REX::INFO("panel: the click let go on no hint ([Laser] sHintClickMenus); the hints: {}", seen.empty() ? "none" : seen);
            });
        }

        // the game's CursorMenu draws into the Pip-Boy's screen kept to the flat screen's rect, stuck top left, so it's hidden
        std::atomic<bool> g_cursorHidden{ false };   // as the UI thread last left CursorMenu's root
        void KeepGameCursor(bool a_hide)
        {
            static bool s_wanted = false;
            static auto s_next = std::chrono::steady_clock::time_point{};
            const auto tick = std::chrono::steady_clock::now();
            const bool changed = a_hide != s_wanted;
            s_wanted = a_hide;
            if (!changed && (tick < s_next || (!a_hide && !g_cursorHidden))) return;
            s_next = tick + std::chrono::milliseconds(250);
            if (auto* task = F4SE::GetTaskInterface()) task->AddUITask([a_hide, changed] {
                auto* uiSingleton = RE::UI::GetSingleton();
                static const RE::BSFixedString& cursorName = Forever<RE::BSFixedString>("CursorMenu");
                auto menu = menus::Get(uiSingleton, cursorName);
                auto* movie = menu ? menu->uiMovie.get() : nullptr;
                Scaleform::GFx::Value root, shown(!a_hide);
                const bool done = movie && movie->GetVariable(&root, "root") && root.IsObject() && root.SetMember("visible", shown);
                // not up: nothing's hidden, and the menu the game makes next starts out shown
                const bool was = g_cursorHidden.exchange(a_hide && done);
                if (changed || was != (a_hide && done))
                    REX::INFO("panel: the game's cursor {} ([Laser] bPipboyHideCursor)", a_hide ? (done ? "hidden on the Pip-Boy's screen" : "to be hidden, not up yet") : (done ? "shown again" : "not up, nothing to show"));
            });
        }


        // layer 6 is the projectiles', which hits bodies; the console runs prid from the game's task queue
        void ConsolePick(const math::Vec3& a_from, const math::Vec3& a_along)
        {
            const auto& s = GetSettings();
            math::Vec3 from, along;
            if (!hands::WorldFromTrack(a_from, a_along, from, along)) { REX::INFO("panel: console pick: the laser isn't in the world yet"); return; }
            const auto hit = rays::Cast(from, math::Add(from, math::Scale(along, s.laserConsolePickUnits)), 6);
            auto* const ref = hit.hit && hit.object ? RE::TESObjectREFR::FindReferenceFor3D(hit.object) : nullptr;
            REX::INFO("panel: console pick from ({:.0f} {:.0f} {:.0f}) along ({:.2f} {:.2f} {:.2f}): {}", from.x, from.y, from.z, along.x, along.y, along.z,
                !hit.hit ? std::string("nothing") : std::format("'{}' on layer {} at ({:.0f} {:.0f} {:.0f}), {}", hit.object ? hit.object->name.c_str() : "", hit.layer,
                    hit.point.x, hit.point.y, hit.point.z, ref ? std::format("reference {:08X}", ref->GetFormID()) : std::string("no reference")));
            if (!ref) return;
            const auto id = ref->GetFormID();
            if (auto* const task = F4SE::GetTaskInterface()) task->AddTask([id] { RE::Console::ExecuteCommand(std::format("prid {:08X}", id).c_str()); });
        }

    }

    void EyeClip(const math::Vec3 a_points[4], const math::Vec3& a_headPos, const math::Mat3& a_headRot, const EyeInfo& a_e, float a_out[4][4])
        {
        const math::Vec3 off{ a_e.toHead[0][3], a_e.toHead[1][3], a_e.toHead[2][3] };
        math::Mat3 rot;
        for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) rot.m[r][c] = a_e.toHead[r][c];
        const auto t = math::EyeTangentsFromRaw(a_e.left, a_e.right, a_e.top, a_e.bottom);
        for (int i = 0; i < 4; ++i) {
            const auto c = ui::ToEyeClip(a_points[i], a_headPos, a_headRot, off, rot, t);
            a_out[i][0] = c.x; a_out[i][1] = c.y; a_out[i][2] = c.z; a_out[i][3] = c.w;
        }
    }

    namespace
    {
        bool VideoWidthNow(const Settings& a_s)
        {
            if (a_s.videoPanelWidth <= 0) return false;
            static const RE::BSFixedString& s_bink = Forever<RE::BSFixedString>("PlayBinkMenu");
            return menus::IsOpen(RE::UI::GetSingleton(), s_bink);
        }
        float WidthOf(const Settings& a_s, bool a_video) { return a_video ? a_s.videoPanelWidth : a_s.panelWidth; }

        float CurveOf(const Settings& a_s, float a_width)
        {
            if (a_s.panelCurve <= 0) return 0;
            return std::min(a_width * a_s.panelCurve / std::max(a_s.panelDepth, 0.1f), math::Rad(300.0f));
        }

        template <class F>
        bool EachStrip(const ui::PanelPose& a_pose, const math::Vec3& a_headPos, const math::Mat3& a_headRot, const EyeInfo& a_e, F&& a_draw)
        {
            const int n = ui::StripCount(a_pose);
            for (int i = 0; i < n; ++i) {
                float u0 = 0, u1 = 1;
                const auto strip = ui::Strip(a_pose, i, n, u0, u1);
                math::Vec3 c[4];
                ui::PanelCorners(strip, c);
                float clip[4][4];
                EyeClip(c, a_headPos, a_headRot, a_e, clip);
                if (!a_draw(clip, u0, u1)) return false;
            }
            return true;
        }
    }

    bool InstallHooks()
    {
        const auto& s = GetSettings();
        if (!s.laserEnabled) return false;
        const auto old = REX::FModule::GetExecutingModule().SetImportFunctionPointer("GetRawInputData", "USER32.dll", reinterpret_cast<void*>(&HookedGetRawInputData));
        g_getRawInputDataOld = reinterpret_cast<GetRawInputDataFn>(old);
        REX::INFO("panel: GetRawInputData import {}", old ? "hooked" : "NOT FOUND: the laser can't click");
        return old != nullptr;
    }

    void InstallMenuBlurPatch()
    {
        if (!GetSettings().noMenuBlur) { REX::INFO("panel: [UI] bNoMenuBlur=0, the world blurs behind menus"); return; }
        // id 2284783 at 0x141a83bc0, unnamed in CommonLibF4; called as kUsesBlurredBackground menus come and go (0x141a81278, 0x141a80b0a)
        const auto at = REL::Relocation<std::uintptr_t>{ REL::ID{ 2284783 } }.address();
        const std::uint8_t expected[]{ 0x48, 0x89, 0x74, 0x24, 0x10 };   // mov [rsp+0x10],rsi
        if (std::memcmp(reinterpret_cast<const void*>(at), expected, sizeof expected) != 0) {
            REX::WARN("panel: the menu blur's event isn't where expected ({:#x}); not patched", at);
            return;
        }
        std::uint32_t old = 0;
        if (!REX::W32::VirtualProtect(reinterpret_cast<void*>(at), 1, 0x40 /*PAGE_EXECUTE_READWRITE*/, &old)) {
            REX::WARN("panel: VirtualProtect failed at {:#x}", at);
            return;
        }
        *reinterpret_cast<std::uint8_t*>(at) = 0xC3;
        REX::W32::VirtualProtect(reinterpret_cast<void*>(at), 1, old, &old);
        REX::INFO("panel: the blur behind menus is off, at {:#x}", at);
    }

    namespace
    {
        // pause menu's constructor 0x140ad0aa0 calls the load screen's show 0x14099a3f0, a head-locked test card; the main menu's calls stay
        constexpr std::uint32_t kPauseShowSite = 0xad0cd4, kLoadScreenShow = 0x99a3f0;
        struct TestCardHook
        {
            using Fn = void(void*, bool, bool);
            static inline REL::THook<Fn>* hook = nullptr;
            static void Call(void* a_loadScreen, bool a_overWorld, bool a_force)
            {
                if (GetSettings().noTestCard && a_overWorld) {
                    static int s_said = 0;
                    if (s_said++ < 3) REX::INFO("panel: the Pause menu's test card (the loading screen's grid over the world) not shown ([UI] bNoTestCard)");
                    return;
                }
                (*hook)(a_loadScreen, a_overWorld, a_force);
            }
        };
    }

    void InstallNoTestCard()
    {
        if (!GetSettings().noTestCard) { REX::INFO("panel: [UI] bNoTestCard=0, the Pause menu shows the test card over the world"); return; }
        if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) { REX::WARN("panel: the Pause menu's test card is only known for 1.11.240; shown"); return; }
        if (!callsite::Is(REL::Offset{ kPauseShowSite }.address(), REL::Offset{ kLoadScreenShow }.address())) {
            REX::WARN("panel: the Pause menu's call that shows the test card isn't as expected; shown");
            return;
        }
        static REL::THook<TestCardHook::Fn> h{ "Pause menu test card", REL::Offset{ kPauseShowSite }, 0, &TestCardHook::Call };
        TestCardHook::hook = &h;
        REX::INFO("panel: the Pause menu's test card {} ([UI] bNoTestCard)", h.Init() && h.Enable() ? "kept off" : "hook FAILED: shown");
    }

    void Update(const Frame& a_frame, bool a_up, float a_aspect, int a_windowW, int a_windowH, const Screen* a_screen)
    {
        const auto& s = GetSettings();
        // looked at on the UI thread once a frame, one look in flight at a time
        if (s.powerArmorColour || !s.closeMenus.empty() || s.laserPipboyArmorLaserOnly || !s.liveWorldMenus.empty() || s.skipPipboyBoot) {
            static std::atomic<bool> s_asked{ false };
            if (!s_asked.exchange(true)) {
                if (auto* task = F4SE::GetTaskInterface()) task->AddUITask([] { LookOnUiThread(); s_asked = false; });
                else s_asked = false;
            }
        }
        if (s.powerArmorColour) {
            static bool s_said = false;
            if (g_inArmor != s_said) {
                s_said = g_inArmor;
                const float* c = PowerArmorColour();
                REX::INFO("panel: {}", s_said ? std::format("in power armor: its colour {:.2f} {:.2f} {:.2f} for the Pip-Boy's frame and the quest markers", c[0], c[1], c[2]) : std::string("out of power armor: the HUD's and the Pip-Boy's colours again"));
            }
        } else {
            g_inArmor = false;
        }
        const bool wasUp = g_up;
        g_up = a_up;
        ++g_updates;
        const bool headValid = a_frame.head.valid;
        static bool s_videoWas = false;
        const bool video = a_up && VideoWidthNow(s);
        const bool videoTurned = video != s_videoWas && g_placed && wasUp;
        s_videoWas = video;
        if (a_up && headValid && (!wasUp || !g_placed || s.panelAnchor == "head" || videoTurned)) {
            const auto forward = math::Mul(MatOf(a_frame.head), math::Vec3{ 0, 0, -1 });
            const float width = WidthOf(s, video);
            g_pose = ui::PlacePanel(PosOf(a_frame.head), forward, s.panelDepth, s.panelLift, width, a_aspect);
            g_pose.curve = CurveOf(s, width);
            if (!g_placed || !wasUp || videoTurned)
                REX::INFO("panel: placed {:.2f} m wide at ({:.2f} {:.2f} {:.2f}){}", width, g_pose.centre.x, g_pose.centre.y, g_pose.centre.z,
                    video ? " for a video ([UI] fVideoPanelWidth)" : videoTurned ? ", the video over" : "");
            g_placed = true;
        }
        if (!a_up) g_placed = false;

        const auto now = std::chrono::steady_clock::now();
        const float seconds = g_lastUpdate.time_since_epoch().count() ? std::chrono::duration<float>(now - g_lastUpdate).count() : 0.0f;
        g_lastUpdate = now;
        if (g_updates % 30 == 0) {   // a record of what's on the menu stack, for the logs of unattended tests
            std::string menus;
            if (auto* ui = RE::UI::GetSingleton()) { for (const auto& m : menus::Stack(ui)) { if (m) { menus += m->menuName.c_str(); menus += ' '; } } }
            if (menus != g_lastMenus) {
                g_lastMenus = menus;
                REX::INFO("panel: menus now: {}", menus);
                if (auto* ui = RE::UI::GetSingleton(); ui && s.laserLog) {
                    for (const auto& m : menus::Stack(ui)) {
                        if (!m) continue;
                        auto* movie = m->uiMovie.get();
                        REX::INFO("panel:   {} flags {:#x} input context {:#x} renderer '{}' depth {} can be visible {} quads {} movie visible {}", m->menuName.c_str(),
                            m->menuFlags.underlying(), static_cast<std::int32_t>(m->inputContext.underlying()), m->customRendererName.c_str(), static_cast<int>(m->depthPriority), m->menuCanBeVisible,
                            m->hasQuadsForCumstomRenderer, movie ? movie->GetVisible() : false);
                    }
                }
            }
        }

        if (s.panelOnlyForInput && g_updates % 30 == 0) {
            static std::set<std::string> s_said;
            for (const auto& m : MenusUp()) {
                if (m.name.empty() || ui::NameInList(s.worldMenus, m.name) || ui::MenuNeedsPanel(m, s.worldMenus, true)) continue;
                if (s_said.emplace(m.name).second) REX::INFO("panel: '{}' (flags {:#x}, input context {:#x}) takes no input, so it stays on the overlay with the HUD", m.name, m.flags, m.context);
            }
        }
        // only while the Pip-Boy is the menu in use: a pause menu over it takes the panel and the laser
        g_screen = a_screen ? *a_screen : Screen{};
        g_paper = {};
        if (g_screen.drawOnly) std::swap(g_paper, g_screen);
        std::vector<std::string> stack;
        if (!a_up) g_paper = {};
        if (a_up) {
            if (auto* ui = RE::UI::GetSingleton()) { for (const auto& m : menus::Stack(ui)) { if (m) stack.emplace_back(m->menuName.c_str()); } }
            if (g_screen.tex && !ui::OnTopOfStack(stack, g_screen.menu, s.pipboyPassive)) g_screen = {};
            if (g_paper.drawOnly && !ui::OnTopOfStack(stack, g_paper.menu, s.pipboyPassive)) g_paper = {};
            if (g_paper.drawOnly) g_paperShown = ui::CentredRect(s.pipboyTop, s.pipboyHeight, g_paper.aspect > 0 ? g_paper.aspect : 0.7f, a_aspect);
            // no backdrop over the Looks menu's third-person character or a [Book] bWorld book: both are in the world behind it
            g_backdrop = ui::NeedsPanel(MenusUp(), terminal::WorldMenus(s.worldMenus) + "," + s.noBackdropMenus + (LooksHeld() ? ",LooksMenu" : "") +
                (book::WorldShown() || g_paper.drawOnly ? ",BookMenu" : ""), s.panelOnlyForInput);
        }
        {
            ui::PanelRect part{};
            const float* f = s.consoleRegion;
            std::string which;
            if (a_up && s.consoleSmallPanel && s.consoleFromScreen && !g_screen.tex && f[2] > 0 && f[3] > 0 &&
                ui::OnlyConsoleNeedsPanel(MenusUp(), s.worldMenus, s.panelOnlyForInput)) {
                part = { f[0], f[1], std::min(1.0f, f[0] + f[2]), std::min(1.0f, f[1] + f[3]) };
                which = "the console's part alone ([UI] bConsoleSmallPanel)";
            }
            std::string partMenu;
            if (float p[4]; which.empty() && a_up && !g_screen.tex && !s.smallPanelMenus.empty() &&
                ui::SmallPanelPart(s.smallPanelMenus, MenusUp(), s.worldMenus, s.panelOnlyForInput, p, which)) {
                partMenu = which;
                part = { p[0], p[1], p[2], p[3] };
                float shows[4];
                const bool grown = s.smallPanelFits && MenuShows(which, shows) && ui::GrowPart(p, shows, s.smallPanelFitMargin);
                if (grown) part = { p[0], p[1], p[2], p[3] };
                which = std::format("{}'s part alone ([UI] sSmallPanelMenus{})", which, grown ? std::format(", grown to hold what of it shows, u {:.2f}..{:.2f} v {:.2f}..{:.2f}: bSmallPanelFits", shows[0], shows[2], shows[1], shows[3]) : "");
            }
            const bool cropped = part.u0 != 0 || part.v0 != 0 || part.u1 != 1 || part.v1 != 1;
            static std::string s_said;
            if (const std::string said = cropped ? which : std::string(); said != s_said) {
                s_said = said;
                REX::INFO("panel: {}", cropped ? std::format("{}, u {:.2f}..{:.2f} v {:.2f}..{:.2f}", which, part.u0, part.u1, part.v0, part.v1)
                                             : std::string("the whole panel again"));
            }
            g_part = part;
            g_partMenu = std::move(partMenu);
        }
        // the Pip-Boy blurs by its own image-space modifier, not the menu blur: triggered at 0x140b519b0, 0x140b5209d, name in global 0x1432901b8
        if (a_screen && s.noMenuBlur) {
            static const RE::BSFixedString& imod = Forever<RE::BSFixedString>("PipboyMenuImod");
            RE::ImageSpaceModifierInstanceForm::Stop(imod);
        }
        g_wrist = false;
        if (g_screen.tex) {
            D3D11_TEXTURE2D_DESC td{};
            g_screen.tex->GetDesc(&td);
            if (static std::uint32_t s_loggedW = 0; s_loggedW != td.Width) {
                s_loggedW = td.Width;
                REX::INFO("panel: the Pip-Boy's screen is {}x{}, format {}", td.Width, td.Height, static_cast<int>(td.Format));
            }
            const float* crop = g_screen.crop;
            const float screenAspect = td.Height ? static_cast<float>(td.Width) * (crop[2] - crop[0]) / (static_cast<float>(td.Height) * (crop[3] - crop[1])) : 1.25f;
            const float su0 = g_screen.u1 - g_screen.u0, sv0 = g_screen.v1 - g_screen.v0;
            g_shown = s.pipboyLayout == "game" && g_screen.windowCursor ? ui::PanelRect{ g_screen.u0 + crop[0] * su0, g_screen.v0 + crop[1] * sv0, g_screen.u0 + crop[2] * su0, g_screen.v0 + crop[3] * sv0 }
                                               : ui::CentredRect(s.pipboyTop, s.pipboyHeight, screenAspect, a_aspect);
            const auto& wristHand = a_frame.hand[s.pipboyHandAt];
            if (s.pipboyMode == "wrist" && g_screen.windowCursor && wristHand.tracked && wristHand.pose.valid) {   // the terminal's is always projected
                hands::Mount3 on{ { s.pipboyOffset[0], s.pipboyOffset[1], s.pipboyOffset[2] }, s.pipboyTurn[0], s.pipboyTurn[1], s.pipboyTurn[2] };
                if (s.pipboyMirrored) on = hands::MirrorMount(on);
                g_wristPose = ui::WristPanel(PosOf(wristHand.pose), MatOf(wristHand.pose), on.offset, on.pitch, on.yaw, on.roll, s.pipboyWidth, screenAspect);
                g_wrist = true;
                if (s.pipboyWristGrow != 1.0f && headValid) {
                    const auto headRot = MatOf(a_frame.head);
                    const float target = ui::InViewShare(g_wristPose, PosOf(a_frame.head), math::Mul(headRot, math::Vec3{ 0, 0, -1 }), s.pipboyWristGrowNear, s.pipboyWristGrowFar);
                    const auto at = std::chrono::steady_clock::now();
                    static auto s_last = at;
                    const float dt = std::clamp(std::chrono::duration<float>(at - s_last).count(), 0.0f, 0.1f);
                    s_last = at;
                    const float step = s.pipboyWristGrowSeconds > 0 ? dt / s.pipboyWristGrowSeconds : 1.0f;
                    g_wristGrow += std::clamp(target - g_wristGrow, -step, step);
                    g_wristPose = ui::Grown(g_wristPose, PosOf(a_frame.head), 1.0f + (s.pipboyWristGrow - 1.0f) * g_wristGrow, s.pipboyWristGrowToEye * g_wristGrow);
                    static int s_said = -1;
                    const int state = g_wristGrow > 0.99f ? 2 : g_wristGrow > 0.01f ? 1 : 0;
                    if (state != s_said) {
                        s_said = state;
                        REX::INFO("panel: the wrist's screen {} ([Pipboy] fWristGrow {:.2f}), {:.3f} m wide", state == 2 ? "grown" : state == 1 ? "growing or shrinking" : "at its own size", s.pipboyWristGrow, g_wristPose.width);
                    }
                }
            }
        }
        g_framed = g_screen.tex && !g_wrist && s.pipboyFrame && g_shown.v1 > g_shown.v0;
        if (g_framed) {
            g_frame.aspect = (g_shown.u1 - g_shown.u0) / (g_shown.v1 - g_shown.v0) * a_aspect;
            g_frame.bulge = s.pipboyFrameBulge;
            g_frame.corner = s.pipboyFrameCorner;
            g_frame.border = s.pipboyFrameBorder;
            g_frame.margin = g_frame.bulge + 0.03f;   // room for the bow and the smoothed edge
            g_frameRect = ui::FrameRect(g_shown, g_frame.margin, a_aspect);
        }

        if (a_up && g_placed && headValid && s.laserGripReplaces) {
            static bool s_gripWas = false;
            const bool grip = (input::PlayButtons(s.controlHand[3], a_frame.hand[s.controlHand[3]].buttons) & kGrip) != 0;
            if (grip && !s_gripWas) {
                const auto forward = math::Mul(MatOf(a_frame.head), math::Vec3{ 0, 0, -1 });
                const float width = WidthOf(s, VideoWidthNow(s));
                g_pose = ui::PlacePanel(PosOf(a_frame.head), forward, s.panelDepth, s.panelLift, width, a_aspect);
                g_pose.curve = CurveOf(s, width);
                REX::INFO("panel: the left grip put it where you're looking, at ({:.2f} {:.2f} {:.2f}) ([Laser] bLeftGripReplacesPanel)", g_pose.centre.x, g_pose.centre.y, g_pose.centre.z);
            }
            s_gripWas = grip;
        }

        const bool wasDown = g_clickDown;
        g_laserShows = false;
        // before any return: its Shift goes up as the controls are let go, panel up or hand tracked or not
        SplashKey(a_frame);
        const int hand = s.laserHandAt;
        const auto& c = a_frame.hand[hand];
        // no laser where the trigger has other jobs: turning a VR lockpick, or a video's or the credits' button
        const bool triggerPad = input::TriggerPadMenuButton() != 0;
        // the credits close on the press, so the held squeeze would click the main menu's Credits under the laser
        if ((c.buttons & kTrigger) == 0) g_padSqueeze = false;
        else if ((triggerPad || input::TriggerPadSqueeze(hand)) && !g_padSqueeze) {
            g_padSqueeze = true;
            REX::INFO("panel: the laser hand's trigger squeezed for a menu of [Input] sTriggerPadMenus: no click till it's let go (the menu {}, the "
                "pad's route {})", triggerPad ? "up" : "gone", input::TriggerPadSqueeze(hand) ? "had it" : "hadn't");
        }
        if (!s.laserEnabled || !a_up || !g_placed || !c.tracked || !c.pose.valid || menu::QuickOpen() || menu::KeysOpen() || (lockpick::Active() && !lockpick::BoxUp()) || triggerPad) {
            if (wasDown && !g_padDown.empty()) {
                for (const auto& m : g_padDown) TellMovie(m, -1, -1, false);
                g_padDown.clear();
                g_clickDown = false;
            }
            if (wasDown) {
                if (!g_clickWithheld) PostMouseFlags(RI_MOUSE_LEFT_BUTTON_UP);
                g_clickDown = g_clickWithheld = false;
            }
            g_clickHand = -1;
            g_stickHand = -1;
            g_haveCursor = false;
            g_movieDown = false;
            if (g_mouseMode) {
                REX::INFO("panel: mouse mode off: {}", !s.laserEnabled ? "the laser's off" : !a_up ? "the panel's down" : !g_placed ? "the panel isn't placed" :
                    !c.tracked || !c.pose.valid ? "the laser's hand isn't tracked" : menu::QuickOpen() ? "the quick wheel's open" :
                    menu::KeysOpen() ? "NGVR's keyboard is open ([Input] bOwnKeyboard)" : triggerPad ? "the triggers are the menu's ([Input] sTriggerPadMenus)" : "the hands work a lock");
                ReleaseKeys();
            }
            g_mouseMode = false;
            KeepGameCursor(false);
            g_rehover = 0;
            if (!a_up) { g_hover = {}; g_hoverTop.clear(); g_focusLooks = 0; g_focusMenu.clear(); }
            return;
        }
        // with a pad connected (QUsingGamepad, id 2268386 at 0x141672660) menus drop the cursor (0x141b19500), so the laser calls NotifyMouseState
        const auto pointed = ui::PointedMenus(stack, s.pipboyPassive, terminal::WorldMenus(s.worldMenus));
        const std::string top = pointed.empty() ? std::string{} : pointed.back();
        // menu.path entries are for the Pip-Boy's map, which the mouse drags only on a PC's platform
        std::vector<std::string> mouseElements;
        const bool mouseWhole = !top.empty() && ui::MouseMenuEntries(s.laserMouseMenus, top, mouseElements);
        const bool mouseMenu = s.laserPadMenus && (mouseWhole || ElementsShow(top, mouseElements));
        const bool padMenus = s.laserPadMenus && !mouseMenu;
        const bool mouse = s.laserPadMenus ? mouseMenu : s.laserMouseMode;
        if (mouse && !g_mouseMode) REX::INFO("panel: mouse mode on{}", mouseMenu ? " for " + top + " ([Laser] sMouseMenus)" : std::string{});
        if (!mouse && g_mouseMode) { REX::INFO("panel: mouse mode off, {} in use", top); ReleaseKeys(); }
        g_mouseMode = mouse;
        KeepGameCursor(s.laserPipboyHideCursor && g_mouseMode && g_screen.tex != nullptr);
        bool stepped = false;
        if (g_mouseMode) stepped = KeysFromControllers(a_frame, seconds);
        if (g_mouseMode && top == "LevelUpMenu" && s.laserPerkChartStickSpeed > 0) MovePerkGrid(a_frame, seconds, s);
        if (padMenus) {   // a stick pushed is the pad working the menu: the laser stands aside till it moves
            for (int h = 0; h < 2; ++h)
                if (std::abs(a_frame.hand[h].stickX) > 0.5f || std::abs(a_frame.hand[h].stickY) > 0.5f) stepped = true;
        }
        // with the pad connected, menus ignore the mouse unless the cursor allows an override (0x141b1da90, iGamepadCursorMouseOverride:Interface)
        if (!mouse && !padMenus) {
            if (auto* mc = RE::MenuCursor::GetSingleton()) mc->allowGamepadCursorOverride = true;
            if (static bool once = false; !once) {
                once = true;
                if (auto* t = RE::GetINISetting("iGamepadCursorMouseOverride:Interface")) { hands::KeepOutOfPrefs(t); t->SetInt(0); }
            }
        }
        g_laserFrom = PosOf(c.pose);
        const auto dir = ui::LaserDirection(MatOf(c.pose), s.laserPitch);
        g_hit = ui::HitPanel(g_laserFrom, dir, g_wrist ? g_wristPose : ui::SubPanel(g_pose, g_part));
        if (!g_wrist) ui::FromPart(g_part, g_hit.u, g_hit.v);   // the whole panel's u and v from here on, as the window's
        g_laserTo = math::Add(g_laserFrom, math::Scale(dir, g_hit.hit ? g_hit.distance : s.laserMissLength));
        g_laserShows = true;
        bool playSticks = false;
        if (s.laserStickSteps && !s.laserStickPlayMenus.empty())
            if (auto* game = RE::UI::GetSingleton())
                for (const auto& m : menus::Stack(game))
                    if (m && ui::NameInList(s.laserStickPlayMenus, m->menuName.c_str())) { playSticks = true; break; }
        static bool s_playSaid = false;
        if (playSticks != s_playSaid) { s_playSaid = playSticks; REX::INFO("panel: {}", playSticks ? "a menu of [Laser] sStickPlayMenus is up: the sticks keep their play roles" : "no menu of sStickPlayMenus up"); }
        g_stickHand = s.laserStickSteps && !playSticks && ui::NeedsPanel(MenusUp(), terminal::WorldMenus(s.worldMenus), true) ? hand : -1;
        float cursorU = g_hit.u, cursorV = g_hit.v;
        float su = 0, sv = 0;
        bool onScreen = false;
        if (g_screen.tex && g_hit.hit) {
            if (g_framed) {   // the picture is bowed with the frame
                std::tie(su, sv) = ui::ScreenUvOnFrame(g_frame, (g_hit.u - g_frameRect.u0) / (g_frameRect.u1 - g_frameRect.u0),
                    (g_hit.v - g_frameRect.v0) / (g_frameRect.v1 - g_frameRect.v0));
            } else {
                su = g_wrist ? g_hit.u : (g_hit.u - g_shown.u0) / (g_shown.u1 - g_shown.u0);
                sv = g_wrist ? g_hit.v : (g_hit.v - g_shown.v0) / (g_shown.v1 - g_shown.v0);
            }
            onScreen = su >= 0 && su <= 1 && sv >= 0 && sv <= 1;
            // from the part shown to the whole texture, which is what the game's screen and its movie take
            su = g_screen.crop[0] + su * (g_screen.crop[2] - g_screen.crop[0]);
            sv = g_screen.crop[1] + sv * (g_screen.crop[3] - g_screen.crop[1]);
            if (onScreen) {
                cursorU = g_screen.u0 + su * (g_screen.u1 - g_screen.u0);
                cursorV = g_screen.v0 + sv * (g_screen.v1 - g_screen.v0);
            }
        }
        const bool pulled = (c.buttons & kTrigger) != 0 && !g_padSqueeze;
        static bool s_pickPulled = false;
        if (pulled && !s_pickPulled && !g_hit.hit && !wasDown && s.laserConsolePick &&
            std::ranges::any_of(MenusUp(), [](const ui::MenuUp& a_m) { return a_m.name == "Console"; }))
            ConsolePick(g_laserFrom, dir);
        s_pickPulled = pulled;
        bool down = pulled && (g_hit.hit || wasDown);
        // a list presses its highlighted row and Scaleform rolls over only on a move: the mouse leaves, returns, then presses
        if (!down) g_rehover = 0;
        if (down && !wasDown) {
            if (g_rehover == 0 && padMenus && s.laserHoverSlop > 0 && g_hover.have && !g_hover.moving) {
                g_rehover = 3;
                if (s.laserLog) REX::INFO("panel: a press with the laser held back: the menus hear it leave and come back first");
            }
            if (g_rehover > 0 && --g_rehover > 0) down = false;
        }
        const bool rehoverOut = g_rehover == 2 && !down;
        const float pixelScale = uisize::PixelsPerWindowPixel();   // the settings are in the window's pixels
        if (s.laserLog) WatchFocus(top);
        bool heard = true;
        ui::Cursor at{};
        if (g_hit.hit || wasDown) {
            const ui::Cursor target{ std::clamp(cursorU, 0.0f, 1.0f) * a_windowW, std::clamp(cursorV, 0.0f, 1.0f) * a_windowH };
            const auto smooth = ui::SmoothCursor(g_cursor, target, s.laserSmoothing, s.laserSnapPixels * pixelScale, g_haveCursor);
            g_cursor = smooth;
            g_haveCursor = true;
            at = ui::HoldForClick(g_hold, smooth, down, s.laserClickSlop * pixelScale);
            if (top != g_hoverTop || stepped) ui::Park(g_hover, at);
            g_hoverTop = top;
            const bool wasMoving = g_hover.moving;
            heard = ui::PassHover(g_hover, at, s.laserHoverSlop * pixelScale, seconds, s.laserHoverSettle) || down || wasDown || g_rehover > 0;
            if (s.laserLog && s.laserHoverSlop > 0 && wasMoving != g_hover.moving)
                REX::INFO("panel: the laser {} at ({:.0f} {:.0f}){}", g_hover.moving ? "moves the highlight again" : "settles", at.x, at.y, stepped ? ", a stick stepped" : "");
            const bool laserOnly = g_armorLaserOnly && (onScreen || g_clickWithheld);
            // not with the keyboard up: a hovered row takes the selection, and ExamineMenu.InventorySelectionChange calls AbortTextEditing
            if (!padMenus && heard && !laserOnly && !keyboard::Up() && !(g_screen.tex && !g_screen.windowCursor)) PostCursor(static_cast<int>(at.x), static_cast<int>(at.y));
        } else {
            g_haveCursor = false;
        }
        // the movie hears the laser directly, in viewport coordinates: its viewport is only part of the texture shown whole
        if (onScreen || g_movieDown) {
            const bool buttonDown = onScreen && down;
            // held through a click: the map (MapHolder.onUpdate) takes any mouse move between press and release as a drag
            static float s_lastU = 0, s_lastV = 0;
            if (s.laserPipboyHeld && onScreen && g_haveCursor && g_screen.u1 > g_screen.u0 && g_screen.v1 > g_screen.v0 && a_windowW > 0 && a_windowH > 0) {
                su = (at.x / static_cast<float>(a_windowW) - g_screen.u0) / (g_screen.u1 - g_screen.u0);
                sv = (at.y / static_cast<float>(a_windowH) - g_screen.v0) / (g_screen.v1 - g_screen.v0);
            } else if (s.laserPipboyHeld && !g_hit.hit) {
                su = s_lastU;
                sv = s_lastV;
            }
            s_lastU = su;
            s_lastV = sv;
            if (heard || buttonDown != g_movieDown) {
                auto* uiSingleton = RE::UI::GetSingleton();
                static const RE::BSFixedString& pipName = Forever<RE::BSFixedString>("PipboyMenu");
                static const RE::BSFixedString& termName = Forever<RE::BSFixedString>("TerminalMenu");
                auto menu = menus::Get(uiSingleton, std::string_view(g_screen.menu ? g_screen.menu : "") == "TerminalMenu" ? termName : pipName);
                if (auto* movie = menu ? menu->uiMovie.get() : nullptr) {
                    Scaleform::GFx::Viewport vp;
                    movie->GetViewport(&vp);
                    const float x = rehoverOut ? -10000.0f : su * static_cast<float>(vp.bufferWidth) - static_cast<float>(vp.left);
                    const float y = rehoverOut ? -10000.0f : sv * static_cast<float>(vp.bufferHeight) - static_cast<float>(vp.top);
                    movie->NotifyMouseState(x, y, DryClick(buttonDown, "the Pip-Boy's movie") ? 1u : 0u, 0);
                    const bool pressing = buttonDown || g_movieDown;
                    g_movieDown = buttonDown;
                    if (static int s_logged = 0; s_logged < 3 || g_updates % 600 == 0 || (s.laserLog && pressing)) {
                        ++s_logged;
                        auto* mc = RE::MenuCursor::GetSingleton();
                        REX::INFO("panel: {}'s movie viewport buffer {}x{} at ({} {}) size {}x{}; mouse ({:.0f} {:.0f}) from screen u {:.3f} v {:.3f}, button {}; the window's ({:.0f} {:.0f}), the game's cursor ({} {})",
                            g_screen.menu ? g_screen.menu : "?", vp.bufferWidth, vp.bufferHeight, vp.left, vp.top, vp.width, vp.height, x, y, su, sv, buttonDown ? 1 : 0, at.x, at.y, mc ? mc->cursorPosX : -1, mc ? mc->cursorPosY : -1);
                    }
                } else {
                    g_movieDown = false;
                }
            }
        }
        // never over the Pip-Boy's screen, which hides what's behind, nor with the keyboard up: a hovered row ends name edits
        static bool s_othersHeard = false;
        const bool others = padMenus && (g_hit.hit || wasDown) && !onScreen && !g_wrist && !keyboard::Up();
        if (s_othersHeard && !others && !wasDown) {   // the laser left them: their hover goes, as a mouse leaving the window's would
            for (const auto& m : pointed) if (m != "PipboyMenu" && m != g_screen.menu) TellMovie(m, -1, -1, false);
        }
        s_othersHeard = others;
        if (padMenus && (others || (wasDown && !down))) {
            const bool onPip = g_screen.tex != nullptr;
            const float u = at.x / static_cast<float>(std::max(a_windowW, 1));
            const float v = at.y / static_cast<float>(std::max(a_windowH, 1));
            std::string said;
            if (down && !wasDown) g_padDown.clear();
            for (const auto& m : others ? pointed : std::vector<std::string>{}) {
                if (onPip && m == g_screen.menu) continue;
                const bool pressed = down && (wasDown ? std::find(g_padDown.begin(), g_padDown.end(), m) != g_padDown.end() : true);
                if (!(heard || down != wasDown)) continue;
                if (TellMovie(m, rehoverOut ? -1 : u, rehoverOut ? -1 : v, pressed) && down && !wasDown) g_padDown.push_back(m);
                said += m + ' ';
            }
            if (wasDown && !down) {   // a release goes to whatever had the press, even if it's no longer under the laser
                for (const auto& m : g_padDown) if (said.find(m) == std::string::npos) TellMovie(m, u, v, false);
                g_padDown.clear();
            }
            if (s.laserLog && !said.empty() && said != g_padSaid) {
                REX::INFO("panel: the laser points into {}at u {:.3f} v {:.3f}", said, u, v);
                g_padSaid = said;
            }
        }
        if (down != wasDown) {
            const bool withhold = !padMenus && (down ? g_armorLaserOnly && onScreen : g_clickWithheld);
            if (!padMenus && !withhold) PostMouseFlags(down ? RI_MOUSE_LEFT_BUTTON_DOWN : RI_MOUSE_LEFT_BUTTON_UP);
            if (s.laserLog && withhold) REX::INFO("panel: the {} kept from the game: the Pip-Boy's screen hears the laser alone ([Laser] bPipboyArmorLaserOnly)", down ? "press" : "release");
            g_clickWithheld = down && withhold;
            g_clickDown = down;
            REX::INFO("panel: click {} at ({:.0f} {:.0f}), panel u {:.3f} v {:.3f}{}", down ? "down" : "up", g_cursor.x, g_cursor.y, g_hit.u, g_hit.v, padMenus ? ", into the menus' movies" : "");
            // looked at twice after the release: once the click has acted, and again in case that took longer
            if (down) g_focusMenu = onScreen ? std::string(g_screen.menu) : top;
            if (!down && padMenus && !onScreen && !top.empty() && ui::NameInList(s.laserHintClickMenus, top)) PressHintUnderLaser(pointed, s.laserLog);
            else if (s.laserFocusToList && !g_focusMenu.empty()) { g_focusLooks = 2; g_focusAt = std::chrono::steady_clock::now() + std::chrono::milliseconds(250); }
        }
        if (g_focusLooks > 0 && std::chrono::steady_clock::now() >= g_focusAt) {
            FocusToList(g_focusMenu, s.laserLog);
            if (--g_focusLooks > 0) g_focusAt = std::chrono::steady_clock::now() + std::chrono::milliseconds(350);
        }
        g_clickHand = (g_hit.hit || g_clickDown || padMenus) ? hand : -1;
        if (g_updates % 600 == 0) {
            auto* mc = RE::MenuCursor::GetSingleton();
            REX::INFO("panel: laser hit {} u {:.3f} v {:.3f}; sent ({:.0f} {:.0f}); the game's cursor ({} {})", g_hit.hit, g_hit.u, g_hit.v, g_cursor.x, g_cursor.y, mc ? mc->cursorPosX : -1, mc ? mc->cursorPosY : -1);
        }
    }

    bool Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_flat, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame, bool a_clear, bool a_blend)
    {
        auto* hs = GetHeadset();
        if (!hs || !a_flat || !a_eye || !g_placed) return false;
        const auto& s = GetSettings();
        const auto& e = hs->Eye(a_eyeIndex);
        const auto headPos = PosOf(a_frame.head);
        const auto headRot = MatOf(a_frame.head);
        math::Vec3 corners[4];
        float clip[4][4];
        if (g_wrist) {
            // only the screen on the wrist: the prompts it would have on the panel are on the buttons
            ui::PanelCorners(g_wristPose, corners);
            EyeClip(corners, headPos, headRot, e, clip);
            if (g_screen.tex && !blit::DrawQuad(a_ctx, ScreenShown(a_ctx), a_eye, clip, false, a_clear, nullptr, 1.0f, false, ScreenTint())) return false;
        } else {
            const ui::PanelPose pose = ui::SubPanel(g_pose, g_part);
            if (a_blend && s.menuBackdrop > 0 && g_backdrop && (!g_screen.tex || s.pipboyFullBackdrop)) {
                if (s.menuFrame && !g_screen.tex) {
                    // just outside the panel, so nothing of the menu is covered and the laser's panel is unchanged; sizes in half-heights
                    const float outside = s.menuFrameGap + s.menuFrameBorder, scale = 1.0f + outside;
                    const float panelAspect = pose.height > 0 ? pose.width / pose.height : 1.0f;
                    const ui::PanelRect line = ui::FrameRect({ 0, 0, 1, 1 }, outside, panelAspect);
                    blit::FrameLook look;
                    look.aspect = panelAspect * (line.u1 - line.u0) / (line.v1 - line.v0);
                    look.margin = 0.03f;   // room for the smoothed edge
                    look.bulge = 0;
                    look.corner = s.menuFrameCorner / scale;
                    look.border = s.menuFrameBorder / scale;
                    look.backdrop = s.menuBackdrop;
                    std::copy_n(HudColour(), 4, look.colour);
                    EachStrip(ui::SubPanel(pose, ui::FrameRect(line, look.margin, panelAspect)), headPos, headRot, e, [&](const float (*c)[4], float u0, float u1) {
                        const float shape[4]{ u0, 0, u1 - u0, 1 };
                        return blit::DrawFrameLine(a_ctx, a_eye, c, look, shape);
                    });
                } else {
                    const float backdrop[4]{ 0, 0, 0, s.menuBackdrop };
                    EachStrip(pose, headPos, headRot, e, [&](const float (*c)[4], float, float) { return blit::DrawSolid(a_ctx, a_eye, c, backdrop); });
                }
            }
            if (g_screen.tex) {
                const ui::PanelPose screen = ui::SubPanel(g_pose, g_framed ? g_frameRect : g_shown);
                if (g_framed) {
                    blit::FrameLook look;
                    look.aspect = g_frame.aspect; look.margin = g_frame.margin; look.bulge = g_frame.bulge; look.corner = g_frame.corner;
                    look.border = g_frame.border; look.backdrop = s.pipboyScreenBackdrop;
                    look.texRect[0] = g_screen.crop[0]; look.texRect[1] = g_screen.crop[1];
                    look.texRect[2] = g_screen.crop[2] - g_screen.crop[0]; look.texRect[3] = g_screen.crop[3] - g_screen.crop[1];
                    std::copy_n(PipboyColour(), 4, look.colour);
                    auto* const shown = ScreenShown(a_ctx);
                    EachStrip(screen, headPos, headRot, e, [&](const float (*c)[4], float u0, float u1) {
                        const float shape[4]{ u0, 0, u1 - u0, 1 };
                        return blit::DrawFramed(a_ctx, shown, a_eye, c, look, ScreenTint(), shape);
                    });
                } else {
                    D3D11_TEXTURE2D_DESC sd{};
                    g_screen.tex->GetDesc(&sd);
                    const float* c = g_screen.crop;
                    const float part[4]{ c[0] * static_cast<float>(sd.Width), c[1] * static_cast<float>(sd.Height), (c[2] - c[0]) * static_cast<float>(sd.Width), (c[3] - c[1]) * static_cast<float>(sd.Height) };
                    auto* const shown = ScreenShown(a_ctx);
                    EachStrip(screen, headPos, headRot, e, [&](const float (*q)[4], float u0, float u1) {
                        const float strip[4]{ part[0] + u0 * part[2], part[1], (u1 - u0) * part[2], part[3] };
                        return blit::DrawQuad(a_ctx, shown, a_eye, q, false, false, strip, 1.0f, false, ScreenTint());
                    });
                }
            }
            if (g_paper.drawOnly) {
                const ui::PanelPose paper = ui::SubPanel(g_pose, g_paperShown);
                const float* c = g_paper.crop;
                for (ID3D11Texture2D* const t : { g_paper.tex, g_paper.over }) {
                    if (!t) continue;
                    D3D11_TEXTURE2D_DESC td{};
                    t->GetDesc(&td);
                    const float tw = static_cast<float>(td.Width), th = static_cast<float>(td.Height);
                    const float part[4]{ c[0] * tw, c[1] * th, (c[2] - c[0]) * tw, (c[3] - c[1]) * th };
                    const bool blend = t == g_paper.over;
                    // the paper's texture (Note_d.dds) is sRGB and the eyes hold encoded colour, so it's encoded back
                    const bool srgb = td.Format == DXGI_FORMAT_BC1_UNORM_SRGB || td.Format == DXGI_FORMAT_BC2_UNORM_SRGB || td.Format == DXGI_FORMAT_BC3_UNORM_SRGB ||
                                      td.Format == DXGI_FORMAT_BC7_UNORM_SRGB || td.Format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB || td.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
                    EachStrip(paper, headPos, headRot, e, [&](const float (*q)[4], float u0, float u1) {
                        const float strip[4]{ part[0] + u0 * part[2], part[1], (u1 - u0) * part[2], part[3] };
                        return blit::DrawQuad(a_ctx, t, a_eye, q, blend, false, strip, 1.0f, srgb);
                    });
                }
            }
            D3D11_TEXTURE2D_DESC fd{};
            a_flat->GetDesc(&fd);
            const float w = static_cast<float>(fd.Width), h = static_cast<float>(fd.Height);
            const float part[4]{ g_part.u0 * w, g_part.v0 * h, (g_part.u1 - g_part.u0) * w, (g_part.v1 - g_part.v0) * h };
            bool first = true;
            if (!EachStrip(pose, headPos, headRot, e, [&](const float (*q)[4], float u0, float u1) {
                    const float strip[4]{ part[0] + u0 * part[2], part[1], (u1 - u0) * part[2], part[3] };
                    const bool ok = blit::DrawQuad(a_ctx, a_flat, a_eye, q, a_blend, a_clear && first, strip);
                    first = false;
                    return ok;
                })) return false;
        }
        if (!g_laserShows) return true;
        const auto eyePos = math::Add(headPos, math::Mul(headRot, math::Vec3{ e.toHead[0][3], e.toHead[1][3], e.toHead[2][3] }));
        ui::BeamCorners(g_laserFrom, g_laserTo, eyePos, s.laserBeamWidth * 0.5f, corners);
        EyeClip(corners, headPos, headRot, e, clip);
        blit::DrawSolid(a_ctx, a_eye, clip, s.laserColor);
        if (g_hit.hit) {
            ui::PanelPose dot = g_wrist ? g_wristPose : g_pose;
            dot.centre = g_laserTo;
            dot.curve = 0;
            // scaled by distance: at the panel's size the dot would cover half the wrist's screen
            dot.width = dot.height = s.laserDotSize * std::clamp(g_hit.distance / std::max(s.panelDepth, 0.1f), 0.05f, 2.0f);
            ui::PanelCorners(dot, corners);
            EyeClip(corners, headPos, headRot, e, clip);
            blit::DrawSolid(a_ctx, a_eye, clip, s.laserColor);
        }
        return true;
    }

    const float* PowerArmorColour()
    {
        static float colour[4]{ 1.0f, 0.82f, 0.41f, 1.0f };   // the game's defaults, if a setting isn't found
        static RE::Setting* const rgb[3]{ RE::GetINISetting("fPAEffectColorR:Pipboy"), RE::GetINISetting("fPAEffectColorG:Pipboy"), RE::GetINISetting("fPAEffectColorB:Pipboy") };
        for (int i = 0; i < 3; ++i)
            if (rgb[i] && rgb[i]->GetType() == RE::Setting::SETTING_TYPE::kFloat) colour[i] = std::clamp(rgb[i]->GetFloat(), 0.0f, 1.0f);
        return colour;
    }

    bool InPowerArmorNow()
    {
        static const RE::BSFixedString& armorHud = Forever<RE::BSFixedString>("PowerArmorHUDMenu");
        auto* ui = RE::UI::GetSingleton();
        return ui && menus::IsOpen(ui, armorHud) && RE::PowerArmor::PlayerInPowerArmor();
    }

    bool InPowerArmor() { return g_inArmor; }

    void NoteMenuShows(std::string_view a_menu, const float a_part[4])
    {
        std::scoped_lock l(g_menuShowsMutex);
        g_menuShows.menu = a_menu;
        std::copy(a_part, a_part + 4, g_menuShows.part);
        g_menuShows.at = std::chrono::steady_clock::now();
    }

    const float* HudShows() { return GetSettings().powerArmorColour && InPowerArmor() ? PowerArmorColour() : HudColour(); }

    const float* HudColour()
    {
        static float colour[4]{ 18 / 255.0f, 1.0f, 21 / 255.0f, 1.0f };   // the game's defaults, if a setting isn't found
        static RE::Setting* const rgb[3]{ RE::GetINISetting("iHUDColorR:Interface"), RE::GetINISetting("iHUDColorG:Interface"), RE::GetINISetting("iHUDColorB:Interface") };
        for (int i = 0; i < 3; ++i)
            if (rgb[i] && rgb[i]->GetType() == RE::Setting::SETTING_TYPE::kInt) colour[i] = std::clamp(static_cast<float>(rgb[i]->GetInt()) / 255.0f, 0.0f, 1.0f);
        return colour;
    }

    int ClickHand() { return g_clickHand; }
    std::uint32_t HintTap()
    {
        return std::chrono::steady_clock::now().time_since_epoch().count() < g_hintUntil.load() ? g_hintBit.load() : 0u;
    }
    int StickHand() { return g_stickHand; }
    bool MouseMode() { return g_mouseMode; }
    bool Up() { return g_up; }
    std::string_view PartMenu() { return g_partMenu; }
    const float* PipboyScreenColour() { return PipboyColour(); }
    bool LaserShows() { return g_laserShows; }
    bool PicturePoint(float a_u, float a_v, math::Vec3& a_track)
    {
        if (!g_up) return false;
        a_track = ui::PanelPoint(g_wrist ? g_wristPose : ui::SubPanel(g_pose, g_part), a_u, a_v);
        return true;
    }
    std::vector<ui::MenuUp> MenusUp()
    {
        std::vector<ui::MenuUp> out;
        if (auto* ui = RE::UI::GetSingleton())
            for (const auto& m : menus::Stack(ui))
                if (m) {
                    const std::string_view name{ m->menuName.c_str() };
                    out.push_back({ name, static_cast<std::uint32_t>(m->menuFlags.underlying()), static_cast<std::int32_t>(m->inputContext.underlying()),
                        !GetSettings().inputMenus.empty() && ui::NameInList(GetSettings().inputMenus, name) });
                }
        return out;
    }

    bool HoldsPlayer() { return g_up && g_backdrop; }
}
