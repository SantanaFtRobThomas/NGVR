#pragma once
// QuestMarkers.h - quest markers in the world ([QuestMarkers]): each eye draws a marker along the line to each of the game's floating
// markers' targets, NVVR's way, and the HUD's flat ones are left out.
#include "Headset.h"

struct ID3D11DeviceContext;
struct ID3D11Texture2D;

namespace ngvr::questmarkers
{
    // At game data, with a headset: hooks the HUD markers' update where it places each floating marker (1.11.240 only).
    void Install();
    // Game thread, each frame: [QuestMarkers] bPlayerMarker, the marker you set on the map, which the HUD never floats, from the player.
    void Update();
    // Render thread, each eye, after the overlay: the markers, on top of everything as the HUD's are.
    void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);
}
