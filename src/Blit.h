#pragma once
// saves and restores the D3D11 state it touches: the game caches its own render state
struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Texture2D;
struct ID3D11ShaderResourceView;

namespace ngvr::blit
{
    // kept by the caller, filled by WithMips once a frame; mips stop pictures drawn small from sparkling
    struct MipCopy
    {
        ID3D11Texture2D*          tex = nullptr;
        ID3D11ShaderResourceView* srv = nullptr;
    };
    ID3D11Texture2D* WithMips(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, MipCopy& a_copy);

    bool Init(ID3D11Device* a_device);   // compiles the shaders; false (and logs) if the compiler isn't there
    // corners in clip space (x, y, z, w), strip order: top left, top right, bottom left, bottom right
    bool DrawQuad(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, const float a_corners[4][4], bool a_blend, bool a_clear, const float* a_srcRect = nullptr, float a_alpha = 1.0f, bool a_srgbEncode = false,
        const float* a_tint = nullptr, bool a_premultiplied = false);
    // grade is {share of the way to grey from 0 to 1, brightness factor}; sharpen 0 is a plain copy
    bool DrawEye(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, float a_sharpen, const float* a_grade, bool a_antialias = false);
    // sizes in the screen's half-height, as ui::Frame has them; corners are the screen's rectangle plus margin
    struct FrameLook
    {
        float aspect = 1.25f, margin = 0.12f, bulge = 0.06f, corner = 0.12f, border = 0.02f, backdrop = 0.7f;
        float colour[4]{ 0.08f, 1.0f, 0.09f, 1.0f };
        float texRect[4]{ 0, 0, 1, 1 };   // u, v at top left, then width and height: the part of a_src shown in the screen
    };
    // shape uv {u, v, width, height}: the part of the frame's quad the corners cover, for a curved panel's strip
    bool DrawFramed(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, const float a_corners[4][4], const FrameLook& a_look, const float* a_tint,
        const float* a_shapeUv = nullptr);
    bool DrawFrameLine(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_dst, const float a_corners[4][4], const FrameLook& a_look, const float* a_shapeUv = nullptr);
    // beam corners as ui::BeamCorners or sight::BeamStrip give them, far end first; colours carry strength in alpha
    struct GlowLook
    {
        bool  round = false;
        bool  ring = false;        // with round: a ring coreShare wide at the rim in core, its inside in halo
        bool  square = false;      // with ring: the ring a square's outline
        float coreShare = 0.15f;   // the core's width (a spot's: its radius) as a share of the whole
        float farShare = 0.3f;
        float halo[4]{};
        float core[4]{};
        // world d = p22 + p32/z (z in units); first person d = firstTop*(1 - firstNear/z) below firstTop
        ID3D11ShaderResourceView* depth = nullptr;
        float p22 = 1.0f, p32 = -3.0f, firstTop = 0.01f, firstNear = 1.0f, unitsPerMetre = 70.0f;
        float drawnX = 1, drawnY = 1;   // the part of the depth the eye drew, from its top left ([Debug] iDynamicResTestMode 3): the target maps onto it
    };
    bool DrawGlow(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_dst, const float a_corners[4][4], const float* a_halfWidth, const GlowLook& a_look);
    bool DrawSolid(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_dst, const float a_corners[4][4], const float a_rgba[4]);
    // premultiplied over a_dst, both already sRGB; lengths in the gun's units
    struct ScopeLook
    {
        float reticleWidth = 0.006f;           // the crosshair's thin line's half-width, a share of the field stop's radius
        float reticle[4]{ 0, 0, 0, 0.9f };
        float rimShare = 0.12f, rimDarkness = 0.85f;
        float tanField = 0.176f;               // the field stop, as a tangent at the eye
        float tanX = 0.176f, tanY = 0.176f;    // the picture's half extents as tangents at the eye
        float eye[3]{ 0, 0, 6 };               // the eye on the scope's frame: right, up, behind the eyepiece
        float radius = 1;
        float relief = 6, pupil = 1, edge = 0.75f;
        bool  screen = false;
        bool  window = false;
        float halfWidth = 1, halfHeight = 1;
        // the scope's own reticle layers, furthest first; colour multiplies the texture, alpha in a
        struct Own
        {
            ID3D11ShaderResourceView* texture = nullptr;
            float halfX = 1, halfY = 1, ahead = 0;
            float colour[4]{ 1, 1, 1, 1 };
        };
        Own   own[2];
        int   ownCount = 0;
        float ownSpread = 0.5f;
        // the overlay's clear circle, gameAperture of the picture's half, sits on the field stop
        ID3D11ShaderResourceView* game = nullptr;
        float gameAperture = 1.0f;
        float cropX = 1, cropY = 1;            // share of the picture's half width and height shown, from ScopeLogic.h's ScreenCrop
        // same encoding as GlowLook's depth; something over depthMargin units nearer hides the screen
        ID3D11ShaderResourceView* depth = nullptr;
        float p22 = 1.0f, p32 = -3.0f, firstTop = 0.01f, firstNear = 1.0f, depthMargin = 0.05f;
        float drawnX = 1, drawnY = 1;   // as GlowLook's
    };
    bool DrawScope(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, const float a_corners[4][4], const ScopeLook& a_look);
    bool Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, bool a_srgbEncode, const float* a_rect = nullptr, bool a_clear = false, bool a_blend = false, const float* a_srcRect = nullptr);
    bool DrawMax(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, bool a_clear);
    // keyed on black, alpha unread: the game draws ExamineMenu's model into render target 25 with alpha left 0
    bool DrawKeyed(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, const float* a_rect = nullptr, const float* a_srcRect = nullptr);
    // the caller keeps a_copy between calls and releases it; it's made and remade for a new size here
    bool DrawKeyedUnder(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, ID3D11Texture2D*& a_copy);
    bool DrawToldApart(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_ref, float a_shade, ID3D11Texture2D* a_dst, const float* a_rect = nullptr, const float* a_srcRect = nullptr, bool a_anyShade = false);
    // for the menus' layer, where the HUD's glow is colour with no alpha
    bool DrawPremultipliedOver(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst);
}
