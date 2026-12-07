#pragma once
// Blit.h - draws one texture into another through a fullscreen triangle: format conversion (the game's R11G11B10
// float world into RGBA8 for the headset), gamma encoding and resizing. Saves and restores the D3D11 context state it
// touches, since the game caches its own render state and never expects anyone else to draw.
struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Texture2D;
struct ID3D11ShaderResourceView;

namespace ngvr::blit
{
    // A texture's picture with a mipmap chain under it, so what's drawn smaller than its own size doesn't sparkle. Filled by WithMips,
    // once a frame, and kept by the caller. [UI] bUiMips, fUiMipBias.
    struct MipCopy
    {
        ID3D11Texture2D*          tex = nullptr;
        ID3D11ShaderResourceView* srv = nullptr;
    };
    // a_src copied into a_copy and its chain rebuilt: returns what to draw, which is a_src itself if there's to be no chain.
    ID3D11Texture2D* WithMips(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, MipCopy& a_copy);

    bool Init(ID3D11Device* a_device);   // compiles the shaders; false (and logs) if the compiler isn't there
    // a_srgbEncode: write sRGB-encoded 8-bit values from linear input (for ColorSpace_Gamma submission).
    // a_rect: destination rectangle {x, y, w, h} in pixels, the whole target when null; a_clear paints the target
    // black first (for letterboxing).
    // a_blend: alpha-blend the source over the destination (straight alpha) instead of replacing it.
    // a_srcRect: the part of the source to draw, {x, y, w, h} in pixels; the whole texture when null.
    // Corners in clip space (x, y, z, w), in triangle strip order: top left, top right, bottom left, bottom right.
    // a_srcRect: the part of the source to draw, in pixels, the whole texture when null. a_alpha: the source's alpha times this. a_srgbEncode as for Draw.
    // a_premultiplied, with a_blend: the source's colour already carries its alpha (ImGui's picture over a clear target), so it's added
    // over the destination rather than multiplied by its alpha again, which drew it darker.
    bool DrawQuad(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, const float a_corners[4][4], bool a_blend, bool a_clear, const float* a_srcRect = nullptr, float a_alpha = 1.0f, bool a_srgbEncode = false,
        const float* a_tint = nullptr, bool a_premultiplied = false);
    // a_src into a_dst, the same size, sRGB encoded and sharpened: a_amount from just over 0 to 1. [Stereo] fSharpen.
    bool DrawSharpened(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, float a_amount);
    // The eye's picture into a_dst as DrawSharpened has it (a plain sRGB copy with a_sharpen 0), and a_grade, when there is one, {a share
    // of the way to its grey from 0 to 1, a brightness to times it by}: [Camera] fDeathGreySeconds.
    // a_antialias: PSAntialias ([Stereo] bEdgeAntialias), edges smoothed and the rest sharpened by a_sharpen.
    bool DrawEye(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, float a_sharpen, const float* a_grade, bool a_antialias = false);
    // The Pip-Boy's screen in FO4VR's frame ([Pipboy] bFrame): a rounded screen whose sides bow out a little, outlined in a_look.colour,
    // its black a_look.backdrop dark over the world. Sizes in the screen's half-height, as ui::Frame has them; a_corners are the frame's
    // quad, the screen's rectangle with a_look.margin round it. a_tint as for DrawQuad.
    struct FrameLook
    {
        float aspect = 1.25f, margin = 0.12f, bulge = 0.06f, corner = 0.12f, border = 0.02f, backdrop = 0.7f;
        float colour[4]{ 0.08f, 1.0f, 0.09f, 1.0f };
        float texRect[4]{ 0, 0, 1, 1 };   // the part of a_src shown in the screen: its u and v at the top left, then its width and height
    };
    // a_shapeUv: a_corners are this part of the frame's quad, {u, v, width, height} (a strip of a curved panel); the whole when null.
    bool DrawFramed(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, const float a_corners[4][4], const FrameLook& a_look, const float* a_tint,
        const float* a_shapeUv = nullptr);
    // [UI] bMenuFrame: the same frame with no picture, for a menu drawn over it after: the outline in a_look.colour, and inside it black
    // a_look.backdrop dark over what's there.
    bool DrawFrameLine(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_dst, const float a_corners[4][4], const FrameLook& a_look, const float* a_shapeUv = nullptr);
    // A laser's light ([Sight] bGlow), after NVVR's: added to what's behind it, but for the middle, which covers it. A beam runs
    // along the quad (corners as ui::BeamCorners or sight::BeamStrip give them, the far end first): soft across, its halo fading to
    // a_look.farShare at the far end. a_look.round: a spot, soft from a bright middle out. halo, core: colours with their strength in alpha.
    // a_halfWidth: each corner's end's half-width, so the profile stays even across a strip whose ends differ; null for a square.
    struct GlowLook
    {
        bool  round = false;
        bool  ring = false;        // with round: a ring coreShare wide at the rim in core, its inside in halo (each's strength its alpha), over
        bool  square = false;      // with ring: the ring a square's outline
        float coreShare = 0.15f;   // the core's width (a spot's: its radius) as a share of the whole
        float farShare = 0.3f;
        float halo[4]{};
        float core[4]{};
        // The eye's own depth, to hide what's behind the gun, the hands or the world ([Sight] bDepthTest). Null: drawn over all.
        // How the game wrote it: the world as d = p22 + p32 / z, z in units along the view; the first-person pass in [0, firstTop)
        // as d = firstTop * (1 - firstNear / z). unitsPerMetre turns those into the metres the corners are in.
        ID3D11ShaderResourceView* depth = nullptr;
        float p22 = 1.0f, p32 = -3.0f, firstTop = 0.01f, firstNear = 1.0f, unitsPerMetre = 70.0f;
        float drawnX = 1, drawnY = 1;   // the part of the depth the eye drew, from its top left ([Debug] iDynamicResTestMode 3): the target maps onto it
    };
    bool DrawGlow(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_dst, const float a_corners[4][4], const float* a_halfWidth, const GlowLook& a_look);
    bool DrawSolid(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_dst, const float a_corners[4][4], const float a_rgba[4]);
    // [Scope] bDraw: the scope's picture on its eyepiece. a_src through the circle inside a_corners, its rim darkened, a duplex crosshair
    // drawn over it: thin out to half the radius, three times as thick beyond. Premultiplied over a_dst. Both are already sRGB.
    // reticleWidth: the thin line's width as a share of the picture's width; reticle: its colour, strength in alpha; rimShare: the
    // darkened ring's share of the radius; rimDarkness: how dark its edge gets, 0 to 1.
    // [Scope] bDraw: the scope's picture on its eyepiece as an eye sees it, ScopeLogic.h's SampleDisc. Lengths in the gun's units.
    struct ScopeLook
    {
        float reticleWidth = 0.006f;           // the crosshair's thin line's half-width, a share of the field stop's radius
        float reticle[4]{ 0, 0, 0, 0.9f };
        float rimShare = 0.12f, rimDarkness = 0.85f;
        float tanField = 0.176f;               // the field stop, as a tangent at the eye
        float tanX = 0.176f, tanY = 0.176f;    // the picture's half extents as tangents at the eye
        float eye[3]{ 0, 0, 6 };               // the eye on the scope's frame: right, up, behind the eyepiece
        float radius = 1;                      // the eyepiece's disc
        float relief = 6, pupil = 1, edge = 0.75f;   // the exit pupil: how far behind the eyepiece, its radius, its edge's width
        bool  screen = false;                  // [Scope] sScreenShapes: the quad is a recon screen, the picture filling it as a display
        bool  window = false;                  // [Scope] sEyepieces' five numbers: the quad is a sight's window, halfWidth by halfHeight, with
        float halfWidth = 1, halfHeight = 1;   // no field stop but the picture's own edge, and no rim
        // [Scope] sReticleShapes: the scope's own reticle in place of the crosshair, up to two layers, the furthest first: its texture as
        // the game samples it, its half sizes and how far in front of the eyepiece (ScopeLogic.h's SampleReticle), and the colour its
        // texture is multiplied by, alpha in a.
        struct Own
        {
            ID3D11ShaderResourceView* texture = nullptr;
            float halfX = 1, halfY = 1, ahead = 0;
            float colour[4]{ 1, 1, 1, 1 };
        };
        Own   own[2];
        int   ownCount = 0;
        float ownSpread = 0.5f;                // [Scope] fReticleSpreadPixels: each pixel the strongest of those within this many pixels
        // [Scope] bGameReticle: the game's scope overlay's picture (Stereo.cpp's, with mipmaps), its clear circle on the field stop,
        // gameAperture of the picture's half ([Scope] fGameReticleAperture). nullptr: none.
        ID3D11ShaderResourceView* game = nullptr;
        float gameAperture = 1.0f;
        float cropX = 1, cropY = 1;            // and how much of the picture's half width and height it shows (ScopeLogic.h's ScreenCrop)
        // [Scope] bScreenDepth: a screen hidden where the eye's depth has something more than depthMargin units nearer, as GlowLook's
        // depth. Null: drawn over all.
        ID3D11ShaderResourceView* depth = nullptr;
        float p22 = 1.0f, p32 = -3.0f, firstTop = 0.01f, firstNear = 1.0f, depthMargin = 0.05f;
        float drawnX = 1, drawnY = 1;   // as GlowLook's
    };
    bool DrawScope(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, const float a_corners[4][4], const ScopeLook& a_look);
    bool Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, bool a_srgbEncode, const float* a_rect = nullptr, bool a_clear = false, bool a_blend = false, const float* a_srcRect = nullptr);
    // a_src onto a_dst, each channel (alpha too) the larger of the two: pictures of one still thing, some of them empty, made one.
    // a_clear: a_dst cleared to nothing first. The whole of each.
    bool DrawMax(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, bool a_clear);
    // a_src over a_dst, solid wherever a_src isn't black and clear where it is, its alpha unread: for a target the game clears to black
    // and draws a model into with its alpha left at 0 (ExamineMenu's in render target 25). a_rect and a_srcRect as for Draw.
    bool DrawKeyed(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, const float* a_rect = nullptr, const float* a_srcRect = nullptr);
    // As DrawKeyed over the whole target, but under what a_dst already has, taken as straight alpha: a_dst's own colour stays over the
    // model by its alpha, as the flat screen draws its UI over the model. a_copy is a copy of a_dst kept between calls (made, and
    // remade for a new size, here; the caller releases it).
    bool DrawKeyedUnder(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, ID3D11Texture2D*& a_copy);
    // a_src written over a_dst (colour and alpha, no blending), solid where it differs from a_ref, a picture of its size, at a_shade of its
    // brightness, and black at 1 - a_shade where it doesn't: the flat screen against the world before its UI leaves the UI and the
    // shade a backdrop put over the world (the console's halves it). a_rect and a_srcRect as for Draw. a_anyShade: any even darkening
    // from a_shade to none is the backdrop's too, black at its own share (a backdrop's soft edge).
    bool DrawToldApart(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_ref, float a_shade, ID3D11Texture2D* a_dst, const float* a_rect = nullptr, const float* a_srcRect = nullptr, bool a_anyShade = false);
    // a_src, whose colour already carries its alpha, over a_dst the same way, the whole of each ([UI] bMenuTurns: the menus' layer, where
    // the HUD's glow is colour with no alpha).
    bool DrawPremultipliedOver(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst);
}
