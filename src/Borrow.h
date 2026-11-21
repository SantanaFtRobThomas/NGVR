#pragma once
// Borrow.h - [Stereo] bBorrowRightEye: the right eye takes from the left eye the pixels the left eye saw, and draws only the rest.
//
// After the left eye's world, its depth is kept. When the right eye clears its depth, every left pixel is moved by its depth to where
// the right eye sees it (BorrowLogic.h has the sums), and the right eye's depth is set to the near plane where one lands, so its world
// draws skip those pixels. The left eye's first person isn't moved, and a zone round where the right eye's could be is never borrowed.
// The caller finds the game's textures and matrices, and turns the depth bounds test on and off. Plain D3D11; it saves and restores the
// context state it touches.
struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Texture2D;
struct ID3D11DepthStencilView;
struct ID3D11ShaderResourceView;

#include "BorrowLogic.h"

namespace ngvr::borrow
{
    // An eye's camera, from the renderer's cache: the view-projection without the camera's position, the projection, and the position.
    struct Camera
    {
        const float* viewProj = nullptr;
        const float* proj = nullptr;
        const float* pos = nullptr;
        // What the game works the motion vectors out from: this frame's view-projection with its position, and the eye's last frame's
        // with its. Optional: without them the right eye's borrowed motion vectors are the left eye's, uncorrected.
        const float* current = nullptr;
        const float* posNow = nullptr;
        const float* previous = nullptr;
        const float* posThen = nullptr;
        // The first person was drawn with the world's depth ([Stereo] bFirstPersonInWorld), not under fBorrowFirstPersonDepth: then the
        // left eye's pixels nearer than fBorrowNearMetres count as it.
        bool firstInWorld = false;
        // [Stereo] bBorrowEdgeParts: the hands, forearms and what's held, as balls where they're drawn, and the right eye's first-person
        // camera they're drawn from. None without the setting.
        const Ball* parts = nullptr;
        int         partCount = 0;
        EyeView     view;
    };

    bool Init(ID3D11Device* a_device);   // compiles the shaders; false (and logs) if it can't
    // Right after the left eye's world render: keeps its depth (R24G8), lit colour and motion vectors, all the same size, and its camera.
    // a_highlight, the game's highlight mask ([Stereo] bBorrowHighlight; null for none), is kept too when it's that size.
    // a_normals, the G-buffer's normals ([Stereo] bBorrowAoNormals; null for none), too, for AoInputs.
    void KeepLeft(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_depth, ID3D11Texture2D* a_colour, ID3D11Texture2D* a_motion, const Camera& a_left,
                  ID3D11Texture2D* a_highlight = nullptr, ID3D11Texture2D* a_normals = nullptr);
    // When the right eye has cleared its depth, through a_dsv on that same texture: the mask. True if it was drawn, and the depth bounds
    // test is then the caller's to turn on. Uses up what KeepLeft kept.
    bool MaskRight(ID3D11DeviceContext* a_ctx, ID3D11DepthStencilView* a_dsv, const Camera& a_right);
    // After the right eye's world render, before image-space, with the depth bounds test off: into every borrowed pixel, the left eye's colour
    // and motion vectors from where it saw that pixel, and the depth it was borrowed at. With [Debug] bBorrowShowMask they're tinted after.
    // With a_highlight, the left eye's highlight mask, kept by KeepLeft, goes into it the same way.
    void FinishRight(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_depth, ID3D11Texture2D* a_colour, ID3D11Texture2D* a_motion,
                     ID3D11Texture2D* a_highlight = nullptr);
    // [Stereo] bBorrowBeforeForward: with KeepLeft and FinishRight run before the forward stage with no highlight, the left eye's highlight
    // mask kept at the end of its world, and composed into the right eye's at the end of its own.
    void KeepLeftHighlight(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_highlight);
    void FinishRightHighlight(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_highlight);
    // [Stereo] bBorrowAoDepth. Between MaskRight and FinishRight: a_fill puts the depth borrowed at each borrowed pixel into a_depth (the
    // texture the mask went into), for the game's AO, a compute pass the depth bounds test can't mask, which read the near plane there;
    // !a_fill puts the near plane back. Depth only, stencil untouched. The depth bounds test must be off. False if no mask was drawn this eye.
    bool AoDepth(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_depth, bool a_fill);
    // [Stereo] bBorrowAoNormals. With AoDepth's fill, before the AO: the left eye's normals (kept by KeepLeft) and motion vectors into
    // a_normals and a_motion at every borrowed pixel, from where the left eye saw it. Left in: FinishRight writes the same motion there later,
    // and nothing after the AO draws the borrowed pixels. False if there was no mask or no normals kept.
    bool AoInputs(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_normals, ID3D11Texture2D* a_motion);
    // [Stereo] bBorrowWaterTarget, with bBorrowBeforeForward. Right after KeepLeft: the left eye's a_target (1.11.240's render target 24,
    // which the forward stage's water reads) kept. Then in the right eye, before FinishRight: FillWater puts it into the right eye's
    // a_target at every borrowed pixel, from where the left eye saw it. False if there was no mask this eye or nothing kept.
    void KeepLeftWater(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_target);
    bool FillWater(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_target);
    // The depth the right eye borrowed at each pixel, R32 float, 2 where it drew for itself; null before the first mask. For the log.
    ID3D11Texture2D* BorrowedDepth();
    // A view of it, if a mask was drawn this eye; else null. For [Stereo] bAoDepthView, between MaskRight and FinishRight.
    ID3D11ShaderResourceView* BorrowedView();
    // Whether a mask was drawn this eye.
    bool MaskedThisEye();
    // The first person's zone in the last mask: what was added to the left eye's first person's leftmost and rightmost columns, and how
    // many rows either side it was widened by; and the rows bBorrowEdgeParts kept the strip past the edge in, the first after the last for none.
    struct ZoneInfo
    {
        int left = 0, right = 0, rows = 0;
        int edgeFirst = 1, edgeLast = 0;
    };
    ZoneInfo LastZone();
}
