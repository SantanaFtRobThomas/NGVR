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
        // ---- [UI] bSmallPanelFits: what of a menu shows, from the UI thread ------------------------------------------------
        struct MenuShown
        {
            std::string menu;
            float part[4]{};
            std::chrono::steady_clock::time_point at{};
        };
        std::mutex g_menuShowsMutex;
        MenuShown  g_menuShows;

        // Read in the last half second: the UI thread notes it each frame the menu's up.
        bool MenuShows(std::string_view a_menu, float a_out[4])
        {
            std::scoped_lock l(g_menuShowsMutex);
            if (g_menuShows.menu != a_menu || std::chrono::steady_clock::now() - g_menuShows.at > std::chrono::milliseconds(500)) return false;
            std::copy(std::begin(g_menuShows.part), std::end(g_menuShows.part), a_out);
            return true;
        }

        // ---- Mouse events through the window -------------------------------------------------------------------------
        // The game takes the cursor's position from WM_MOUSEMOVE's lParam (re/text.asm 0x140c3aa16 -> 0x141675590, the mouse
        // device's +0x7c/+0x80) and the buttons and wheel from WM_INPUT by GetRawInputData (0x140c3a945 -> 0x1416754d0, which
        // reads usButtonFlags at +0x1c: 1 left down, 2 left up, 0x400 wheel; usButtonData at +0x1e). A posted WM_INPUT
        // carrying a handle of ours, answered by the hooked import, reaches the game exactly as a real mouse does.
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
            if (DryPresses()) {   // [Debug] fDryPressesAfterSeconds: logged, not sent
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

        // The keyboard device takes the virtual key and the break flag (re/text.asm 0x141675140: VKey at +0x1e, Flags at +0x1a).
        void PostKey(int a_vk, bool a_down)
        {
            HWND hwnd = GameWindow();
            if (!hwnd || a_vk == 0) return;
            if (DryPresses()) {   // [Debug] fDryPressesAfterSeconds: logged, not sent
                REX::INFO("panel: dry: key {:#x} {}", a_vk, a_down ? "down" : "up");
                return;
            }
            FakeEvent e{};
            e.keyboard = true;
            e.key.VKey = static_cast<USHORT>(a_vk);
            e.key.MakeCode = static_cast<USHORT>(MapVirtualKeyW(static_cast<UINT>(a_vk), MAPVK_VK_TO_VSC));
            e.key.Flags = a_down ? RI_KEY_MAKE : RI_KEY_BREAK;
            // Without this flag the game takes these keys for the number pad's: 0x141675140 switches on it for virtual keys 0x0C to 0x2E.
            if (a_vk >= VK_PRIOR && a_vk <= VK_DOWN || a_vk == VK_INSERT || a_vk == VK_DELETE) e.key.Flags |= RI_KEY_E0;
            e.key.Message = a_down ? WM_KEYDOWN : WM_KEYUP;
            { std::scoped_lock l(g_queueMutex); g_queue.push_back(e); }
            PostMessageW(hwnd, WM_INPUT, RIM_INPUT, reinterpret_cast<LPARAM>(kFakeRawInput));
        }

        void PostCursor(int a_x, int a_y)
        {
            if (HWND hwnd = GameWindow()) PostMessageW(hwnd, WM_MOUSEMOVE, uisize::kCursorInUiPixels, MAKELPARAM(a_x, a_y));
        }

        // ---- State --------------------------------------------------------------------------------------------------
        ui::PanelPose  g_pose;
        ui::PanelPose  g_wristPose;
        Screen         g_screen;                   // where the game has the Pip-Boy's screen in its window
        Screen         g_paper;                    // [Book] bNoteOnUi: a note, only drawn (Screen::drawOnly)
        ui::PanelRect  g_paperShown{};             // where on the panel
        ui::PanelRect  g_shown;                    // where it's drawn on the panel
        ui::PanelRect  g_part;                     // the part of the panel on show: all of it but for [UI] bConsoleSmallPanel's console
        std::string    g_partMenu;                 // the menu [UI] sSmallPanelMenus gave that part for (empty: none)
        bool           g_framed = false;           // projected in FO4VR's frame ([Pipboy] bFrame)
        ui::Frame      g_frame;
        ui::PanelRect  g_frameRect;                // the frame's quad on the panel: g_shown with the frame's margin round it
        bool           g_wrist = false;
        float          g_wristGrow = 0;   // [Pipboy] fWristGrow: how grown the wrist's screen is, 0 to 1
        bool           g_movieDown = false;
        bool           g_up = false, g_placed = false;
        ui::PanelHit   g_hit;
        math::Vec3     g_laserFrom, g_laserTo;
        bool           g_laserShows = false;
        ui::Cursor     g_cursor;
        bool           g_haveCursor = false;
        ui::ClickHold  g_hold;
        bool           g_clickDown = false;
        bool           g_padSqueeze = false;   // [Input] sTriggerPadMenus: the laser hand's trigger was pulled there, and isn't let go yet
        std::atomic<int> g_clickHand{ -1 };
        std::atomic<int> g_stickHand{ -1 };   // [Laser] bHandStickSteps
        std::atomic<bool> g_mouseMode{ false };
        std::atomic<bool> g_inArmor{ false };   // [UI] bPowerArmorColour: InPowerArmorNow, as the UI thread last read it
        std::atomic<bool> g_armorLaserOnly{ false };   // [Laser] bPipboyArmorLaserOnly: on, and InPowerArmorNow, as the UI thread last read it
        bool              g_clickWithheld = false;   // bPipboyArmorLaserOnly kept the press now down from the game, so its release goes too
        std::uint64_t  g_updates = 0;
        // The Pip-Boy's screen with mipmaps, made once a frame for both eyes: at [Pipboy] fScreenScale=2 it's drawn at about half its size.
        blit::MipCopy  g_screenMips;
        std::uint64_t  g_screenMipsAt = ~0ull;

        // The Pip-Boy screen's colour. With the game's effect off ([Pipboy] bScreenEffects=0) its picture is grey: the effect is also what
        // colours it. So the panel gives it the Pip-Boy colour from the game's Display settings itself. Null: as it is.
        const float* PipboyColour()
        {
            if (GetSettings().powerArmorColour && InPowerArmor()) return PowerArmorColour();
            static float colour[4]{ 0.08f, 1.0f, 0.09f, 1.0f };   // the game's defaults, if a setting isn't found
            static RE::Setting* const rgb[3]{ RE::GetINISetting("fPipboyEffectColorR:Pipboy"), RE::GetINISetting("fPipboyEffectColorG:Pipboy"),
                RE::GetINISetting("fPipboyEffectColorB:Pipboy") };
            for (int i = 0; i < 3; ++i) if (rgb[i]) colour[i] = std::clamp(rgb[i]->GetFloat(), 0.0f, 1.0f);
            return colour;
        }
        // On the UI thread, once a frame while either setting is on.
        void LookOnUiThread()
        {
            const auto& s = GetSettings();
            g_inArmor = s.powerArmorColour && InPowerArmorNow();
            g_armorLaserOnly = s.laserPipboyArmorLaserOnly && InPowerArmorNow();
            // [UI] sCloseMenus: a listed menu hidden through the UI message queue as it opens, once each time it's on the stack.
            static std::set<std::string> s_closing;
            auto* game = RE::UI::GetSingleton();
            if (!game) return;
            std::set<std::string> up;
            for (const auto& m : menus::Stack(game)) {
                if (!m) continue;
                const std::string name(m->menuName.c_str());
                if (!ui::NameInList(s.closeMenus, name)) continue;
                up.insert(name);
                if (s_closing.insert(name).second) {
                    const bool queued = QueueMenuMessage(name.c_str(), static_cast<int>(RE::UI_MESSAGE_TYPE::kHide));
                    REX::INFO("panel: '{}' opened: closed ([UI] sCloseMenus){}", name, queued ? "" : ", but there's no message queue");
                }
            }
            std::erase_if(s_closing, [&](const std::string& a_name) { return !up.contains(a_name); });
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
        // Each control's button, in Settings::map's order: in the mouse mode it sends the key its route has (input::Route: [Laser]'s keys,
        // or with [Input] bMenuLayout the game's own key for the job).
        constexpr std::uint32_t kControlBit[12]{ kTrigger, kTrigger, kGrip, kGrip, kA, kB, kA, kB, kStickClick, kStickClick, kMenu, kMenu };
        int            g_keyDown[12]{};           // the key each control's press sent down, till it's let go
        std::uint32_t  g_lastButtons[2]{};
        bool           g_haveButtons = false;
        struct Tap { int vk; std::chrono::steady_clock::time_point until; };
        std::vector<Tap> g_taps;                   // keys down for a moment: the game polls, and a press and release together are nothing
        ui::StickStep  g_stepX, g_stepY, g_stepWheel;
        std::chrono::steady_clock::time_point g_lastUpdate{};
        std::string    g_lastMenus;
        bool           g_backdrop = true;
        // [Laser] fHoverSlopPixels: whether the menus hear the laser this frame (UiLogic.h PassHover).
        ui::HoverGate  g_hover;
        std::string    g_hoverTop;                 // the menu in use when the gate last looked: a new one keeps its own choice
        // [Laser] bPadAndLaser: the menus a click's press went to, which hear its release.
        std::vector<std::string> g_padDown;
        std::string    g_padSaid;                  // what bLog last said about the menus the laser tells
        // A press the menus hold back for a frame or two while the movie's mouse leaves and comes back (see the laser's down below).
        int            g_rehover = 0;
        // [Laser] bFocusToList: the menu a click was released in, and when to look at its focus.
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

        // The main menu's "Press any button to start" is waiting. MainMenu's OnButtonEvent (its BSInputEventUser at +0x10, 0x141070d80):
        // while BSSteamSystemUtility (getter 0x1411c3f70) hasn't engaged a player (its +0x110 clear) and the splash is up (MainMenu
        // +0x29b), the release of any button event, from any device, engages the player and takes the splash away. With the pad and
        // laser the laser's clicks go into the movies, not the game's input, and the game may hold the pad unplugged: only a key worked
        // (the play test of 2026-11-20).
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

        // [Input] bSplashAnyButton: while the splash waits, a press of any control is Shift held, its release Shift let go: a key the
        // main menu's script and its keys leave alone (MainMenu.swf's onKeyUp takes only Enter), so it does nothing but end the splash.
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

        // Returns whether a stick stepped or scrolled: the laser's hover then stands aside till it moves.
        bool KeysFromControllers(const Frame& a_frame, float a_seconds)
        {
            bool stepped = false;
            const auto& s = GetSettings();
            input::NoteMenuPresses(a_frame);   // the game doesn't poll the pad in this mode
            const route::Uses keys = input::MouseRoute();
            for (int i = 0; i < 12; ++i) {
                const int hand = s.controlHand[i];   // the hand that control is on now ([Input] bRightASwaps and the rest)
                const bool now = (a_frame.hand[hand].buttons & kControlBit[i]) != 0;
                const bool was = (g_lastButtons[hand] & kControlBit[i]) != 0;
                // Only a press made in this mode counts: the one that opened the menu is still held when it arrives. The key that went down
                // is the one let go, whatever the route says by then.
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
            const auto l = input::MenuStickWith(a_frame, input::StickRole::Move);   // the moving stick steps, the turning one scrolls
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

        // [Laser] fPerkChartStickSpeed: in the perk chart, the moving stick moves its grid. The chart's script (PerkGrid) takes the arrow
        // keys only off a PC's platform, and the mouse mode is a PC's; there it scrolls only with the mouse at its edges or dragged with
        // the right button (onUpdate, onKeyDown). So the stick, sending arrows, did nothing (the user's play test, 18 Nov, item 6). Its
        // public MoveGrid(dx, dy, tween) moves the grid by pixels, kept to its bounds, as the pad's stick and the drag do.
        std::atomic<float> g_gridDx{ 0 }, g_gridDy{ 0 };
        void MovePerkGrid(const Frame& a_frame, float a_seconds, const Settings& a_s)
        {
            const auto l = input::MenuStickWith(a_frame, input::StickRole::Move);
            const auto past = [&](float v) { return std::abs(v) <= a_s.stickDeadzone ? 0.0f : v; };
            const float x = past(l.x), y = past(l.y);
            if (x == 0 && y == 0) return;
            // Pushed right shows what's to the right, so the grid moves left; pushed down shows the lower ranks, so it moves up.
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

        // [Laser] bPadAndLaser: the menus the laser points into, top first: the one in use (the top one that isn't only decoration,
        // [Pipboy] sPassiveMenus) and the decorations above it, such as ButtonBarMenu's clickable hints. Not the HUD.
        std::vector<std::string> PointedMenus(const std::vector<std::string>& a_stack, std::string_view a_passive)
        {
            std::vector<std::string> out;
            for (auto it = a_stack.rbegin(); it != a_stack.rend(); ++it) {
                if (*it == "HUDMenu" || *it == "CursorMenu") continue;
                out.push_back(*it);
                if (!ui::NameInList(a_passive, *it)) break;
            }
            return out;
        }

        // Whether the element at a_path under a_at shows, it and each step to it visible and not see-through. A step "*" is any child of the
        // one before (getChildAt): the Pip-Boy's page is an instance the movie names itself (pdg2: Menu_mc.instance105, a Pipboy_MapPage).
        // On the UI thread.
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

        // [Laser] sMouseMenus' menu.path entries: whether one of a_elements shows in a_menu's movie, as last looked at on the UI thread, a
        // frame or two ago. False until the first look at this menu and these elements has come back. One look in flight at a time.
        bool ElementsShow(const std::string& a_menu, const std::vector<std::string>& a_elements)
        {
            static std::atomic<bool> s_asked{ false };
            static std::mutex        s_lock;
            static std::string       s_for;         // the menu and elements s_shows is for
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

        // [Laser] bLog: what has the keyboard's focus in the menu in use (its stage.focus, as names up the display list), logged as it
        // changes. Read on the UI thread, one look in flight at a time.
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
                    root.GetMember("stage", &stage) && stage.IsObject() && stage.GetMember("focus", &focus) && focus.IsObject()) {
                    path.clear();
                    GV at = focus;
                    for (int i = 0; i < 8 && at.IsObject(); ++i) {
                        GV name, parent;
                        at.GetMember("name", &name);
                        path = (name.IsString() ? std::string(name.GetString()) : std::string("?")) + (path.empty() ? "" : "." + path);
                        if (!at.GetMember("parent", &parent)) break;
                        at = parent;
                    }
                }
                const std::string said = a_menu + ": " + path;
                if (said != s_said) { REX::INFO("panel: the keyboard's focus in {}", said); s_said = said; }
                s_asked = false;
            });
        }

        // [Laser] bFocusToList: after a click, whether the menu's keyboard focus is somewhere the stick can use, and if not, a list on
        // show gets it. Scaleform gives a click's focus to what's under it if that can take focus, and a sub-tab's label on the Pip-Boy
        // can. The page the click brings up doesn't take it back, as the stick's change of page does: STATUS to SPECIAL by a click left
        // it on Header_mc.TabHeader_mc.AlphaHolder.RightOne.textField_tf, and the stick's up and down did nothing (lz9).
        // Stranded is no focus, or focus on something off the stage, hidden, or a label (a TextField that isn't for typing). The list
        // that gets it is the shown one under the movie's mouse, else the first shown in the display list's order; a list is what has
        // entryList and selectedIndex, as BSScrollingList does. Run on the UI thread.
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
                const auto pathOf = [](const GV& a) {
                    std::string path;
                    GV at = a;
                    for (int i = 0; i < 8 && at.IsObject(); ++i) {
                        GV name, parent;
                        at.GetMember("name", &name);
                        path = (name.IsString() ? std::string(name.GetString()) : std::string("?")) + (path.empty() ? "" : "." + path);
                        if (!at.GetMember("parent", &parent)) break;
                        at = parent;
                    }
                    return path;
                };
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
                const std::string was = focus.IsObject() ? pathOf(focus) : "none";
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
                    for (const auto& l : lists) all += (all.empty() ? "" : ", ") + pathOf(l);
                    REX::INFO("panel: after the click the keyboard's focus in {} was {} ({}); {}; lists on show: {}", a_menu, was, why,
                        pick ? "given to " + pathOf(*pick) : std::string("none to give it to"), all.empty() ? "none" : all);
                }
            });
        }

        // Tells a menu's movie where the laser is, u and v across the part of the window (or the Pip-Boy's screen) its buffer covers, in
        // the viewport's own coordinates (see the Pip-Boy's below), and whether the trigger is down. Scaleform raises the movie's own
        // mouse events from that. False if the menu isn't open.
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

        // [Laser] sHintClickMenus: the pad's button a clicked hint names, held for 0.12 s from when the UI thread found it (HintTap). The
        // game's own code for those hints does nothing on a click: Book.swf's BookMenu.onTakeButton and onBackButton are empty, and the
        // game takes the book on the pad's A (the user's play test of 2026-11-22c, 2101: "Pressing RT on the (A) TAKE option does nothing,
        // but pressing A does take it").
        std::atomic<std::uint32_t> g_hintBit{ 0 };
        std::atomic<std::int64_t>  g_hintUntil{ 0 };   // steady_clock ticks

        // A hint's button as its BSButtonHint.ControllerButton names it (Book.swf's NameToTextMap), as Headset.h's pad bits with the
        // triggers as 0x10000 (LT) and 0x20000 (RT); 0 for one the pad has no single button for (a d-pad pair, the sticks).
        std::uint32_t HintPadBit(std::string_view a_name)
        {
            static constexpr std::pair<std::string_view, std::uint32_t> kNames[] = {
                { "A", 0x1000 }, { "B", 0x2000 }, { "X", 0x4000 }, { "Y", 0x8000 }, { "L1", 0x0100 }, { "R1", 0x0200 }, { "L2", 0x10000 },
                { "R2", 0x20000 }, { "L2_Alt", 0x10000 }, { "R2_Alt", 0x20000 }, { "L3", 0x0040 }, { "R3", 0x0080 }, { "Start", 0x0010 },
                { "Select", 0x0020 },
            };
            // The button bar's hints have the bare name: its TAKE was "A" (bkt1).
            for (const std::string_view pre : { "Xenon_", "PSN_", "" }) {
                if (!a_name.starts_with(pre)) continue;
                const auto rest = a_name.substr(pre.size());
                for (const auto& [name, bit] : kNames) if (rest == name) return bit;
            }
            return 0;
        }

        // On the UI thread after a click let go: the hint the mouse is over in a_menus' movies (BSButtonHint.bMouseOver, which its own
        // rollover sets from the laser's point, TellMovie) holds its button (g_hintBit). A hint hidden or greyed out presses nothing.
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
                    // The hints: whatever has a ControllerButton and a bMouseOver, under the root, depth-first.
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
                    // For the log of a click on no hint: the movie's mouse and each hint's box in its stage, to aim a test's laser by (zbk16).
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

        // [Laser] bPipboyHideCursor: the game's cursor, CursorMenu, is drawn into the Pip-Boy's screen (its renderer is PipboyMenu's)
        // at the window's cursor taken as the screen's pixels, and that cursor is kept to the flat game's screen rect, so the arrow
        // sits in the screen's top left whatever the laser does: (451 445) put it at (453 446) of 1752x1400 (pmk0). Telling its movie
        // the laser's point didn't move it (pmcc1, the arrow where it was). a_hide while the Pip-Boy is up in the mouse mode: its
        // movie's root hidden on the UI thread, again every quarter second as the menu comes and goes with the mouse mode. After,
        // shown again, every quarter second till it's done, so a cursor the console or the perk chart brings up isn't left hidden.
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
                // Not up: nothing's hidden, and the menu the game makes next starts out shown.
                const bool was = g_cursorHidden.exchange(a_hide && done);
                if (changed || was != (a_hide && done))
                    REX::INFO("panel: the game's cursor {} ([Laser] bPipboyHideCursor)", a_hide ? (done ? "hidden on the Pip-Boy's screen" : "to be hidden, not up yet") : (done ? "shown again" : "not up, nothing to show"));
            });
        }


        // [Laser] bConsolePick: the laser's line, a_from and a_along in tracking space, into the world, and the first thing on it within
        // fConsolePickUnits as the console's selected reference. The ray goes as projectiles do (layer 6), which hit bodies; the player
        // is passed over (Rays.h). The console runs prid from the game's task queue.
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
        // [UI] fVideoPanelWidth: a video plays (PlayBinkMenu, the intro and the ending) and has its own width for the panel.
        bool VideoWidthNow(const Settings& a_s)
        {
            if (a_s.videoPanelWidth <= 0) return false;
            static const RE::BSFixedString& s_bink = Forever<RE::BSFixedString>("PlayBinkMenu");
            return menus::IsOpen(RE::UI::GetSingleton(), s_bink);
        }
        // The panel's width now, in metres: fPanelWidth, or fVideoPanelWidth while a video plays.
        float WidthOf(const Settings& a_s, bool a_video) { return a_video ? a_s.videoPanelWidth : a_s.panelWidth; }

        // [UI] fPanelCurve as the panel's arc: its width over the radius, fPanelDepth over the share.
        float CurveOf(const Settings& a_s, float a_width)
        {
            if (a_s.panelCurve <= 0) return 0;
            return std::min(a_width * a_s.panelCurve / std::max(a_s.panelDepth, 0.1f), math::Rad(300.0f));
        }

        // Each strip of a_pose, one if it's flat, as clip corners for this eye with its share of the panel's u.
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
        // No name in CommonLibF4; Address Library 2284783, 0x141a83bc0 in 1.11.240. The UI calls it as a menu with kUsesBlurredBackground
        // (1 << 22) goes on and off the stack (re/text.asm 0x141a81278 and 0x141a80b0a, each after testing that flag), and it sends the
        // event UIBlurManager listens for (the only sink on that source). A return as its first instruction leaves the world sharp.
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
        // [UI] bNoTestCard. The loading screen's two models (Interface/Objects/LoadScreen/LoadScreen02.nif, and
        // LoadScreenTranslucent.nif, whose texture LoadScreen/Overlay01_d holds the test card: a grid with registration marks in its
        // alpha) are kept by one object (0x143273960, built at 0x14099a250). Its show (0x14099a3f0: this, over the world, force)
        // culls one model and shows the other, and turns on the 3D renderer that draws them as a flat screen does: over the whole
        // picture. PauseMenu's constructor (0x140ad0aa0) shows it over the world; its ProcessMessage (0x140ad1c60) hides it
        // (0x14099a470). In the headset that put the grid over both eyes, locked to the head, while paused (the play test of
        // 2026-11-20, F10 13:08: "a grid texture locked to the headset"; the user: "It's the test card"). The main menu's own calls
        // (its constructor's, and the opaque one with no world behind, 0x141066268) are left as they are.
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
        // A look on the UI thread once a frame, one in flight at a time: [UI] bPowerArmorColour's power armor, [UI] sCloseMenus' menus.
        if (s.powerArmorColour || !s.closeMenus.empty() || s.laserPipboyArmorLaserOnly) {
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
        // [UI] fVideoPanelWidth: a video starting or ending with the panel up places it afresh at its width, where you're looking.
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
                // [Laser] bLog: how each draws: its flags, its custom renderer (Interface3D's, if it has one) and its movie's visibility.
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

        // A menu the panel leaves alone because it takes no input ([UI] bPanelOnlyForInput), once a name: where it went.
        if (s.panelOnlyForInput && g_updates % 30 == 0) {
            static std::set<std::string> s_said;
            for (const auto& m : MenusUp()) {
                if (m.name.empty() || ui::NameInList(s.worldMenus, m.name) || ui::MenuNeedsPanel(m, s.worldMenus, true)) continue;
                if (s_said.emplace(m.name).second) REX::INFO("panel: '{}' (flags {:#x}, input context {:#x}) takes no input, so it stays on the overlay with the HUD", m.name, m.flags, m.context);
            }
        }
        // The Pip-Boy: its screen on the panel, or on the wrist with the laser reading from it. Only while it's the menu in use:
        // with the pause menu over it, say, that menu has the panel and the laser.
        g_screen = a_screen ? *a_screen : Screen{};
        g_paper = {};
        if (g_screen.drawOnly) std::swap(g_paper, g_screen);
        std::vector<std::string> stack;
        if (!a_up) g_paper = {};
        if (a_up) {
            if (auto* ui = RE::UI::GetSingleton()) { for (const auto& m : menus::Stack(ui)) { if (m) stack.emplace_back(m->menuName.c_str()); } }
            if (g_screen.tex && !ui::OnTopOfStack(stack, g_screen.menu, s.pipboyPassive)) g_screen = {};
            if (g_paper.drawOnly && !ui::OnTopOfStack(stack, g_paper.menu, s.pipboyPassive)) g_paper = {};
            // [Book] bNoteOnUi: the note where the projected Pip-Boy's screen goes ([Pipboy] fProjectedTop, fProjectedHeight), its own shape.
            if (g_paper.drawOnly) g_paperShown = ui::CentredRect(s.pipboyTop, s.pipboyHeight, g_paper.aspect > 0 ? g_paper.aspect : 0.7f, a_aspect);
            // A backdrop if anything's up that doesn't have to keep the world in view. [Looks] bThirdPerson: your character's in front
            // of you in the Looks menu, not behind a dark panel (lkt1).
            // [Book] bWorld: the book's in the world behind the panel, which keeps only its buttons: no backdrop over it (zbk1: the book
            // greyed under it).
            g_backdrop = ui::NeedsPanel(MenusUp(), terminal::WorldMenus(s.worldMenus) + "," + s.noBackdropMenus + (LooksHeld() ? ",LooksMenu" : "") +
                (book::WorldShown() || g_paper.drawOnly ? ",BookMenu" : ""), s.panelOnlyForInput);
        }
        // [UI] bConsoleSmallPanel: with only the console needing the panel, the panel is the console's part alone (sConsoleRegion,
        // which bConsoleFromScreen brings over the menus' layer), where it is on the whole panel; the world shows round it.
        {
            ui::PanelRect part{};
            const float* f = s.consoleRegion;
            std::string which;
            if (a_up && s.consoleSmallPanel && s.consoleFromScreen && !g_screen.tex && f[2] > 0 && f[3] > 0 &&
                ui::OnlyConsoleNeedsPanel(MenusUp(), s.worldMenus, s.panelOnlyForInput)) {
                part = { f[0], f[1], std::min(1.0f, f[0] + f[2]), std::min(1.0f, f[1] + f[3]) };
                which = "the console's part alone ([UI] bConsoleSmallPanel)";
            }
            // [UI] sSmallPanelMenus: the same for other menus, each with its part of the screen. bSmallPanelFits: grown to hold what of
            // the menu shows as last read, with fSmallPanelFitMargin round it.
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
        // The Pip-Boy blurs the world by an image-space modifier of its own, not the menu blur: triggered by name as it opens and when its
        // shader comes back (re/text.asm 0x140b519b0 and 0x140b5209d, with the string the static initialiser at 0x140131210 gives
        // the global at 0x1432901b8). Stopped as long as it's open.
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
            // [Pipboy] sPowerArmorCrop: the part of the texture shown, with its own shape; where the game has the screen, that part of it.
            const float* crop = g_screen.crop;
            const float screenAspect = td.Height ? static_cast<float>(td.Width) * (crop[2] - crop[0]) / (static_cast<float>(td.Height) * (crop[3] - crop[1])) : 1.25f;
            const float su0 = g_screen.u1 - g_screen.u0, sv0 = g_screen.v1 - g_screen.v0;
            g_shown = s.pipboyLayout == "game" && g_screen.windowCursor ? ui::PanelRect{ g_screen.u0 + crop[0] * su0, g_screen.v0 + crop[1] * sv0, g_screen.u0 + crop[2] * su0, g_screen.v0 + crop[3] * sv0 }
                                               : ui::CentredRect(s.pipboyTop, s.pipboyHeight, screenAspect, a_aspect);
            const auto& wristHand = a_frame.hand[s.pipboyHandAt];
            if (s.pipboyMode == "wrist" && g_screen.windowCursor && wristHand.tracked && wristHand.pose.valid) {   // the terminal's is always projected
                // On the other wrist than its offsets were given for ([Pipboy] bHandSwaps, left-handed): mirrored there.
                hands::Mount3 on{ { s.pipboyOffset[0], s.pipboyOffset[1], s.pipboyOffset[2] }, s.pipboyTurn[0], s.pipboyTurn[1], s.pipboyTurn[2] };
                if (s.pipboyMirrored) on = hands::MirrorMount(on);
                g_wristPose = ui::WristPanel(PosOf(wristHand.pose), MatOf(wristHand.pose), on.offset, on.pitch, on.yaw, on.roll, s.pipboyWidth, screenAspect);
                g_wrist = true;
                // [Pipboy] fWristGrow: bigger as it's brought into view, eased over fWristGrowSeconds.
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

        // The left grip puts the panel where you're looking.
        if (a_up && g_placed && headValid && s.laserGripReplaces) {
            static bool s_gripWas = false;
            // The left grip's, wherever [Input] bLeftGripSwaps has it; not a press [Input] bMenuLayout gives a menu (sMenuLeftGrip=None keeps it).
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

        // The laser.
        const bool wasDown = g_clickDown;
        g_laserShows = false;
        // Before any return: its Shift goes up as the controls are let go, whether the panel is up or the hand tracked then or not.
        SplashKey(a_frame);
        const int hand = s.laserHandAt;
        const auto& c = a_frame.hand[hand];
        // The quick menu's wheel over the panel ([Quick] bFavouriteWheel) has the laser: none here meanwhile, nor under NGVR's keyboard
        // ([Input] bOwnKeyboard). Nor while the hands work a lock ([Lockpick] bVR): its trigger turns the lock. Nor over a video or the
        // credits ([Input] sTriggerPadMenus): either trigger is their button, and nothing there is pointed at.
        const bool triggerPad = input::TriggerPadMenuButton() != 0;
        // A squeeze that was such a menu's isn't a click once the laser comes back: the credits close on the press, and the main menu's
        // Credits, still under the laser, would have been clicked as the squeeze went on (bkH0: a container's row was). The trigger clicks
        // again once it's let go. Seen here or by the pad's route, which takes the press while the menu is still up: here the credits were
        // gone 0.02 s after it, before the panel saw the pull.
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
                // Why, as the perk chart's mouse mode went off and on every second or so in the user's 18 Nov log (item 6).
                REX::INFO("panel: mouse mode off: {}", !s.laserEnabled ? "the laser's off" : !a_up ? "the panel's down" : !g_placed ? "the panel isn't placed" :
                    !c.tracked || !c.pose.valid ? "the laser's hand isn't tracked" : menu::QuickOpen() ? "the quick wheel's open" :
                    triggerPad ? "the triggers are the menu's ([Input] sTriggerPadMenus)" : "the hands work a lock");
                ReleaseKeys();
            }
            g_mouseMode = false;
            KeepGameCursor(false);
            g_rehover = 0;
            if (!a_up) { g_hover = {}; g_hoverTop.clear(); g_focusLooks = 0; g_focusMenu.clear(); }
            return;
        }
        // [Laser] bPadAndLaser: the pad stays connected, as the flat game's is with a controller plugged in, and the laser goes to the
        // menus' movies itself. The flat game has one input at a time: "using the gamepad" is only whether it's connected
        // (BSInputDeviceManager::QUsingGamepad, CommonLibF4 2268386, 0x141672660: the gamepad device's vfunc 3), and a menu that
        // switches its cursor with it drops kUsesCursor and hides the cursor while it is (0x141b19500, which also tells the movie
        // SetPlatform). MenuCursor ignores the mouse then, unless the menu allows an override (0x141b1da90). So with a pad the
        // game's menus never hear a mouse; NotifyMouseState reaches the movie underneath all that, as the Pip-Boy's always has.
        // [Laser] sMouseMenus: a menu that takes the mouse only on a PC's platform gets the mouse mode instead, while it's the one in
        // use. The perk chart's script picks its input by uiPlatform (onVBMouseOver, onLeftStickInput): with the pad connected
        // the laser's hover and click did nothing there (lz19), in the mouse mode they chose a perk (lz20).
        const auto pointed = PointedMenus(stack, s.pipboyPassive);
        const std::string top = pointed.empty() ? std::string{} : pointed.back();
        // A menu.path entry puts it in the mouse mode only while that element shows: the Pip-Boy's map, dragged by the mouse only on a PC's
        // platform (pdg0: with the pad connected the laser's drag didn't move it, and its release placed a marker; pdg1, the mouse mode: it moved).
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
        // Without the mouse mode the pad stays connected, and the game ignores the mouse in menus unless the cursor allows an override,
        // and then only moves over a threshold (re/text.asm 0x141b1da90; iGamepadCursorMouseOverride:Interface, 1 by default).
        // The cursor moves then, but most menus don't respond to it.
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
        // [Laser] bHandStickSteps: a menu that takes input is up (its flags), not one the panel shows only because it isn't a world menu.
        // [Laser] sStickPlayMenus: not while one of those is up, where the sticks keep their play roles (a conversation, which you walk in).
        bool playSticks = false;
        if (s.laserStickSteps && !s.laserStickPlayMenus.empty())
            if (auto* game = RE::UI::GetSingleton())
                for (const auto& m : menus::Stack(game))
                    if (m && ui::NameInList(s.laserStickPlayMenus, m->menuName.c_str())) { playSticks = true; break; }
        static bool s_playSaid = false;
        if (playSticks != s_playSaid) { s_playSaid = playSticks; REX::INFO("panel: {}", playSticks ? "a menu of [Laser] sStickPlayMenus is up: the sticks keep their play roles" : "no menu of sStickPlayMenus up"); }
        g_stickHand = s.laserStickSteps && !playSticks && ui::NeedsPanel(MenusUp(), terminal::WorldMenus(s.worldMenus), true) ? hand : -1;
        // Where the window's cursor goes: under the laser, except that on the Pip-Boy's screen it goes where the game has that screen.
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
            // [Pipboy] sPowerArmorCrop: from the part shown to the whole texture, which is what the game's screen and its movie take.
            su = g_screen.crop[0] + su * (g_screen.crop[2] - g_screen.crop[0]);
            sv = g_screen.crop[1] + sv * (g_screen.crop[3] - g_screen.crop[1]);
            if (onScreen) {
                cursorU = g_screen.u0 + su * (g_screen.u1 - g_screen.u0);
                cursorV = g_screen.v0 + sv * (g_screen.v1 - g_screen.v0);
            }
        }
        const bool pulled = (c.buttons & kTrigger) != 0 && !g_padSqueeze;   // not a squeeze begun over a video or the credits, above
        // [Laser] bConsolePick: a pull off the console's panel picks what the laser points at, as a PC's click in the world does.
        static bool s_pickPulled = false;
        if (pulled && !s_pickPulled && !g_hit.hit && !wasDown && s.laserConsolePick &&
            std::ranges::any_of(MenusUp(), [](const ui::MenuUp& a_m) { return a_m.name == "Console"; }))
            ConsolePick(g_laserFrom, dir);
        s_pickPulled = pulled;
        bool down = pulled && (g_hit.hit || wasDown);
        // [Laser] fHoverSlopPixels with bPadAndLaser: a press while the gate holds the laser back. The movie's mouse is still where it
        // last heard it, over a row the stick may since have moved the highlight from, and Scaleform raises a rollover only when the
        // mouse moves onto something: pressed there, a list presses its highlighted row, not the one under the laser (lz7: a click on
        // Endurance with Charisma highlighted left Charisma). So the movies hear the mouse leave, then come back, a frame each, and
        // the press on the third: the row under the laser takes the highlight first, as a PC's mouse moving onto it would.
        if (!down) g_rehover = 0;   // let go, or off the panel, before the press got there
        if (down && !wasDown) {
            if (g_rehover == 0 && padMenus && s.laserHoverSlop > 0 && g_hover.have && !g_hover.moving) {
                g_rehover = 3;
                if (s.laserLog) REX::INFO("panel: a press with the laser held back: the menus hear it leave and come back first");
            }
            if (g_rehover > 0 && --g_rehover > 0) down = false;
        }
        const bool rehoverOut = g_rehover == 2 && !down;
        // [Laser] fHoverSlopPixels: whether the menus hear the laser this frame. A menu that comes up, or a stick's step, settles it
        // where it is; a click is always heard, press to release.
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
            // [Laser] bPipboyArmorLaserOnly: not over the armor's Pip-Boy screen, nor through a press that began there.
            const bool laserOnly = g_armorLaserOnly && (onScreen || g_clickWithheld);
            // [Input] bKeyboard: not while the keyboard is up; a row the laser passes over would take the selection, and the bench's
            // selection changing ends its name edit (ExamineMenu.InventorySelectionChange calls AbortTextEditing).
            // [Terminal] bProjected: the terminal's movie hears the laser itself; the window's cursor isn't where the game has its screen.
            if (!padMenus && heard && !laserOnly && !keyboard::Up() && !(g_screen.tex && !g_screen.windowCursor)) PostCursor(static_cast<int>(at.x), static_cast<int>(at.y));
        } else {
            g_haveCursor = false;
        }
        // The Pip-Boy's movie doesn't take the window's cursor when the camera isn't where the game's 3D screen expects it: it hears from
        // the laser directly. Scaleform takes these as the mouse's state and raises the movie's own mouse events from them. The movie
        // takes them in its viewport's coordinates, and the viewport is a part of the texture we're showing whole: a sweep along a
        // row of the SPECIAL list put the row's edges where the texture has them only with the viewport's corner taken off.
        if (onScreen || g_movieDown) {
            const bool buttonDown = onScreen && down;
            // [Laser] bPipboyHeld: the screen's point under the window's cursor, smoothed and held through a click, not the laser's own.
            // The map (Pipboy_MapPage, MapHolder.onUpdate) takes any move of its stage's mouse between a press and its release for a
            // drag, and onMouseUpDetect places a marker only when there was none: a hand's tremor made every click a drag.
            // Only on the screen: off it the window's cursor is the panel's point, not the screen's, and a press dragged off the
            // screen goes on with the laser's own. Dragged off the panel altogether, the screen's point stays where it last was
            // (without this the movie heard (-65 0), its corner, with the button down).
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
                    const bool pressing = buttonDown || g_movieDown;   // a press, held, or its release this frame
                    g_movieDown = buttonDown;
                    // With [Laser] bLog, every one from a press to its release too, so a click that the map takes for a drag shows
                    // whether NGVR's own point moved (the map in power armor panned 335 pixels on a still click, pma3).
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
        // [Laser] bPadAndLaser: the other menus under the laser hear it in their movies, in the window's u and v, which the panel
        // shows whole: the menu in use (unless it's the Pip-Boy, done above) and the clickable decorations above it.
        // Not while it's on the Pip-Boy's screen, which covers what's behind it, nor on the wrist, where nothing else is shown.
        // [Input] bKeyboard: nor while the keyboard is up, as PostCursor above; exr5: the laser crossing the bench's list with the
        // keyboard up took the next row and ended the name edit (its trigger is held from the game, its hover wasn't).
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
            // [Laser] bPipboyArmorLaserOnly: a press on the armor's Pip-Boy screen goes to its movie alone (NotifyMouseState above),
            // and its release with it, wherever that is.
            const bool withhold = !padMenus && (down ? g_armorLaserOnly && onScreen : g_clickWithheld);
            if (!padMenus && !withhold) PostMouseFlags(down ? RI_MOUSE_LEFT_BUTTON_DOWN : RI_MOUSE_LEFT_BUTTON_UP);
            if (s.laserLog && withhold) REX::INFO("panel: the {} kept from the game: the Pip-Boy's screen hears the laser alone ([Laser] bPipboyArmorLaserOnly)", down ? "press" : "release");
            g_clickWithheld = down && withhold;
            g_clickDown = down;
            REX::INFO("panel: click {} at ({:.0f} {:.0f}), panel u {:.3f} v {:.3f}{}", down ? "down" : "up", g_cursor.x, g_cursor.y, g_hit.u, g_hit.v, padMenus ? ", into the menus' movies" : "");
            // [Laser] bFocusToList: the menu the press went into, looked at twice after the release, once it has had time to act on
            // the click (a page it brings up, say) and again in case that took a little longer.
            if (down) g_focusMenu = onScreen ? std::string(g_screen.menu) : top;
            if (!down && padMenus && !onScreen && !top.empty() && ui::NameInList(s.laserHintClickMenus, top)) PressHintUnderLaser(pointed, s.laserLog);
            else if (s.laserFocusToList && !g_focusMenu.empty()) { g_focusLooks = 2; g_focusAt = std::chrono::steady_clock::now() + std::chrono::milliseconds(250); }
        }
        if (g_focusLooks > 0 && std::chrono::steady_clock::now() >= g_focusAt) {
            FocusToList(g_focusMenu, s.laserLog);
            if (--g_focusLooks > 0) g_focusAt = std::chrono::steady_clock::now() + std::chrono::milliseconds(350);
        }
        // [Laser] bPadAndLaser: the laser's trigger is its click wherever it points, never the pad's trigger while a panel is up.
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
            // Only the screen, on the wrist. The prompts it would have on the panel are on the buttons.
            ui::PanelCorners(g_wristPose, corners);
            EyeClip(corners, headPos, headRot, e, clip);
            if (g_screen.tex && !blit::DrawQuad(a_ctx, ScreenShown(a_ctx), a_eye, clip, false, a_clear, nullptr, 1.0f, false, ScreenTint())) return false;
        } else {
            const ui::PanelPose pose = ui::SubPanel(g_pose, g_part);   // [UI] bConsoleSmallPanel's part, or the whole of it
            // [UI] fPanelCurve: every draw below in strips along the curve, each with its share of what it draws; one strip when flat.
            // Behind the Pip-Boy, only the screen's own black unless bFullBackdrop: the world shows round it, as in FO4VR.
            if (a_blend && s.menuBackdrop > 0 && g_backdrop && (!g_screen.tex || s.pipboyFullBackdrop)) {
                if (s.menuFrame && !g_screen.tex) {
                    // [UI] bMenuFrame: the backdrop rounded and outlined in the HUD's colour, as the Pip-Boy's screen is, just outside the
                    // panel so nothing of the menu is covered and the laser's panel is the same. Sizes in the panel's half-height.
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
                // [Book] bNoteOnUi: the note's paper with no light on it, then its text over it by the text's alpha; the menu's buttons,
                // in the flat picture, over both.
                const ui::PanelPose paper = ui::SubPanel(g_pose, g_paperShown);
                const float* c = g_paper.crop;
                for (ID3D11Texture2D* const t : { g_paper.tex, g_paper.over }) {
                    if (!t) continue;
                    D3D11_TEXTURE2D_DESC td{};
                    t->GetDesc(&td);
                    const float tw = static_cast<float>(td.Width), th = static_cast<float>(td.Height);
                    const float part[4]{ c[0] * tw, c[1] * th, (c[2] - c[0]) * tw, (c[3] - c[1]) * th };
                    const bool blend = t == g_paper.over;
                    // The paper's texture is sRGB (Note_d.dds, BC3 sRGB: ntV1's paper came out dark read as it is): encoded back, as the
                    // eyes hold encoded colour.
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
            // The same size to the eye, near or far: a dot the size it is at the panel would cover half the wrist's screen.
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
