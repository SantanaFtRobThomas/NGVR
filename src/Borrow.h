#pragma once
struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Texture2D;
struct ID3D11DepthStencilView;
struct ID3D11ShaderResourceView;

#include "BorrowLogic.h"

namespace ngvr::borrow
{
    // from the renderer's cache; viewProj is without the camera's position
    struct Camera
    {
        const float* viewProj = nullptr;
        const float* proj = nullptr;
        const float* pos = nullptr;
        // the game's motion-vector matrices, with position; optional: without them borrowed motion vectors stay the left eye's
        const float* current = nullptr;
        const float* posNow = nullptr;
        const float* previous = nullptr;
        const float* posThen = nullptr;
        // with the world's depth ([Stereo] bFirstPersonInWorld), left pixels nearer than fBorrowNearMetres count as first person
        bool firstInWorld = false;
        const Ball* parts = nullptr;
        int         partCount = 0;
        EyeView     view;
    };

    bool Init(ID3D11Device* a_device);
    // right after the left eye's world render; depth (R24G8), colour and motion must all be the same size
    void KeepLeft(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_depth, ID3D11Texture2D* a_colour, ID3D11Texture2D* a_motion, const Camera& a_left,
                  ID3D11Texture2D* a_highlight = nullptr, ID3D11Texture2D* a_normals = nullptr);
    // after the right eye clears its depth, once per KeepLeft; on true the caller turns the depth bounds test on
    bool MaskRight(ID3D11DeviceContext* a_ctx, ID3D11DepthStencilView* a_dsv, const Camera& a_right);
    // after the right eye's world render and before image-space, with the depth bounds test off
    void FinishRight(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_depth, ID3D11Texture2D* a_colour, ID3D11Texture2D* a_motion,
                     ID3D11Texture2D* a_highlight = nullptr);
    // [Stereo] bBorrowBeforeForward runs KeepLeft and FinishRight before the forward stage, so the highlight goes separately at each world's end
    void KeepLeftHighlight(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_highlight);
    void FinishRightHighlight(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_highlight);
    // between MaskRight and FinishRight with depth bounds off; the game's AO is a compute pass depth bounds can't mask
    bool AoDepth(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_depth, bool a_fill);
    // with AoDepth's fill, before the AO; not undone: FinishRight rewrites the motion and nothing after the AO draws them
    bool AoInputs(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_normals, ID3D11Texture2D* a_motion);
    // right after KeepLeft; a_target is 1.11.240's render target 24, read by the forward stage's water; FillWater before FinishRight
    void KeepLeftWater(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_target);
    bool FillWater(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_target);
    // 2 marks a pixel the right eye drew for itself; null before the first mask
    ID3D11Texture2D* BorrowedDepth();
    // only between MaskRight and FinishRight, and null unless a mask was drawn this eye
    ID3D11ShaderResourceView* BorrowedView();
    // the last mask's first-person zone; edgeFirst after edgeLast means no edge strip
    struct ZoneInfo
    {
        int left = 0, right = 0, rows = 0;
        int edgeFirst = 1, edgeLast = 0;
    };
    ZoneInfo LastZone();
}
