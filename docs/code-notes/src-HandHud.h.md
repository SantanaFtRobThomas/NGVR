# Comments from src/HandHud.h

Every comment taken out of `src/HandHud.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "Headset.h"`:

HandHud.h - pieces of the game's HUD on the hands and around the head, cut from the UI layer by where the HUD movie
has them, so a UI mod that moves them moves the cut with them. What's left of the layer stays on the eyes' overlay.

**Line 18**, before `void DumpMovie(const std::string& a_menu, int a_maxDepth);`:

[Debug] bDumpHudMovie and sDumpMenus: a menu's display tree, a_maxDepth below its root, into the log, on the UI thread, if it's open.

**Line 20**, before `void SetMovieValues();`:

[Debug] sMovieSet: once a frame, the members it names set in their open menus' movies, on the UI thread.

**Line 22**, before `bool HideListedIn(Scaleform::GFx::Movie* a_hud);`:

[UI] sHideHudElements in the HUD's movie, on the UI thread: also after the HUD's advance, where FallUI shows its torch again. True if
it wrote anything, so the movie's picture is captured again.

**Line 25**, before `bool ElementShowing(const std::string& a_menu, const std::string& a_element);`:

On the UI thread: an element of an open menu's movie (a path below its root) visible and not faded right out.

**Line 27**, before `struct Rollover`:

[Activate] bCardPrompt: the HUD's rollover (CenterGroup_mc.RolloverWidget_mc) as the game has it now.

**Line 30**, after `bool        shows = false;`: the widget showing: visible, and not faded right out

**Line 31**, after `bool        loot = false;`: the quick container (the loot list) showing, which takes its place

**Line 32**, after `bool        activate = false;`: its Activate button's ButtonVisible

**Line 33**, after `bool        play = false;`: its Play button's (a holotape's)

**Line 34**, after `std::string name, activateText, playText;`: RolloverName_tf's text, the buttons' ButtonText

**Line 35**, after `bool        lootA = false, lootX = false;`: with loot: the loot list's own buttons (QuickContainerWidget_mc's AButton, XButton):

**Line 36**, after `std::string lootAText, lootXText;`: Take, or a workbench's Craft; Transfer

**Line 37**, before `bool        warned = false;`:

The name's own colour transform, times the widget's: the HUD's colour, or the game's red (FallUI: name 0.93 0.33 0.21, the widget
white) for a lock beyond the player's skill or someone else's things. warned while it isn't the HUD's colour.

**Line 42**, before `bool ReadRollover(Rollover& a_out);`:

On the UI thread: false when the HUD or the widget isn't there.

**Line 45**, before `void TakePieces(ID3D11DeviceContext* a_ctx, ID3D11Device* a_device, ID3D11Texture2D* a_layer);`:

As the layer is carried for the next frame's eyes: the pieces go from a_layer to a texture of their own, and a_layer keeps the rest.
