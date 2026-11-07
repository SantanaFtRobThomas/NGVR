#include "Panel.h"
#include "Hands.h"
#include "Input.h"
#include "SideLogic.h"
#include "Blit.h"
#include "Config.h"
#include "MathLogic.h"
#include "UiLogic.h"
#include "UiSize.h"

#include "Scaleform/G/GFx_Viewport.h"

#include <deque>
#include <d3d11.h>
#undef ERROR

namespace ngvr::panel
{
    namespace
    {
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
        ui::PanelRect  g_shown;                    // where it's drawn on the panel
        bool           g_framed = false;           // projected in FO4VR's frame ([Pipboy] bFrame)
        ui::Frame      g_frame;
        ui::PanelRect  g_frameRect;                // the frame's quad on the panel: g_shown with the frame's margin round it
        bool           g_wrist = false;
        bool           g_movieDown = false;
        bool           g_up = false, g_placed = false;
        ui::PanelHit   g_hit;
        math::Vec3     g_laserFrom, g_laserTo;
        bool           g_laserShows = false;
        ui::Cursor     g_cursor;
        bool           g_haveCursor = false;
        ui::ClickHold  g_hold;
        bool           g_clickDown = false;
        std::atomic<int> g_clickHand{ -1 };
        std::atomic<bool> g_mouseMode{ false };
        std::uint64_t  g_updates = 0;
        // The Pip-Boy's screen with mipmaps, made once a frame for both eyes: at [Pipboy] fScreenScale=2 it's drawn at about half its size.
        blit::MipCopy  g_screenMips;
        std::uint64_t  g_screenMipsAt = ~0ull;

        // The Pip-Boy screen's colour. With the game's effect off ([Pipboy] bScreenEffects=0) its picture is grey: the effect is also what
        // colours it. So the panel gives it the Pip-Boy colour from the game's Display settings itself. Null: as it is.
        const float* PipboyColour()
        {
            static float colour[4]{ 0.08f, 1.0f, 0.09f, 1.0f };   // the game's defaults, if a setting isn't found
            static RE::Setting* const rgb[3]{ RE::GetINISetting("fPipboyEffectColorR:Pipboy"), RE::GetINISetting("fPipboyEffectColorG:Pipboy"),
                RE::GetINISetting("fPipboyEffectColorB:Pipboy") };
            for (int i = 0; i < 3; ++i) if (rgb[i]) colour[i] = std::clamp(rgb[i]->GetFloat(), 0.0f, 1.0f);
            return colour;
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
        // The controls that send keys in the mouse mode, in the order of Settings::laserKeys.
        struct KeyControl { int hand; std::uint32_t bit; };
        constexpr KeyControl kKeyControls[6]{ { 1, kA }, { 1, kB }, { 0, kA }, { 0, kB }, { 1, kMenu }, { 0, kMenu } };
        constexpr int kKeyControl[6]{ 4, 5, 6, 7, 10, 11 };   // each in Settings::map's order
        std::uint32_t  g_heldKeys = 0;            // bit per kKeyControls: the key is down in the game
        std::uint32_t  g_lastButtons[2]{};
        bool           g_haveButtons = false;
        struct Tap { int vk; std::chrono::steady_clock::time_point until; };
        std::vector<Tap> g_taps;                   // keys down for a moment: the game polls, and a press and release together are nothing
        ui::StickStep  g_stepX, g_stepY, g_stepWheel;
        std::chrono::steady_clock::time_point g_lastUpdate{};
        std::string    g_lastMenus;
        bool           g_backdrop = true;

        void ReleaseKeys()
        {
            const auto& s = GetSettings();
            for (int i = 0; i < 6; ++i) {
                if (g_heldKeys & (1u << i)) PostKey(ui::VirtualKey(s.laserKeys[i]), false);
            }
            g_heldKeys = 0;
            for (const auto& tap : g_taps) PostKey(tap.vk, false);
            g_taps.clear();
            g_haveButtons = false;
            g_stepX = {}; g_stepY = {}; g_stepWheel = {};
        }

        void KeysFromControllers(const Frame& a_frame, float a_seconds)
        {
            const auto& s = GetSettings();
            for (int i = 0; i < 6; ++i) {
                const auto& k = kKeyControls[i];
                const int hand = s.controlHand[kKeyControl[i]];   // the hand that control is on now ([Input] bRightASwaps and the rest)
                const bool now = (a_frame.hand[hand].buttons & k.bit) != 0;
                const bool was = (g_lastButtons[hand] & k.bit) != 0;
                // Only a press made in this mode counts: the one that opened the menu is still held when it arrives.
                if (now && !was && g_haveButtons) {
                    PostKey(ui::VirtualKey(s.laserKeys[i]), true);
                    g_heldKeys |= 1u << i;
                } else if (!now && (g_heldKeys & (1u << i))) {
                    PostKey(ui::VirtualKey(s.laserKeys[i]), false);
                    g_heldKeys &= ~(1u << i);
                }
            }
            const auto now = std::chrono::steady_clock::now();
            std::erase_if(g_taps, [&](const Tap& a_tap) { if (now < a_tap.until) return false; PostKey(a_tap.vk, false); return true; });
            auto tap = [&](int a_vk) { PostKey(a_vk, true); g_taps.push_back({ a_vk, now + std::chrono::milliseconds(s.laserTapMs) }); };
            const auto l = input::StickWith(a_frame, input::StickRole::Move);   // the moving stick steps, the turning one scrolls
            if (const int x = ui::StepFromStick(g_stepX, l.x, a_seconds); x != 0) tap(x > 0 ? VK_RIGHT : VK_LEFT);
            if (const int y = ui::StepFromStick(g_stepY, l.y, a_seconds); y != 0) tap(y > 0 ? VK_UP : VK_DOWN);
            if (const int w = ui::StepFromStick(g_stepWheel, input::StickWith(a_frame, input::StickRole::Turn).y, a_seconds); w != 0)
                PostMouseFlags(RI_MOUSE_WHEEL, static_cast<USHORT>(static_cast<SHORT>(w > 0 ? WHEEL_DELTA : -WHEEL_DELTA)));
            for (int h = 0; h < 2; ++h) g_lastButtons[h] = a_frame.hand[h].buttons;
            g_haveButtons = true;
        }

        math::Mat3 MatOf(const Pose& a_p)
        {
            math::Mat3 m;
            for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) m.m[r][c] = a_p.rot[r][c];
            return m;
        }
        math::Vec3 PosOf(const Pose& a_p) { return { a_p.pos[0], a_p.pos[1], a_p.pos[2] }; }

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

    void Update(const Frame& a_frame, bool a_up, float a_aspect, int a_windowW, int a_windowH, const Screen* a_screen)
    {
        const auto& s = GetSettings();
        const bool wasUp = g_up;
        g_up = a_up;
        ++g_updates;
        const bool headValid = a_frame.head.valid;
        if (a_up && headValid && (!wasUp || !g_placed || s.panelAnchor == "head")) {
            const auto forward = math::Mul(MatOf(a_frame.head), math::Vec3{ 0, 0, -1 });
            g_pose = ui::PlacePanel(PosOf(a_frame.head), forward, s.panelDepth, s.panelLift, s.panelWidth, a_aspect);
            if (!g_placed || !wasUp) REX::INFO("panel: placed {:.2f} m wide at ({:.2f} {:.2f} {:.2f})", s.panelWidth, g_pose.centre.x, g_pose.centre.y, g_pose.centre.z);
            g_placed = true;
        }
        if (!a_up) g_placed = false;

        const auto now = std::chrono::steady_clock::now();
        const float seconds = g_lastUpdate.time_since_epoch().count() ? std::chrono::duration<float>(now - g_lastUpdate).count() : 0.0f;
        g_lastUpdate = now;
        if (g_updates % 30 == 0) {   // a record of what's on the menu stack, for the logs of unattended tests
            std::string menus;
            if (auto* ui = RE::UI::GetSingleton()) { for (const auto& m : ui->menuStack) { if (m) { menus += m->menuName.c_str(); menus += ' '; } } }
            if (menus != g_lastMenus) { g_lastMenus = menus; REX::INFO("panel: menus now: {}", menus); }
        }

        // The Pip-Boy: its screen on the panel, or on the wrist with the laser reading from it. Only while it's the menu in use:
        // with the pause menu over it, say, that menu has the panel and the laser.
        g_screen = a_screen ? *a_screen : Screen{};
        if (a_up) {
            std::vector<std::string> stack;
            if (auto* ui = RE::UI::GetSingleton()) { for (const auto& m : ui->menuStack) { if (m) stack.emplace_back(m->menuName.c_str()); } }
            if (g_screen.tex && !ui::OnTopOfStack(stack, "PipboyMenu", s.pipboyPassive)) g_screen = {};
            // A backdrop if anything's up that doesn't have to keep the world in view.
            g_backdrop = ui::NeedsPanel(stack, s.worldMenus + "," + s.noBackdropMenus);
        }
        // The Pip-Boy blurs the world by an image-space modifier of its own, not the menu blur: triggered by name as it opens and when its
        // shader comes back (re/text.asm 0x140b519b0 and 0x140b5209d, with the string the static initialiser at 0x140131210 gives
        // the global at 0x1432901b8). Stopped as long as it's open.
        if (a_screen && s.noMenuBlur) {
            static const RE::BSFixedString imod("PipboyMenuImod");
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
            const float screenAspect = td.Height ? static_cast<float>(td.Width) / static_cast<float>(td.Height) : 1.25f;
            g_shown = s.pipboyLayout == "game" ? ui::PanelRect{ g_screen.u0, g_screen.v0, g_screen.u1, g_screen.v1 }
                                               : ui::CentredRect(s.pipboyTop, s.pipboyHeight, screenAspect, a_aspect);
            const auto& wristHand = a_frame.hand[s.pipboyHandAt];
            if (s.pipboyMode == "wrist" && wristHand.tracked && wristHand.pose.valid) {
                // On the other wrist than its offsets were given for ([Pipboy] bHandSwaps, left-handed): mirrored there.
                hands::Mount3 on{ { s.pipboyOffset[0], s.pipboyOffset[1], s.pipboyOffset[2] }, s.pipboyTurn[0], s.pipboyTurn[1], s.pipboyTurn[2] };
                if (s.pipboyMirrored) on = hands::MirrorMount(on);
                g_wristPose = ui::WristPanel(PosOf(wristHand.pose), MatOf(wristHand.pose), on.offset, on.pitch, on.yaw, on.roll, s.pipboyWidth, screenAspect);
                g_wrist = true;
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
            const bool grip = (a_frame.hand[s.controlHand[3]].buttons & kGrip) != 0;   // the left grip's, wherever [Input] bLeftGripSwaps has it
            if (grip && !s_gripWas) {
                const auto forward = math::Mul(MatOf(a_frame.head), math::Vec3{ 0, 0, -1 });
                g_pose = ui::PlacePanel(PosOf(a_frame.head), forward, s.panelDepth, s.panelLift, s.panelWidth, a_aspect);
            }
            s_gripWas = grip;
        }

        // The laser.
        const bool wasDown = g_clickDown;
        g_laserShows = false;
        const int hand = s.laserHandAt;
        const auto& c = a_frame.hand[hand];
        if (!s.laserEnabled || !a_up || !g_placed || !c.tracked || !c.pose.valid) {
            if (wasDown) { PostMouseFlags(RI_MOUSE_LEFT_BUTTON_UP); g_clickDown = false; }
            g_clickHand = -1;
            g_haveCursor = false;
            g_movieDown = false;
            if (g_mouseMode) { REX::INFO("panel: mouse mode off"); ReleaseKeys(); }
            g_mouseMode = false;
            return;
        }
        if (s.laserMouseMode && !g_mouseMode) REX::INFO("panel: mouse mode on");
        g_mouseMode = s.laserMouseMode;
        if (g_mouseMode) KeysFromControllers(a_frame, seconds);
        // Without the mouse mode the pad stays connected, and the game ignores the mouse in menus unless the cursor allows an override,
        // and then only moves over a threshold (re/text.asm 0x141b1da90; iGamepadCursorMouseOverride:Interface, 1 by default).
        // The cursor moves then, but most menus don't respond to it.
        if (!s.laserMouseMode) {
            if (auto* mc = RE::MenuCursor::GetSingleton()) mc->allowGamepadCursorOverride = true;
            if (static bool once = false; !once) {
                once = true;
                if (auto* t = RE::GetINISetting("iGamepadCursorMouseOverride:Interface")) { hands::KeepOutOfPrefs(t); t->SetInt(0); }
            }
        }
        g_laserFrom = PosOf(c.pose);
        const auto dir = ui::LaserDirection(MatOf(c.pose), s.laserPitch);
        g_hit = ui::HitPanel(g_laserFrom, dir, g_wrist ? g_wristPose : g_pose);
        g_laserTo = math::Add(g_laserFrom, math::Scale(dir, g_hit.hit ? g_hit.distance : s.laserMissLength));
        g_laserShows = true;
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
            if (onScreen) {
                cursorU = g_screen.u0 + su * (g_screen.u1 - g_screen.u0);
                cursorV = g_screen.v0 + sv * (g_screen.v1 - g_screen.v0);
            }
        }
        // The Pip-Boy's movie doesn't take the window's cursor when the camera isn't where the game's 3D screen expects it: it hears from
        // the laser directly. Scaleform takes these as the mouse's state and raises the movie's own mouse events from them. The movie
        // takes them in its viewport's coordinates, and the viewport is a part of the texture we're showing whole: a sweep along a
        // row of the SPECIAL list put the row's edges where the texture has them only with the viewport's corner taken off.
        if (onScreen || g_movieDown) {
            auto* uiSingleton = RE::UI::GetSingleton();
            static const RE::BSFixedString pipName("PipboyMenu");
            auto menu = uiSingleton ? uiSingleton->GetMenu(pipName) : nullptr;
            if (auto* movie = menu ? menu->uiMovie.get() : nullptr) {
                Scaleform::GFx::Viewport vp;
                movie->GetViewport(&vp);
                const float x = su * static_cast<float>(vp.bufferWidth) - static_cast<float>(vp.left);
                const float y = sv * static_cast<float>(vp.bufferHeight) - static_cast<float>(vp.top);
                const bool buttonDown = onScreen && (c.buttons & kTrigger) != 0;
                movie->NotifyMouseState(x, y, buttonDown ? 1u : 0u, 0);
                g_movieDown = buttonDown;
                if (static int s_logged = 0; s_logged < 3 || g_updates % 600 == 0) {
                    ++s_logged;
                    REX::INFO("panel: Pip-Boy movie viewport buffer {}x{} at ({} {}) size {}x{}; mouse ({:.0f} {:.0f}) from screen u {:.3f} v {:.3f}", vp.bufferWidth, vp.bufferHeight, vp.left, vp.top, vp.width, vp.height, x, y, su, sv);
                }
            } else {
                g_movieDown = false;
            }
        }
        const bool pulled = (c.buttons & kTrigger) != 0;
        const bool down = pulled && (g_hit.hit || wasDown);
        if (g_hit.hit || wasDown) {
            const ui::Cursor target{ std::clamp(cursorU, 0.0f, 1.0f) * a_windowW, std::clamp(cursorV, 0.0f, 1.0f) * a_windowH };
            const float pixelScale = uisize::PixelsPerWindowPixel();   // the settings are in the window's pixels
            const auto smooth = ui::SmoothCursor(g_cursor, target, s.laserSmoothing, s.laserSnapPixels * pixelScale, g_haveCursor);
            g_cursor = smooth;
            g_haveCursor = true;
            const auto at = ui::HoldForClick(g_hold, smooth, down, s.laserClickSlop * pixelScale);
            PostCursor(static_cast<int>(at.x), static_cast<int>(at.y));
        } else {
            g_haveCursor = false;
        }
        if (down != wasDown) {
            PostMouseFlags(down ? RI_MOUSE_LEFT_BUTTON_DOWN : RI_MOUSE_LEFT_BUTTON_UP);
            g_clickDown = down;
            REX::INFO("panel: click {} at ({:.0f} {:.0f}), panel u {:.3f} v {:.3f}", down ? "down" : "up", g_cursor.x, g_cursor.y, g_hit.u, g_hit.v);
        }
        g_clickHand = (g_hit.hit || g_clickDown) ? hand : -1;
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
            ui::PanelCorners(g_pose, corners);
            EyeClip(corners, headPos, headRot, e, clip);
            // Behind the Pip-Boy, only the screen's own black unless bFullBackdrop: the world shows round it, as in FO4VR.
            if (a_blend && s.menuBackdrop > 0 && g_backdrop && (!g_screen.tex || s.pipboyFullBackdrop)) {
                const float backdrop[4]{ 0, 0, 0, s.menuBackdrop };
                blit::DrawSolid(a_ctx, a_eye, clip, backdrop);
            }
            if (g_screen.tex) {
                ui::PanelCorners(ui::SubPanel(g_pose, g_framed ? g_frameRect : g_shown), corners);
                float inner[4][4];
                EyeClip(corners, headPos, headRot, e, inner);
                if (g_framed) {
                    blit::FrameLook look;
                    look.aspect = g_frame.aspect; look.margin = g_frame.margin; look.bulge = g_frame.bulge; look.corner = g_frame.corner;
                    look.border = g_frame.border; look.backdrop = s.pipboyScreenBackdrop;
                    std::copy_n(PipboyColour(), 4, look.colour);
                    blit::DrawFramed(a_ctx, ScreenShown(a_ctx), a_eye, inner, look, ScreenTint());
                } else {
                    blit::DrawQuad(a_ctx, ScreenShown(a_ctx), a_eye, inner, false, false, nullptr, 1.0f, false, ScreenTint());
                }
            }
            if (!blit::DrawQuad(a_ctx, a_flat, a_eye, clip, a_blend, a_clear)) return false;
        }
        if (!g_laserShows) return true;
        const auto eyePos = math::Add(headPos, math::Mul(headRot, math::Vec3{ e.toHead[0][3], e.toHead[1][3], e.toHead[2][3] }));
        ui::BeamCorners(g_laserFrom, g_laserTo, eyePos, s.laserBeamWidth * 0.5f, corners);
        EyeClip(corners, headPos, headRot, e, clip);
        blit::DrawSolid(a_ctx, a_eye, clip, s.laserColor);
        if (g_hit.hit) {
            ui::PanelPose dot = g_wrist ? g_wristPose : g_pose;
            dot.centre = g_laserTo;
            // The same size to the eye, near or far: a dot the size it is at the panel would cover half the wrist's screen.
            dot.width = dot.height = s.laserDotSize * std::clamp(g_hit.distance / std::max(s.panelDepth, 0.1f), 0.05f, 2.0f);
            ui::PanelCorners(dot, corners);
            EyeClip(corners, headPos, headRot, e, clip);
            blit::DrawSolid(a_ctx, a_eye, clip, s.laserColor);
        }
        return true;
    }

    int ClickHand() { return g_clickHand; }
    bool MouseMode() { return g_mouseMode; }
    bool Up() { return g_up; }
    bool HoldsPlayer() { return g_up && g_backdrop; }
}
