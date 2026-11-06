#pragma once
// Menu.h - NGVR's own menu in the headset ([Menu]), for its settings while the game runs. Dear ImGui draws it into a picture of its own,
// which hangs in the room where it opened and is worked by the laser. One page so far, Quick: the switches that change most how the
// game plays, recentring, adjusting the drawn weapon's grip, and saving the changes into NGVR.ini.
#include "Headset.h"

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Texture2D;

namespace ngvr::menu
{
    // Opens it ahead of the head, or closes it: the hold in Hands.cpp. It won't open over the game's panel.
    void Toggle();
    bool IsOpen();   // any thread
    // Once a frame at Present, on the render thread, with the pose the eyes were drawn from: the laser, the buttons and ImGui's frame,
    // drawn into the menu's picture. ImGui starts the first time the menu opens.
    void Update(ID3D11Device* a_device, ID3D11DeviceContext* a_ctx, const Frame& a_frame);
    // The picture and the laser over one eye, after everything else, with the same pose.
    void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);
}
