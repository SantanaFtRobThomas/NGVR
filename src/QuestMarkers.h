#pragma once
#include "Headset.h"
#include "UiLogic.h"

#include <cstdint>
#include <string>

struct ID3D11DeviceContext;
struct ID3D11Texture2D;

namespace ngvr::questmarkers
{
    // at game data with a headset; hooks the HUD markers' update, 1.11.240 only
    void Install();
    // game thread, each frame; the map marker you set is handled here as the HUD never floats it
    void Update();
    // render thread, each eye after the overlay, drawn over everything as the HUD's markers are
    void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);

    struct Label
    {
        std::string   name, distance;
        std::uint64_t serial = 0;   // changes as the text does
        std::uint64_t key = 0;
    };
    // any thread
    bool CurrentLabel(Label& a_out);
    // render thread only
    bool LabelPose(const Frame& a_frame, float a_aspect, float a_lines, ui::PanelPose& a_out);
}
