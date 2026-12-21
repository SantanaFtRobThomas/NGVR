#pragma once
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
    void DumpMovie(const std::string& a_menu, int a_maxDepth);
    void SetMovieValues();
    // on the UI thread, also after the HUD's advance, where FallUI shows its torch again
    bool HideListedIn(Scaleform::GFx::Movie* a_hud);
    // on the UI thread, after the HUD's advance; true when it wrote into the movie
    bool KeepFaded(Scaleform::GFx::Movie* a_hud);
    // on the UI thread
    bool ElementShowing(const std::string& a_menu, const std::string& a_element);
    struct Rollover
    {
        bool        shows = false;
        bool        loot = false;
        bool        activate = false;
        bool        play = false;
        std::string name, activateText, playText;
        bool        lootA = false, lootX = false;
        std::string lootAText, lootXText;
        // set for any colour but the HUD's: the game's red marks a lock beyond skill or someone else's things
        bool        warned = false;
        float       tint[3]{ 1, 1, 1 };
    };
    // on the UI thread
    bool ReadRollover(Rollover& a_out);
    void Update();      // once a frame, on the render thread: asks the UI thread for the pieces' bounds now and then
    // as the layer is carried for the next frame's eyes; cuts the pieces out of a_layer
    void TakePieces(ID3D11DeviceContext* a_ctx, ID3D11Device* a_device, ID3D11Texture2D* a_layer);
    void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);
}
