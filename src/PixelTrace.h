// PixelTrace.h - [Debug] sPixelTrace: follows one pixel through one eye of one frame and logs every draw that changes its colour or depth.
// It stalls on the GPU for each draw of that frame, so it's only for finding what paints what.
#pragma once

struct ID3D11Device;
struct ID3D11DeviceContext;

namespace ngvr::pixeltrace
{
    void Install(ID3D11Device* a_device, ID3D11DeviceContext* a_context);   // reads the setting; nothing happens unless it's set
    void EyeBegin(int a_eye);                                               // on the render thread
    void EyeEnd(int a_eye);
}
