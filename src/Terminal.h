#pragma once
#include "Headset.h"
#include "MathLogic.h"

#include <string>

struct ID3D11DeviceContext;
struct ID3D11Texture2D;

namespace ngvr::terminal
{
    // once a presented frame, before the panel's own decision (Stereo.cpp's Present)
    void Update(const Frame& a_frame);
    // any thread
    bool OnMonitor();
    // any thread
    bool Projected();
    std::string WorldMenus(const std::string& a_list);
    // that hand's trigger must not reach the game as the pad's; -1 for none
    int ClickHand();
    bool LaserShows();
    // u, v 0 to 1 from the top left; tracking space out, for the harness's aim (sFakeInput's RG)
    bool PicturePoint(float a_u, float a_v, math::Vec3& a_track);
    // after Update
    void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);
}
