// sPixelTrace stalls on the GPU for each draw of the traced frame, so only for finding what paints what
#pragma once

struct ID3D11Device;
struct ID3D11DeviceContext;

namespace ngvr::pixeltrace
{
    void Install(ID3D11Device* a_device, ID3D11DeviceContext* a_context);
    void EyeBegin(int a_eye, bool a_dumpFrame, unsigned a_width, unsigned a_height);   // on the render thread; the eye's size, the main depth's
    void EyeEnd(int a_eye);
    void ImagespaceEnd(int a_eye);
}
