# Comments from src/Terminal.h

Every comment taken out of `src/Terminal.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "Headset.h"`:

Terminal.h - [Terminal] bLaserOnMonitor: a terminal used on its own monitor. While TerminalMenu is the menu in use and its terminal's
glass is found, the laser points at the glass in the world, the point it meets goes to the menu's movie as its mouse, and the trigger
clicks there; the menu doesn't bring up the panel. With no glass found, the panel as before.

**Line 15**, before `void Update(const Frame& a_frame);`:

Once a presented frame, before the panel's own decision (Stereo.cpp's Present).

**Line 17**, before `bool OnMonitor();`:

Any thread: the terminal is being used on its monitor this frame.

**Line 19**, before `bool Projected();`:

Any thread: [Terminal] bProjected: the terminal's in use with its screen on the panel, as the projected Pip-Boy's (Stereo.cpp's
PipboyScreen gives the panel the screen's target, and the panel sends the laser to TerminalMenu's movie); its monitor's glass hidden.

**Line 22**, before `std::string WorldMenus(const std::string& a_list);`:

[UI] sWorldMenus, with TerminalMenu while it's used on its monitor and LockpickingMenu while its lock is in the world ([Lockpick]
bWorld): the menus that leave the world on show.

**Line 25**, before `int ClickHand();`:

The hand whose trigger clicks the monitor right now, or -1: that trigger shouldn't reach the game as the pad's.

**Line 27**, before `bool LaserShows();`:

The laser to the monitor is drawn this frame.

**Line 29**, before `bool PicturePoint(float a_u, float a_v, math::Vec3& a_track);`:

The point of the monitor's picture at a_u, a_v (0 to 1 from its top left) in tracking space, while the terminal is used on its
monitor: for the harness's aim at it (sFakeInput's RG). False otherwise.

**Line 32**, before `void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);`:

The laser and its dot over an eye's picture, after Update.
