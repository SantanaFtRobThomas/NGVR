#pragma once
// parts of the game's sky meshes write 2-3x the camera's motion, so DLSS smeared stars; the sky is at infinity
struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Texture2D;

namespace ngvr::skymotion
{
    // matrix row major for row vectors, as Streamline's clipToPrevClip; motion R16G16 previous less current, in fractions of the drawn picture
    bool Apply(ID3D11Device* a_device, ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_motion, ID3D11Texture2D* a_depth, const float* a_clipToPrev,
        unsigned a_drawnW, unsigned a_drawnH, bool a_depthInverted);
}
