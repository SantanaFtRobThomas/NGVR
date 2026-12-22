// the swap chain, window-sized targets and Scaleform viewports all take the size handed to the renderer's start (0x141816080)
#include "UiSize.h"
#include "CallSite.h"
#include "Config.h"
#include "Hands.h"
#include "RenderTargets.h"
#include "UiLogic.h"

#include <intrin.h>
#include <Windows.h>
#undef ERROR

namespace ngvr::uisize
{
    namespace
    {
        bool g_on = false;
        int  g_gameW = 0, g_gameH = 0;
        int  g_winW = 0, g_winH = 0;
        int  g_outerW = 0, g_outerH = 0;   // the outer window the game thinks it has, which it compares a real window's with
        HWND g_window = nullptr;
        WNDPROC g_gameProc = nullptr;

        using CreateWindowExAFn = HWND(WINAPI*)(DWORD, LPCSTR, LPCSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
        using RectFn = BOOL(WINAPI*)(HWND, LPRECT);
        using ClientToScreenFn = BOOL(WINAPI*)(HWND, LPPOINT);
        using ClipCursorFn = BOOL(WINAPI*)(const RECT*);
        CreateWindowExAFn g_createWindow = nullptr;
        RectFn            g_getClientRect = nullptr;
        RectFn            g_getWindowRect = nullptr;
        ClientToScreenFn  g_clientToScreen = nullptr;
        ClipCursorFn      g_clipCursor = nullptr;

        HWND WINAPI HookedCreateWindowExA(DWORD a_ex, LPCSTR a_class, LPCSTR a_name, DWORD a_style, int a_x, int a_y, int a_w, int a_h, HWND a_parent, HMENU a_menu, HINSTANCE a_inst, LPVOID a_param)
        {
            if (g_on && !g_window && !a_parent) {
                // matches the game's own sum for its main window; with bMaximizeWindow it asks for the desktop and gets it
                RECT big{ 0, 0, g_gameW, g_gameH };
                AdjustWindowRect(&big, a_style, FALSE);
                if (a_w == big.right - big.left && a_h == big.bottom - big.top) {
                    g_outerW = a_w;
                    g_outerH = a_h;
                    RECT real{ 0, 0, g_winW, g_winH };
                    AdjustWindowRect(&real, a_style, FALSE);
                    g_window = g_createWindow(a_ex, a_class, a_name, a_style, a_x, a_y, real.right - real.left, real.bottom - real.top, a_parent, a_menu, a_inst, a_param);
                    REX::INFO("ui size: window made at {}x{} outside, for a game of {}x{}", real.right - real.left, real.bottom - real.top, g_gameW, g_gameH);
                    return g_window;
                }
            }
            return g_createWindow(a_ex, a_class, a_name, a_style, a_x, a_y, a_w, a_h, a_parent, a_menu, a_inst, a_param);
        }

        BOOL WINAPI HookedGetClientRect(HWND a_window, LPRECT a_rect)
        {
            if (g_on && a_window == g_window && a_rect) {
                *a_rect = RECT{ 0, 0, g_gameW, g_gameH };
                return TRUE;
            }
            return g_getClientRect(a_window, a_rect);
        }

        BOOL WINAPI HookedGetWindowRect(HWND a_window, LPRECT a_rect)
        {
            if (!g_getWindowRect(a_window, a_rect)) return FALSE;
            if (g_on && a_window == g_window) {
                a_rect->right = a_rect->left + g_outerW;
                a_rect->bottom = a_rect->top + g_outerH;
            }
            return TRUE;
        }

        // the message pump (0x140c33781) puts the cursor back in the game's own pixels
        BOOL WINAPI HookedClientToScreen(HWND a_window, LPPOINT a_point)
        {
            RECT client{};
            if (g_on && a_window == g_window && a_point && g_getClientRect(a_window, &client)) {
                a_point->x = MulDiv(a_point->x, client.right, g_gameW);
                a_point->y = MulDiv(a_point->y, client.bottom, g_gameH);
            }
            return g_clientToScreen(a_window, a_point);
        }

        // only the pump's first call is scaled: its second restores GetClipCursor's rect, the desktop's, which must stay unscaled
        BOOL WINAPI HookedClipCursor(const RECT* a_rect)
        {
            static const auto pumpsFirstCall = REL::ID{ 2228915 }.address() + 0x220;   // 0x140c338d0
            RECT win{};
            if (g_on && a_rect && reinterpret_cast<std::uintptr_t>(_ReturnAddress()) == pumpsFirstCall && g_getWindowRect(g_window, &win)) {
                const int w = win.right - win.left, h = win.bottom - win.top;
                const RECT mapped{ win.left + MulDiv(a_rect->left - win.left, w, g_outerW), win.top + MulDiv(a_rect->top - win.top, h, g_outerH),
                    win.left + MulDiv(a_rect->right - win.left, w, g_outerW), win.top + MulDiv(a_rect->bottom - win.top, h, g_outerH) };
                return g_clipCursor(&mapped);
            }
            return g_clipCursor(a_rect);
        }

        LRESULT CALLBACK HookedWndProc(HWND a_window, UINT a_message, WPARAM a_wparam, LPARAM a_lparam)
        {
            if (g_on && a_message == WM_MOUSEMOVE) {
                if (a_wparam == kCursorInUiPixels) return g_gameProc(a_window, a_message, 0, a_lparam);
                RECT client{};
                if (g_getClientRect(a_window, &client) && client.right > 0 && client.bottom > 0) {
                    const int x = MulDiv(static_cast<short>(LOWORD(a_lparam)), g_gameW, client.right);
                    const int y = MulDiv(static_cast<short>(HIWORD(a_lparam)), g_gameH, client.bottom);
                    return g_gameProc(a_window, a_message, a_wparam, MAKELPARAM(x, y));
                }
            }
            if (g_on && a_message == WM_WINDOWPOSCHANGED && a_lparam && g_outerW > 0) {
                auto pos = *reinterpret_cast<const WINDOWPOS*>(a_lparam);
                pos.cx = g_outerW;
                pos.cy = g_outerH;
                return g_gameProc(a_window, a_message, a_wparam, reinterpret_cast<LPARAM>(&pos));
            }
            return g_gameProc(a_window, a_message, a_wparam, a_lparam);
        }

        // 0x141816080: window setup +0x10 is the window procedure; screen setup +0, +4 the size, +0x14 bFull Screen
        using RendererStartFn = void(void*, std::uintptr_t*, int*, void*);
        REL::THook<RendererStartFn>* g_startHook = nullptr;

        // last moment to change uPipboyTarget*: BSShaderRenderTargets::Create (id 2318909) reads them at 0x142234998, run from the renderer's start
        void ScalePipboyScreen()
        {
            const float scale = GetSettings().pipboyScreenScale;
            if (scale == 1.0f) return;
            auto* w = RE::GetINISetting("uPipboyTargetWidth:Display");
            auto* h = RE::GetINISetting("uPipboyTargetHeight:Display");
            if (!w || !h) { REX::WARN("pipboy: uPipboyTargetWidth or uPipboyTargetHeight:Display not found; [Pipboy] fScreenScale is ignored"); return; }
            const auto w0 = w->GetUInt(), h0 = h->GetUInt();
            // 876x700 are the exe's defaults; anything else was chosen, or leaked into the prefs by NGVR
            if (w0 != 876 || h0 != 700) REX::WARN("pipboy: the prefs give its screen as {}x{}, not the game's 876x700, and fScreenScale multiplies that", w0, h0);
            const auto w1 = static_cast<std::uint32_t>(static_cast<float>(w0) * scale + 0.5f), h1 = static_cast<std::uint32_t>(static_cast<float>(h0) * scale + 0.5f);
            hands::KeepOutOfPrefs(w);
            hands::KeepOutOfPrefs(h);
            w->SetUInt(w1);
            h->SetUInt(h1);
            REX::INFO("pipboy: its screen is drawn at {}x{}, {} times the prefs' {}x{} ([Pipboy] fScreenScale)", w1, h1, scale, w0, h0);
        }

        void HookedRendererStart(void* a_renderer, std::uintptr_t* a_window, int* a_screen, void* a_out)
        {
            ScalePipboyScreen();
            const auto& s = GetSettings();
            int screen[8];
            std::memcpy(screen, a_screen, sizeof screen);
            auto& fullByte = reinterpret_cast<char*>(screen)[0x14];
            if (fullByte && s.windowNotFullScreen && screen[0] > 0) {
                constexpr int kWidth = 1280;
                const int w = std::min(screen[0], kWidth);
                REX::INFO("ui size: bFull Screen=1 at {}x{}: the game started in a window {} wide ([UI] bWindowNotFullScreen)", screen[0], screen[1], w);
                screen[1] = static_cast<int>(static_cast<long long>(w) * screen[1] / screen[0]);
                screen[0] = w;
                fullByte = 0;
            }
            const int winW = screen[0], winH = screen[1];
            const bool fullScreen = fullByte != 0;
            if (fullScreen) REX::WARN("ui size: bFull Screen=1 ties the game to the display's size, so [UI] iUiWidth is ignored; menus wider than the eye's picture aren't drawn");
            std::uint32_t eyeW = 0, eyeH = 0;
            EyeOutputSize(eyeW, eyeH);
            const auto game = fullScreen ? ui::GameSize{} : ui::GameSizeFor(s.uiWidth, winW, winH, static_cast<int>(eyeW), static_cast<int>(eyeH));
            if (game.w > 0) {
                if (s.uiWidth != game.w) REX::INFO("ui size: [UI] iUiWidth={} is limited to {}x{} by the eye's targets, {}x{}", s.uiWidth, game.w, game.h, eyeW, eyeH);
                g_gameW = game.w;
                g_gameH = game.h;
                g_winW = winW;
                g_winH = winH;
                screen[0] = g_gameW;
                screen[1] = g_gameH;
                g_gameProc = reinterpret_cast<WNDPROC>(a_window[2]);
                a_window[2] = reinterpret_cast<std::uintptr_t>(&HookedWndProc);
                g_on = true;
                REX::INFO("ui size: the game works at {}x{}; the window stays {}x{}", g_gameW, g_gameH, winW, winH);
            } else if (!fullScreen) REX::INFO("ui size: the game works at the window's {}x{} ([UI] iUiWidth={})", winW, winH, s.uiWidth);
            (*g_startHook)(a_renderer, a_window, screen, a_out);
        }

        template <class Fn>
        bool HookImport(const char* a_name, void* a_hook, Fn& a_old)
        {
            a_old = reinterpret_cast<Fn>(REX::FModule::GetExecutingModule().SetImportFunctionPointer(a_name, "USER32.dll", a_hook));
            if (!a_old) REX::ERROR("ui size: {} import not found", a_name);
            return a_old != nullptr;
        }
    }

    float PixelsPerWindowPixel() { return g_on && g_winH > 0 ? static_cast<float>(g_gameH) / static_cast<float>(g_winH) : 1.0f; }

    bool Install()
    {
        // the renderer start's only call site, checked to still be so before anything changes
        const auto site = REL::ID{ 2228907 }.address() + 0xC6D;
        const auto start = REL::ID{ 2276814 }.address();
        if (!callsite::Is(site, start)) { REX::ERROR("ui size: the renderer's start isn't where it was expected; [UI] iUiWidth and [Pipboy] fScreenScale are ignored"); return false; }
        {
            bool ok = HookImport("CreateWindowExA", reinterpret_cast<void*>(&HookedCreateWindowExA), g_createWindow);
            ok = HookImport("GetClientRect", reinterpret_cast<void*>(&HookedGetClientRect), g_getClientRect) && ok;
            ok = HookImport("GetWindowRect", reinterpret_cast<void*>(&HookedGetWindowRect), g_getWindowRect) && ok;
            ok = HookImport("ClientToScreen", reinterpret_cast<void*>(&HookedClientToScreen), g_clientToScreen) && ok;
            ok = HookImport("ClipCursor", reinterpret_cast<void*>(&HookedClipCursor), g_clipCursor) && ok;
            if (!ok) return false;
        }
        static REL::THook<RendererStartFn> hook{ "renderer start", REL::ID{ 2228907 }, 0xC6D, &HookedRendererStart };
        g_startHook = &hook;
        hook.Init();
        const bool enabled = hook.Enable();
        REX::INFO("ui size: renderer start hook {}", enabled ? "installed" : "FAILED");
        return enabled;
    }
}
