#pragma once
// Terminal.h - [Terminal] bLaserOnMonitor: a terminal used on its own monitor. While TerminalMenu is the menu in use and its terminal's
// glass is found, the laser points at the glass in the world, the point it meets goes to the menu's movie as its mouse, and the trigger
// clicks there; the menu doesn't bring up the panel. With no glass found, the panel as before.
#include "Headset.h"
#include "MathLogic.h"

#include <string>

struct ID3D11DeviceContext;
struct ID3D11Texture2D;

namespace ngvr::terminal
{
    // Once a presented frame, before the panel's own decision (Stereo.cpp's Present).
    void Update(const Frame& a_frame);
    // Any thread: the terminal is being used on its monitor this frame.
    bool OnMonitor();
    // Any thread: [Terminal] bProjected: the terminal's in use with its screen on the panel, as the projected Pip-Boy's (Stereo.cpp's
    // PipboyScreen gives the panel the screen's target, and the panel sends the laser to TerminalMenu's movie); its monitor's glass hidden.
    bool Projected();
    // [UI] sWorldMenus, with TerminalMenu while it's used on its monitor and LockpickingMenu while its lock is in the world ([Lockpick]
    // bWorld): the menus that leave the world on show.
    std::string WorldMenus(const std::string& a_list);
    // The hand whose trigger clicks the monitor right now, or -1: that trigger shouldn't reach the game as the pad's.
    int ClickHand();
    // The laser to the monitor is drawn this frame.
    bool LaserShows();
    // The point of the monitor's picture at a_u, a_v (0 to 1 from its top left) in tracking space, while the terminal is used on its
    // monitor: for the harness's aim at it (sFakeInput's RG). False otherwise.
    bool PicturePoint(float a_u, float a_v, math::Vec3& a_track);
    // The laser and its dot over an eye's picture, after Update.
    void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);
}
