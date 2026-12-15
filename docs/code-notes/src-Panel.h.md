# Comments from src/Panel.h

Every comment taken out of `src/Panel.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "Headset.h"`:

Panel.h - the panel in the room that carries menus and flat frames, and the laser that works it. The laser sets the
game's mouse cursor and clicks it through the window's own messages, so it works every menu, and any UI mod's.

**Line 16**, before `void EyeClip(const math::Vec3 a_points[4], const math::Vec3& a_headPos, const math::Mat3& a_headRot, const EyeInfo& a_eye, float a_out[4][4]);`:

Four points in the room as clip coordinates for this eye, for blit::DrawQuad.

**Line 20**, before `struct Screen { ID3D11Texture2D* tex = nullptr; float u0 = 0, v0 = 0, u1 = 1, v1 = 1; float crop[4]{ 0, 0, 1, 1 }; const char* menu = "PipboyMenu"; bo`:

A screen of its own within the flat picture: the Pip-Boy's, which the game renders to a texture and treats as this part of the window.
crop: the part of the texture shown, u0 v0 u1 v1 ([Pipboy] sPowerArmorCrop); the laser's point goes back through it.
a_menu: the menu whose movie is drawn into tex and hears the laser on it (PipboyMenu, or TerminalMenu with [Terminal] bProjected).
a_windowCursor: the window's cursor goes onto the screen where the game has it (u0..v1, the Pip-Boy's MenuCursor constraints);
false: the movie alone hears the laser, and the window's cursor stays put while the screen is up.
drawOnly ([Book] bNoteOnUi's note): only drawn, at the projected layout with its own aspect (width over height), over laid over tex
by its alpha, unframed and untinted; the laser works the panel as if there were no screen.

**Line 29**, before `void Update(const Frame& a_frame, bool a_up, float a_aspect, int a_windowW, int a_windowH, const Screen* a_screen);`:

Once a frame, before Draw. a_up: the panel is on show this frame. a_aspect: the flat picture's width over its height. a_screen: or null.

**Line 31**, before `bool Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_flat, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame, bool a_clear, bool a_blen`:

a_flat on the panel in eye a_eyeIndex, then the screen and the laser. a_clear: black first; a_blend: over what's there, by a_flat's alpha.

**Line 33**, before `int ClickHand();`:

The hand whose trigger is a click right now, or -1: that trigger shouldn't also reach the game as the pad's.

**Line 35**, before `std::uint32_t HintTap();`:

[Laser] sHintClickMenus: the pad's button a hint the laser clicked names, while it's held (0.12 s), as Headset.h's bits with the
triggers 0x10000 (LT) and 0x20000 (RT); 0 otherwise. Any thread.

**Line 38**, before `int StickHand();`:

[Laser] bHandStickSteps: the laser's hand while it works a menu that takes input, whose stick then steps that menu; -1 otherwise.

**Line 40**, before `bool MouseMode();`:

The panel is up and the laser is working it: the game should be in its mouse mode, with no gamepad connected.

**Line 42**, after `bool Up();`: a panel is showing

**Line 43**, before `std::string_view PartMenu();`:

The menu [UI] sSmallPanelMenus made the panel that menu's part for, as the last Update chose (empty: none). Render thread.

**Line 45**, before `const float* PipboyScreenColour();`:

The Pip-Boy screen's colour the panel gives it with [Pipboy] bScreenEffects=0 (rgba): the game's Display setting, or power armor's.

**Line 47**, after `bool LaserShows();`: the laser is drawn this frame (any thread: read as Up is)

**Line 48**, before `bool PicturePoint(float a_u, float a_v, math::Vec3& a_track);`:

The point of the panel the laser meets at a_u, a_v (0 to 1 from its top left), in tracking space, while it's up: for the fake
input's RQ. The render thread's pose, read unguarded as the terminal's is.

**Line 51**, after `bool HoldsPlayer();`: a panel is showing a menu you stop for, not one that keeps the world in view such as a conversation

**Line 52**, before `const float* HudColour();`:

The HUD's colour as the game's Display settings have it (iHUDColorR, G and B), 0 to 1, alpha 1. The game's menus keep it in power
armor: the pause menu was green there (run pac1).

**Line 55**, before `const float* HudShows();`:

The colour the HUD's own elements show in now: in power armor with [UI] bPowerArmorColour, the power armor's (its HUD and its
Pip-Boy were amber, runs pac1 and pac2); otherwise HudColour.

**Line 58**, before `void NoteMenuShows(std::string_view a_menu, const float a_part[4]);`:

[UI] bSmallPanelFits: what of a_menu shows, as fractions of the screen (u0 v0 u1 v1), from the UI thread as it's read, so
sSmallPanelMenus' part for it can grow to hold it (the workshop's tutorial box was cut at the top, the user's play test of 29
November). Any thread.

**Line 62**, before `const float* PowerArmorColour();`:

The power armor's colour, the Pip-Boy settings fPAEffectColorR, G and B, which the game's HUD takes in power armor; 0 to 1, alpha 1.

**Line 64**, before `bool InPowerArmorNow();`:

On the UI thread: the player is in power armor. Its HUD menu alone doesn't say: the game leaves PowerArmorHUDMenu open after
they get out (the user's 12:50 play test, 2026-11-12).

**Line 67**, before `bool InPowerArmor();`:

Any thread: InPowerArmorNow as the UI thread last read it, while [UI] bPowerArmorColour is on; false otherwise.

**Line 69**, before `std::vector<ui::MenuUp> MenusUp();`:

The game's menu stack, each menu's name, flags and input context, for ui::NeedsPanel. The names live as long as their menus.
