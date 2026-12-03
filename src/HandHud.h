#pragma once
// HandHud.h - pieces of the game's HUD on the hands and around the head, cut from the UI layer by where the HUD movie
// has them, so a UI mod that moves them moves the cut with them. What's left of the layer stays on the eyes' overlay.
#include "Headset.h"

#include <string>

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Texture2D;
namespace Scaleform::GFx
{
    class Movie;
}

namespace ngvr::handhud
{
    // [Debug] bDumpHudMovie and sDumpMenus: a menu's display tree, a_maxDepth below its root, into the log, on the UI thread, if it's open.
    void DumpMovie(const std::string& a_menu, int a_maxDepth);
    // [Debug] sMovieSet: once a frame, the members it names set in their open menus' movies, on the UI thread.
    void SetMovieValues();
    // [UI] sHideHudElements in the HUD's movie, on the UI thread: also after the HUD's advance, where FallUI shows its torch again. True if
    // it wrote anything, so the movie's picture is captured again.
    bool HideListedIn(Scaleform::GFx::Movie* a_hud);
    // On the UI thread: an element of an open menu's movie (a path below its root) visible and not faded right out.
    bool ElementShowing(const std::string& a_menu, const std::string& a_element);
    // [Activate] bCardPrompt: the HUD's rollover (CenterGroup_mc.RolloverWidget_mc) as the game has it now.
    struct Rollover
    {
        bool        shows = false;      // the widget showing: visible, and not faded right out
        bool        loot = false;       // the quick container (the loot list) showing, which takes its place
        bool        activate = false;   // its Activate button's ButtonVisible
        bool        play = false;       // its Play button's (a holotape's)
        std::string name, activateText, playText;   // RolloverName_tf's text, the buttons' ButtonText
        bool        lootA = false, lootX = false;   // with loot: the loot list's own buttons (QuickContainerWidget_mc's AButton, XButton):
        std::string lootAText, lootXText;           // Take, or a workbench's Craft; Transfer
        // The name's own colour transform, times the widget's: the HUD's colour, or the game's red (FallUI: name 0.93 0.33 0.21, the widget
        // white) for a lock beyond the player's skill or someone else's things. warned while it isn't the HUD's colour.
        bool        warned = false;
        float       tint[3]{ 1, 1, 1 };
    };
    // On the UI thread: false when the HUD or the widget isn't there.
    bool ReadRollover(Rollover& a_out);
    void Update();      // once a frame, on the render thread: asks the UI thread for the pieces' bounds now and then
    // As the layer is carried for the next frame's eyes: the pieces go from a_layer to a texture of their own, and a_layer keeps the rest.
    void TakePieces(ID3D11DeviceContext* a_ctx, ID3D11Device* a_device, ID3D11Texture2D* a_layer);
    void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);
}
