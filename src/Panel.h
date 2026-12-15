#pragma once
// the laser moves the game's cursor and clicks by window messages so it works every menu, UI mods' too
#include "Headset.h"
#include "MathLogic.h"
#include "UiLogic.h"

#include <vector>

struct ID3D11DeviceContext;
struct ID3D11Texture2D;

namespace ngvr::panel
{
    bool InstallHooks();   // at plugin load
    void EyeClip(const math::Vec3 a_points[4], const math::Vec3& a_headPos, const math::Mat3& a_headRot, const EyeInfo& a_eye, float a_out[4][4]);
    void InstallMenuBlurPatch();   // at plugin load: [UI] bNoMenuBlur
    void InstallNoTestCard();      // at plugin load: [UI] bNoTestCard
    // the game renders the Pip-Boy to a texture it treats as the window's u0..v1, its MenuCursor constraints
    struct Screen { ID3D11Texture2D* tex = nullptr; float u0 = 0, v0 = 0, u1 = 1, v1 = 1; float crop[4]{ 0, 0, 1, 1 }; const char* menu = "PipboyMenu"; bool windowCursor = true;
                    ID3D11Texture2D* over = nullptr; float aspect = 0; bool drawOnly = false; };
    // once a frame, before Draw; a_aspect is the flat picture's width over height, a_screen may be null
    void Update(const Frame& a_frame, bool a_up, float a_aspect, int a_windowW, int a_windowH, const Screen* a_screen);
    bool Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_flat, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame, bool a_clear, bool a_blend);
    // the clicking trigger shouldn't also reach the game as the pad's; -1 for none
    int ClickHand();
    // any thread; Headset.h's bits plus 0x10000 for LT and 0x20000 for RT, held 0.12 s
    std::uint32_t HintTap();
    int StickHand();
    bool MouseMode();
    bool Up();
    // render thread; as the last Update chose, empty for none
    std::string_view PartMenu();
    const float* PipboyScreenColour();
    bool LaserShows();   // any thread: read as Up is
    // reads the render thread's pose unguarded, as the terminal's does; for the fake input's RQ
    bool PicturePoint(float a_u, float a_v, math::Vec3& a_track);
    bool HoldsPlayer();
    // from iHUDColorR, G and B; the game's menus keep it even in power armor
    const float* HudColour();
    const float* HudShows();
    // any thread; lets sSmallPanelMenus' part grow to hold the menu, as the workshop's tutorial box was cut at the top
    void NoteMenuShows(std::string_view a_menu, const float a_part[4]);
    // from the Pip-Boy settings fPAEffectColorR, G and B, which the game's HUD takes in power armor
    const float* PowerArmorColour();
    // on the UI thread; PowerArmorHUDMenu can't tell alone, as the game leaves it open after the player gets out
    bool InPowerArmorNow();
    // any thread: the UI thread's last InPowerArmorNow, and false while [UI] bPowerArmorColour is off
    bool InPowerArmor();
    // each name lives only as long as its menu
    std::vector<ui::MenuUp> MenusUp();
}
