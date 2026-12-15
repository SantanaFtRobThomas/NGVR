#pragma once
#include "Headset.h"
#include "Sight.h"

struct ID3D11DeviceContext;
struct ID3D11Texture2D;

namespace ngvr::nudgeaxes
{
    void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame);
    void DrawPointer(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame, const sight::EyeDepth& a_depth = {});
}
