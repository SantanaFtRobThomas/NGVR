#include "Borrow.h"
#include "BorrowLogic.h"
#include "Config.h"
#include "MathLogic.h"
#include "SavedDraw.h"

#include <d3d11.h>
#include "ShaderCompile.h"
#include <d3dcompiler.h>
#undef ERROR

namespace ngvr::borrow
{
    namespace
    {
        using d3d::SavedDraw;
        const char* kHlsl = R"(
cbuffer Borrow : register(b0)
{
    float4 r0, r1, r2, r3;   // the left eye's clip space to the right eye's, as rows, for row vectors
    float4 l0, l1, l2, l3;   // and back
    float4 size;             // the eye's width and height in pixels, and their reciprocals
    float4 opts;             // x: depth under this is the first person; y: crack tolerance; z: the tint's alpha; w: crack width in pixels
    int4   zone;             // x, y: added to the left eye's first person's leftmost and rightmost columns; z: rows either side; w: 1 for bBorrowEdgeZone
    float4 projR;            // the right eye's P22, P32 and P23, for distances
    float4 cr0, cr1, cr2, cr3;   // the right eye's clip space to where the motion vectors put a point now, in the right eye
    float4 pr0, pr1, pr2, pr3;   // and a frame ago
    float4 cl0, cl1, cl2, cl3;   // the same for the left eye
    float4 pl0, pl1, pl2, pl3;
    float4 motionFix;            // x: 1 to correct the left eye's motion vectors for the right eye; y: 1 to leave the sky to the right eye
    int4   edge;                 // x, y: the first and last row in which the right eye's own first person reaches past the left eye's right edge
};

Texture2D<float>  leftDepth  : register(t0);
Texture2D<uint>   splatIn    : register(t1);
Buffer<int>       zoneIn     : register(t2);
Texture2D<float>  borrowedIn : register(t3);
RWTexture2D<uint> splat      : register(u0);   // per right pixel: the least depth of the left pixels that land on it, as uint; all ones for none
RWBuffer<uint>    rows       : register(u1);   // per row of the left eye: its first person's leftmost column, and width - 1 - its rightmost
RWBuffer<int>     zoneOut    : register(u2);   // per row of the right eye: the first and last column it draws for its first person

float4 Mul(float4 v, float4 a, float4 b, float4 c, float4 d) { return v.x * a + v.y * b + v.z * c + v.w * d; }

// One thread per left pixel: where it lands in the right eye, at what depth.
[numthreads(8, 8, 1)]
void CSSplat(uint3 id : SV_DispatchThreadID)
{
    uint w = (uint)size.x, h = (uint)size.y;
    if (id.x >= w || id.y >= h) return;
    float d = leftDepth.Load(int3(id.xy, 0));
    if (d < opts.x) {
        InterlockedMin(rows[id.y * 2], id.x);
        InterlockedMin(rows[id.y * 2 + 1], w - 1 - id.x);
        return;
    }
    if (motionFix.y > 0 && d >= 1) return;   // [Stereo] bBorrowBeforeForwardOwnSky: nothing drawn here yet, the sky comes in the forward stage
    float4 c = float4((id.x + 0.5) * size.z * 2 - 1, 1 - (id.y + 0.5) * size.w * 2, d, 1);
    float4 r = Mul(c, r0, r1, r2, r3);
    if (r.w <= 0) return;
    float2 n = r.xy / r.w;
    int2 p = int2(floor(float2(n.x + 1, 1 - n.y) * 0.5 * size.xy));
    if (p.x < 0 || p.y < 0 || p.x >= (int)w || p.y >= (int)h) return;
    uint old;
    InterlockedMin(splat[p], asuint(saturate(r.z / r.w)), old);
}

// One thread per row: the columns the right eye keeps for its own first person, from the left eye's in the rows round it.
[numthreads(64, 1, 1)]
void CSZone(uint3 id : SV_DispatchThreadID)
{
    int w = (int)size.x, h = (int)size.y, y = (int)id.x;
    if (y >= h) return;
    int lo = w, hi = -1;
    for (int k = max(0, y - zone.z); k <= min(h - 1, y + zone.z); ++k) {
        uint a = rows[k * 2], b = rows[k * 2 + 1];
        if (a != 0xffffffff) { lo = min(lo, (int)a); hi = max(hi, w - 1 - (int)b); }
    }
    // [Stereo] bBorrowEdgeZone. The left eye's first person leaving its view by its right edge goes on past it, where the left eye can't
    // see it, in the rows below: a forearm coming up from the bottom right. The right eye sees that far past the edge, so from the first
    // row where it touches the edge, less the rows either side, every row down keeps for the right eye the strip past it. Without it the
    // left eye's world behind the arm was borrowed there, over the right eye's own arm, along the zone's steps (play-test item 24, ex12).
    if (zone.w != 0) {
        int top = h;
        for (int r = 0; r < h; ++r)
            if (rows[r * 2] != 0xffffffff && rows[r * 2 + 1] == 0) { top = r; break; }
        if (y >= top - zone.z) { lo = min(lo, w - 1); hi = max(hi, w - 1); }
    }
    // [Stereo] bBorrowEdgeParts. The same strip in the rows where the right eye's own hands, forearms or what's held reach it, found from
    // where they're drawn: a blade held up and out to the right goes past the left eye's edge in rows the left eye's first person doesn't
    // reach, and was cut off there in the right eye by the left eye's world.
    if (y >= edge.x && y <= edge.y) { lo = min(lo, w - 1); hi = max(hi, w - 1); }
    bool any = hi >= 0;
    zoneOut[y * 2] = any ? lo + zone.x : 1;        // none: the first after the last
    zoneOut[y * 2 + 1] = any ? hi + zone.y : 0;
}

float4 VSMain(uint id : SV_VertexID) : SV_Position
{
    float2 uv = float2((id << 1) & 2, id & 2);
    return float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);
}

float SplatAt(int2 p)
{
    if (p.x < 0 || p.x >= (int)size.x) return -1;
    uint u = splatIn.Load(int3(p, 0));
    return u == 0xffffffff ? -1 : asfloat(u);
}

float Distance(float d) { return projR.y / (d * projR.z - projR.x); }

// The depth the right eye borrows at p, or -1 where it draws for itself.
float Borrowed(int2 p)
{
    if (p.x >= zoneIn[p.y * 2] && p.x <= zoneIn[p.y * 2 + 1]) return -1;
    float d = SplatAt(p);
    if (d >= 0) return d;
    // A gap no left pixel landed in: a crack in one surface if both sides are close in depth, else the edge of something.
    int gap = (int)opts.w;
    float a = -1, b = -1;
    int ka = 0, kb = 0;
    [loop] for (int i = 1; i <= gap && a < 0; ++i) { a = SplatAt(p - int2(i, 0)); ka = i; }
    [loop] for (int j = 1; j <= gap && b < 0; ++j) { b = SplatAt(p + int2(j, 0)); kb = j; }
    if (a < 0 || b < 0 || ka + kb - 1 > gap) return -1;
    if (a >= 1 || b >= 1) return a >= 1 && b >= 1 ? 1 : -1;
    float za = Distance(a), zb = Distance(b);
    if (abs(za - zb) > opts.y * min(za, zb)) return -1;
    return lerp(a, b, ka / float(ka + kb));
}

struct MaskOut { float borrowed : SV_Target; float depth : SV_Depth; };
MaskOut PSMask(float4 pos : SV_Position)
{
    float d = Borrowed(int2(pos.xy));
    if (d < 0) discard;
    MaskOut o;
    o.borrowed = d;
    o.depth = 0;
    return o;
}

Texture2D<float4> leftColour : register(t4);
Texture2D<float4> leftMotion : register(t5);
SamplerState      smooth     : register(s0);
SamplerState      nearest    : register(s1);

float2 Uv(float4 c) { return float2(c.x / c.w + 1, 1 - c.y / c.w) * 0.5; }

// Each borrowed pixel back to where the left eye saw it: its colour there, blended between the four nearest, and its motion, the nearest's,
// so motion isn't mixed across an edge. And the depth it was borrowed at, for image-space and DLSS.
// The left eye's motion vector is where the point was a frame ago less where it is, in the left eye. The right eye's differs where the eyes
// moving apart in the world shows: a near point when the head moves. So the camera's share of each is worked out for the point, and the
// right's put in place of the left's; what the point itself did (a walking NPC) stays as the left eye saw it.
struct ComposeOut { float4 colour : SV_Target0; float4 motion : SV_Target1; float depth : SV_Depth; };
float4 MotionAt(float4 c, float2 uv)
{
    float4 m = leftMotion.SampleLevel(nearest, uv, 0);
    if (motionFix.x > 0) {
        float4 nowR = Mul(c, cr0, cr1, cr2, cr3), thenR = Mul(c, pr0, pr1, pr2, pr3);
        float4 nowL = Mul(c, cl0, cl1, cl2, cl3), thenL = Mul(c, pl0, pl1, pl2, pl3);
        if (min(min(nowR.w, thenR.w), min(nowL.w, thenL.w)) > 1e-6)
            m.xy += (Uv(thenR) - Uv(nowR)) - (Uv(thenL) - Uv(nowL));
    }
    return m;
}
ComposeOut PSCompose(float4 pos : SV_Position)
{
    float d = borrowedIn.Load(int3(pos.xy, 0));
    if (d > 1.5) discard;
    float4 c = float4(pos.x * size.z * 2 - 1, 1 - pos.y * size.w * 2, d, 1);
    float4 l = Mul(c, l0, l1, l2, l3);
    float2 uv = float2(l.x / l.w + 1, 1 - l.y / l.w) * 0.5;
    ComposeOut o;
    o.colour = leftColour.SampleLevel(smooth, uv, 0);
    o.motion = MotionAt(c, uv);
    o.depth = d;
    return o;
}

// [Stereo] bBorrowAoNormals: before the right eye's AO, the left eye's normals and motion at each borrowed pixel, the nearest texel's. The AO
// reads both beside the depth, and found nothing drawn there: dark at every borrowed pixel, which its blur spread into the right eye's own
// pixels beside them (lk30, lk31).
Texture2D<float4> leftNormals : register(t7);
struct AoInputsOut { float4 normal : SV_Target0; float4 motion : SV_Target1; };
AoInputsOut PSAoInputs(float4 pos : SV_Position)
{
    float d = borrowedIn.Load(int3(pos.xy, 0));
    if (d > 1.5) discard;
    float4 c = float4(pos.x * size.z * 2 - 1, 1 - pos.y * size.w * 2, d, 1);
    float2 uv = Uv(Mul(c, l0, l1, l2, l3));
    AoInputsOut o;
    o.normal = leftNormals.SampleLevel(nearest, uv, 0);
    o.motion = MotionAt(c, uv);
    return o;
}

// [Stereo] bBorrowWaterTarget: before the right eye's forward stage, the left eye's render target 24 (1.11.240) at each borrowed pixel,
// the nearest texel to where the left eye saw it. The forward stage's water reads it (slot 11), and found nothing drawn there: it bent
// nothing under it, the riverbed sharp in the right eye only (21b; bft24).
Texture2D<float4> leftWater : register(t8);
float4 PSFillWater(float4 pos : SV_Position) : SV_Target
{
    float d = borrowedIn.Load(int3(pos.xy, 0));
    if (d > 1.5) discard;
    float4 c = float4(pos.x * size.z * 2 - 1, 1 - pos.y * size.w * 2, d, 1);
    return leftWater.SampleLevel(nearest, Uv(Mul(c, l0, l1, l2, l3)), 0);
}

// [Stereo] bBorrowHighlight: the left eye's highlight mask from where it saw each borrowed pixel, the nearest texel, as the motion is.
Texture2D<float4> leftHighlight : register(t6);
float4 PSComposeHighlight(float4 pos : SV_Position) : SV_Target
{
    float d = borrowedIn.Load(int3(pos.xy, 0));
    if (d > 1.5) discard;
    float4 l = Mul(float4(pos.x * size.z * 2 - 1, 1 - pos.y * size.w * 2, d, 1), l0, l1, l2, l3);
    return leftHighlight.SampleLevel(nearest, Uv(l), 0);
}

// [Stereo] bBorrowAoDepth: the depth borrowed at each borrowed pixel into the right eye's depth, for the game's AO pass, and the near plane back
// after it, as PSMask left it.
float PSAoFill(float4 pos : SV_Position) : SV_Depth
{
    float d = borrowedIn.Load(int3(pos.xy, 0));
    if (d > 1.5) discard;
    return d;
}
float PSAoUnfill(float4 pos : SV_Position) : SV_Depth
{
    if (borrowedIn.Load(int3(pos.xy, 0)) > 1.5) discard;
    return 0;
}

float4 PSTint(float4 pos : SV_Position) : SV_Target
{
    if (borrowedIn.Load(int3(pos.xy, 0)) > 1.5) discard;
    return float4(1, 0, 1, opts.z);
}
)";

        struct Constants
        {
            float toRight[16];
            float toLeft[16];
            float size[4];
            float opts[4];
            int   zone[4];
            float projR[4];
            float nowR[16], thenR[16], nowL[16], thenL[16];
            float motionFix[4];
            int   edge[4];
        };
        static_assert(sizeof(Constants) % 16 == 0);

        template <class T> void Drop(T*& a_p) { if (a_p) { a_p->Release(); a_p = nullptr; } }

        ID3D11Device*            g_device = nullptr;
        ID3D11ComputeShader*     g_csSplat = nullptr;
        ID3D11ComputeShader*     g_csZone = nullptr;
        ID3D11VertexShader*      g_vs = nullptr;
        ID3D11PixelShader*       g_psMask = nullptr;
        ID3D11PixelShader*       g_psTint = nullptr;
        ID3D11PixelShader*       g_psCompose = nullptr;
        ID3D11PixelShader*       g_psAoFill = nullptr;     // [Stereo] bBorrowAoDepth
        ID3D11PixelShader*       g_psAoUnfill = nullptr;
        ID3D11PixelShader*       g_psAoInputs = nullptr;   // [Stereo] bBorrowAoNormals
        ID3D11PixelShader*       g_psFillWater = nullptr;  // [Stereo] bBorrowWaterTarget
        ID3D11PixelShader*       g_psHighlight = nullptr;
        ID3D11SamplerState*      g_samplers[2]{};   // linear and point, clamped
        ID3D11Buffer*            g_cb = nullptr;
        ID3D11RasterizerState*   g_raster = nullptr;
        ID3D11DepthStencilState* g_depthWrite = nullptr;   // writes depth everywhere drawn, no stencil
        ID3D11DepthStencilState* g_depthWriteStencil = nullptr;   // and the stencil, the reference's ([Debug] iBorrowStencilTest)
        ID3D11DepthStencilState* g_depthOff = nullptr;
        ID3D11BlendState*        g_blendOff = nullptr;
        ID3D11BlendState*        g_blendTint = nullptr;
        bool                     g_ready = false;
        bool                     g_failed = false;

        // Sized to the world's render size.
        UINT                       g_w = 0, g_h = 0;
        ID3D11Texture2D*           g_leftDepth = nullptr;
        ID3D11ShaderResourceView*  g_leftDepthSrv = nullptr;
        ID3D11Texture2D*           g_splat = nullptr;
        ID3D11UnorderedAccessView* g_splatUav = nullptr;
        ID3D11ShaderResourceView*  g_splatSrv = nullptr;
        ID3D11Buffer*              g_rows = nullptr;
        ID3D11UnorderedAccessView* g_rowsUav = nullptr;
        ID3D11Buffer*              g_zone = nullptr;
        ID3D11UnorderedAccessView* g_zoneUav = nullptr;
        ID3D11ShaderResourceView*  g_zoneSrv = nullptr;
        ID3D11Texture2D*           g_borrowed = nullptr;
        ID3D11RenderTargetView*    g_borrowedRtv = nullptr;
        ID3D11ShaderResourceView*  g_borrowedSrv = nullptr;

        // The left eye's lit colour and motion vectors, copied as its world render leaves them.
        ID3D11Texture2D*           g_leftColour = nullptr;
        ID3D11ShaderResourceView*  g_leftColourSrv = nullptr;
        ID3D11Texture2D*           g_leftMotion = nullptr;
        ID3D11ShaderResourceView*  g_leftMotionSrv = nullptr;
        // [Stereo] bBorrowHighlight: the left eye's highlight mask, as its world render leaves it; g_haveHighlight while it's this frame's.
        ID3D11Texture2D*           g_leftHighlight = nullptr;
        ID3D11ShaderResourceView*  g_leftHighlightSrv = nullptr;
        bool                       g_haveHighlight = false;
        bool                       g_composed = false;   // FinishRight composed this eye; FinishRightHighlight is still to come
        // [Stereo] bBorrowAoNormals: the left eye's G-buffer normals, as its world render leaves them; g_haveNormals while they're this frame's.
        ID3D11Texture2D*           g_leftNormals = nullptr;
        ID3D11ShaderResourceView*  g_leftNormalsSrv = nullptr;
        bool                       g_haveNormals = false;
        // [Stereo] bBorrowWaterTarget: the left eye's render target 24 as it reaches the forward stage; g_haveWater while it's this frame's.
        ID3D11Texture2D*           g_leftWater = nullptr;
        ID3D11ShaderResourceView*  g_leftWaterSrv = nullptr;
        bool                       g_haveWater = false;

        // Views of the game's textures, made once for each texture seen; the textures aren't held.
        struct GameView
        {
            ID3D11Texture2D*        tex = nullptr;
            ID3D11RenderTargetView* rtv = nullptr;
            ID3D11DepthStencilView* dsv = nullptr;
        };
        GameView g_colourView, g_motionView, g_depthView, g_highlightView, g_normalsView, g_waterView;

        float    g_leftViewProj[16]{}, g_leftProj[16]{}, g_leftPos[3]{};
        float    g_leftNow[16]{}, g_leftThen[16]{}, g_leftPosNow[3]{}, g_leftPosThen[3]{};
        bool     g_leftHistory = false;   // the four above were given
        bool     g_haveLeft = false;
        bool     g_maskedThisEye = false;
        ZoneInfo g_zoneInfo;

        using shader::D3DCompileFn;

        ID3DBlob* Compile(D3DCompileFn a_compile, const char* a_entry, const char* a_target)
        {
            return shader::Compile(a_compile, kHlsl, "ngvr_borrow", a_entry, a_target, "borrow");
        }

        void DropSized()
        {
            Drop(g_leftDepthSrv); Drop(g_leftDepth);
            Drop(g_splatSrv); Drop(g_splatUav); Drop(g_splat);
            Drop(g_rowsUav); Drop(g_rows);
            Drop(g_zoneSrv); Drop(g_zoneUav); Drop(g_zone);
            Drop(g_borrowedSrv); Drop(g_borrowedRtv); Drop(g_borrowed);
            g_w = g_h = 0;
        }

        bool Texture(UINT a_w, UINT a_h, DXGI_FORMAT a_format, UINT a_bind, ID3D11Texture2D*& a_out)
        {
            D3D11_TEXTURE2D_DESC d{};
            d.Width = a_w; d.Height = a_h; d.MipLevels = 1; d.ArraySize = 1; d.Format = a_format;
            d.SampleDesc.Count = 1; d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = a_bind;
            return SUCCEEDED(g_device->CreateTexture2D(&d, nullptr, &a_out));
        }

        bool TypedBuffer(UINT a_count, DXGI_FORMAT a_format, UINT a_bind, ID3D11Buffer*& a_buf, ID3D11UnorderedAccessView*& a_uav, ID3D11ShaderResourceView** a_srv)
        {
            D3D11_BUFFER_DESC bd{};
            bd.ByteWidth = a_count * 4; bd.Usage = D3D11_USAGE_DEFAULT; bd.BindFlags = a_bind;
            if (FAILED(g_device->CreateBuffer(&bd, nullptr, &a_buf))) return false;
            D3D11_UNORDERED_ACCESS_VIEW_DESC ud{};
            ud.Format = a_format; ud.ViewDimension = D3D11_UAV_DIMENSION_BUFFER; ud.Buffer.NumElements = a_count;
            if (FAILED(g_device->CreateUnorderedAccessView(a_buf, &ud, &a_uav))) return false;
            if (!a_srv) return true;
            D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
            sd.Format = a_format; sd.ViewDimension = D3D11_SRV_DIMENSION_BUFFER; sd.Buffer.NumElements = a_count;
            return SUCCEEDED(g_device->CreateShaderResourceView(a_buf, &sd, a_srv));
        }

        // A view of one of the game's textures, made again if the texture has changed.
        bool ViewOf(ID3D11Texture2D* a_tex, GameView& a_view, bool a_depth)
        {
            if (a_view.tex == a_tex && (a_view.rtv || a_view.dsv)) return true;
            Drop(a_view.rtv); Drop(a_view.dsv);
            a_view.tex = nullptr;
            D3D11_TEXTURE2D_DESC d{};
            a_tex->GetDesc(&d);
            HRESULT hr;
            if (a_depth) {
                D3D11_DEPTH_STENCIL_VIEW_DESC dd{};
                dd.Format = DXGI_FORMAT_D24_UNORM_S8_UINT; dd.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
                hr = g_device->CreateDepthStencilView(a_tex, &dd, &a_view.dsv);
            } else {
                hr = g_device->CreateRenderTargetView(a_tex, nullptr, &a_view.rtv);
            }
            if (FAILED(hr)) { REX::WARN("borrow: no {} view of a {}x{} texture, format {}: {:#x}", a_depth ? "depth" : "render target", d.Width, d.Height, static_cast<int>(d.Format), static_cast<unsigned>(hr)); return false; }
            a_view.tex = a_tex;
            return true;
        }

        // a_copy made like a_src, for reading, if it isn't already, and a_src copied into it.
        bool CopyOf(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D*& a_copy, ID3D11ShaderResourceView*& a_srv)
        {
            D3D11_TEXTURE2D_DESC d{};
            a_src->GetDesc(&d);
            if (a_copy) {
                D3D11_TEXTURE2D_DESC c{};
                a_copy->GetDesc(&c);
                if (c.Width != d.Width || c.Height != d.Height || c.Format != d.Format) { Drop(a_srv); Drop(a_copy); }
            }
            if (!a_copy) {
                if (d.SampleDesc.Count != 1 || d.ArraySize != 1) return false;
                if (!Texture(d.Width, d.Height, d.Format, D3D11_BIND_SHADER_RESOURCE, a_copy)) return false;
                if (FAILED(g_device->CreateShaderResourceView(a_copy, nullptr, &a_srv))) { Drop(a_copy); return false; }
            }
            a_ctx->CopyResource(a_copy, a_src);
            return true;
        }

        bool Size(UINT a_w, UINT a_h)
        {
            if (g_w == a_w && g_h == a_h && g_leftDepth) return true;
            DropSized();
            bool ok = Texture(a_w, a_h, DXGI_FORMAT_R24G8_TYPELESS, D3D11_BIND_SHADER_RESOURCE, g_leftDepth);
            if (ok) {
                D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
                sd.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS; sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; sd.Texture2D.MipLevels = 1;
                ok = SUCCEEDED(g_device->CreateShaderResourceView(g_leftDepth, &sd, &g_leftDepthSrv));
            }
            ok = ok && Texture(a_w, a_h, DXGI_FORMAT_R32_UINT, D3D11_BIND_UNORDERED_ACCESS | D3D11_BIND_SHADER_RESOURCE, g_splat) &&
                 SUCCEEDED(g_device->CreateUnorderedAccessView(g_splat, nullptr, &g_splatUav)) &&
                 SUCCEEDED(g_device->CreateShaderResourceView(g_splat, nullptr, &g_splatSrv));
            ok = ok && TypedBuffer(a_h * 2, DXGI_FORMAT_R32_UINT, D3D11_BIND_UNORDERED_ACCESS, g_rows, g_rowsUav, nullptr);
            ok = ok && TypedBuffer(a_h * 2, DXGI_FORMAT_R32_SINT, D3D11_BIND_UNORDERED_ACCESS | D3D11_BIND_SHADER_RESOURCE, g_zone, g_zoneUav, &g_zoneSrv);
            ok = ok && Texture(a_w, a_h, DXGI_FORMAT_R32_FLOAT, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE, g_borrowed) &&
                 SUCCEEDED(g_device->CreateRenderTargetView(g_borrowed, nullptr, &g_borrowedRtv)) &&
                 SUCCEEDED(g_device->CreateShaderResourceView(g_borrowed, nullptr, &g_borrowedSrv));
            if (!ok) { REX::ERROR("borrow: creating its {}x{} textures FAILED; off", a_w, a_h); DropSized(); g_failed = true; return false; }
            g_w = a_w; g_h = a_h;
            REX::INFO("borrow: textures for {}x{}", a_w, a_h);
            return true;
        }

        struct SavedCompute
        {
            ID3D11DeviceContext*       ctx;
            ID3D11ComputeShader*       cs = nullptr;
            ID3D11ShaderResourceView*  srv = nullptr;
            ID3D11UnorderedAccessView* uav[3]{};
            ID3D11Buffer*              cb = nullptr;

            explicit SavedCompute(ID3D11DeviceContext* a_ctx) : ctx(a_ctx)
            {
                ctx->CSGetShader(&cs, nullptr, nullptr);
                ctx->CSGetShaderResources(0, 1, &srv);
                ctx->CSGetUnorderedAccessViews(0, 3, uav);
                ctx->CSGetConstantBuffers(0, 1, &cb);
            }
            ~SavedCompute()
            {
                ctx->CSSetShader(cs, nullptr, 0); Drop(cs);
                ctx->CSSetShaderResources(0, 1, &srv); Drop(srv);
                ctx->CSSetUnorderedAccessViews(0, 3, uav, nullptr);
                for (auto*& v : uav) Drop(v);
                ctx->CSSetConstantBuffers(0, 1, &cb); Drop(cb);
            }
        };

        void FullScreen(ID3D11DeviceContext* a_ctx)
        {
            D3D11_VIEWPORT vp{};
            vp.Width = static_cast<float>(g_w); vp.Height = static_cast<float>(g_h); vp.MaxDepth = 1.0f;
            a_ctx->RSSetViewports(1, &vp);
            a_ctx->IASetInputLayout(nullptr);
            a_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            a_ctx->VSSetShader(g_vs, nullptr, 0);
            a_ctx->GSSetShader(nullptr, nullptr, 0);
            a_ctx->HSSetShader(nullptr, nullptr, 0);
            a_ctx->DSSetShader(nullptr, nullptr, 0);
            a_ctx->PSSetConstantBuffers(0, 1, &g_cb);
            a_ctx->RSSetState(g_raster);
        }

        void ToFloats(const Mat4& a_m, float* a_out) { for (int i = 0; i < 16; ++i) a_out[i] = static_cast<float>(a_m[i]); }
    }

    bool Init(ID3D11Device* a_device)
    {
        if (g_ready) return true;
        if (g_failed) return false;
        g_failed = true;   // until it's done
        g_device = a_device;
        auto* lib = REX::W32::LoadLibraryW(L"d3dcompiler_47.dll");
        auto compile = lib ? reinterpret_cast<D3DCompileFn>(REX::W32::GetProcAddress(lib, "D3DCompile")) : nullptr;
        if (!compile) { REX::ERROR("borrow: d3dcompiler_47.dll / D3DCompile not found; off"); return false; }
        auto* splat = Compile(compile, "CSSplat", "cs_5_0");
        auto* zone = Compile(compile, "CSZone", "cs_5_0");
        auto* vs = Compile(compile, "VSMain", "vs_5_0");
        auto* mask = Compile(compile, "PSMask", "ps_5_0");
        auto* tint = Compile(compile, "PSTint", "ps_5_0");
        auto* compose = Compile(compile, "PSCompose", "ps_5_0");
        auto* highlight = Compile(compile, "PSComposeHighlight", "ps_5_0");
        auto* aoFill = Compile(compile, "PSAoFill", "ps_5_0");
        auto* aoUnfill = Compile(compile, "PSAoUnfill", "ps_5_0");
        auto* aoInputs = Compile(compile, "PSAoInputs", "ps_5_0");
        auto* fillWater = Compile(compile, "PSFillWater", "ps_5_0");
        bool ok = splat && zone && vs && mask && tint && compose && highlight && aoFill && aoUnfill && aoInputs && fillWater;
        ok = ok && SUCCEEDED(a_device->CreateComputeShader(splat->GetBufferPointer(), splat->GetBufferSize(), nullptr, &g_csSplat)) &&
             SUCCEEDED(a_device->CreateComputeShader(zone->GetBufferPointer(), zone->GetBufferSize(), nullptr, &g_csZone)) &&
             SUCCEEDED(a_device->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, &g_vs)) &&
             SUCCEEDED(a_device->CreatePixelShader(mask->GetBufferPointer(), mask->GetBufferSize(), nullptr, &g_psMask)) &&
             SUCCEEDED(a_device->CreatePixelShader(tint->GetBufferPointer(), tint->GetBufferSize(), nullptr, &g_psTint)) &&
             SUCCEEDED(a_device->CreatePixelShader(compose->GetBufferPointer(), compose->GetBufferSize(), nullptr, &g_psCompose)) &&
             SUCCEEDED(a_device->CreatePixelShader(highlight->GetBufferPointer(), highlight->GetBufferSize(), nullptr, &g_psHighlight)) &&
             SUCCEEDED(a_device->CreatePixelShader(aoFill->GetBufferPointer(), aoFill->GetBufferSize(), nullptr, &g_psAoFill)) &&
             SUCCEEDED(a_device->CreatePixelShader(aoUnfill->GetBufferPointer(), aoUnfill->GetBufferSize(), nullptr, &g_psAoUnfill)) &&
             SUCCEEDED(a_device->CreatePixelShader(aoInputs->GetBufferPointer(), aoInputs->GetBufferSize(), nullptr, &g_psAoInputs)) &&
             SUCCEEDED(a_device->CreatePixelShader(fillWater->GetBufferPointer(), fillWater->GetBufferSize(), nullptr, &g_psFillWater));
        for (auto* b : { splat, zone, vs, mask, tint, compose, highlight, aoFill, aoUnfill, aoInputs, fillWater }) if (b) b->Release();
        D3D11_SAMPLER_DESC sd{};
        sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.MaxLOD = D3D11_FLOAT32_MAX;
        ok = ok && SUCCEEDED(a_device->CreateSamplerState(&sd, &g_samplers[0]));
        sd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
        ok = ok && SUCCEEDED(a_device->CreateSamplerState(&sd, &g_samplers[1]));
        D3D11_BUFFER_DESC bd{};
        bd.ByteWidth = sizeof(Constants); bd.Usage = D3D11_USAGE_DYNAMIC; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER; bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        ok = ok && SUCCEEDED(a_device->CreateBuffer(&bd, nullptr, &g_cb));
        D3D11_RASTERIZER_DESC rd{};
        rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; rd.DepthClipEnable = TRUE;
        ok = ok && SUCCEEDED(a_device->CreateRasterizerState(&rd, &g_raster));
        D3D11_DEPTH_STENCIL_DESC dd{};
        dd.DepthEnable = TRUE; dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL; dd.DepthFunc = D3D11_COMPARISON_ALWAYS; dd.StencilEnable = FALSE;
        ok = ok && SUCCEEDED(a_device->CreateDepthStencilState(&dd, &g_depthWrite));
        {
            D3D11_DEPTH_STENCIL_DESC ds = dd;
            ds.StencilEnable = TRUE; ds.StencilReadMask = 0xFF; ds.StencilWriteMask = 0xFF;
            ds.FrontFace = { D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_REPLACE, D3D11_COMPARISON_ALWAYS };
            ds.BackFace = ds.FrontFace;
            ok = ok && SUCCEEDED(a_device->CreateDepthStencilState(&ds, &g_depthWriteStencil));
        }
        dd.DepthEnable = FALSE; dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
        ok = ok && SUCCEEDED(a_device->CreateDepthStencilState(&dd, &g_depthOff));
        D3D11_BLEND_DESC bld{};
        bld.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        ok = ok && SUCCEEDED(a_device->CreateBlendState(&bld, &g_blendOff));
        bld.RenderTarget[0].BlendEnable = TRUE;
        bld.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA; bld.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA; bld.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
        bld.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ZERO; bld.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE; bld.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
        bld.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_RED | D3D11_COLOR_WRITE_ENABLE_GREEN | D3D11_COLOR_WRITE_ENABLE_BLUE;
        ok = ok && SUCCEEDED(a_device->CreateBlendState(&bld, &g_blendTint));
        REX::INFO("borrow: {}", ok ? "shaders ready" : "creating its shaders or states FAILED; off");
        g_ready = ok;
        g_failed = !ok;
        return ok;
    }

    // The left eye's highlight mask into g_leftHighlight, at the eye's size (Size has set g_w and g_h).
    void KeepHighlight(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_highlight)
    {
        D3D11_TEXTURE2D_DESC h{};
        a_highlight->GetDesc(&h);
        if (h.Width != g_w || h.Height != g_h) {
            static bool s_warned = false;
            if (!s_warned) { s_warned = true; REX::WARN("borrow: the highlight's mask is {}x{}, not the eye's {}x{}, so the right eye's borrowed pixels go without it; take its target out of [Stereo] sWindowSizeTargets", h.Width, h.Height, g_w, g_h); }
        } else if (CopyOf(a_ctx, a_highlight, g_leftHighlight, g_leftHighlightSrv)) {
            g_haveHighlight = true;
        } else {
            static bool s_warned = false;
            if (!s_warned) { s_warned = true; REX::WARN("borrow: can't copy the left eye's highlight mask (format {})", static_cast<int>(h.Format)); }
        }
    }

    void KeepLeft(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_depth, ID3D11Texture2D* a_colour, ID3D11Texture2D* a_motion, const Camera& a_left,
                  ID3D11Texture2D* a_highlight, ID3D11Texture2D* a_normals)
    {
        g_haveLeft = false;
        g_haveHighlight = false;
        g_haveNormals = false;
        g_haveWater = false;
        g_maskedThisEye = false;
        g_composed = false;
        if (!g_ready || !a_ctx || !a_depth || !a_colour || !a_motion || !a_left.viewProj || !a_left.proj || !a_left.pos) return;
        D3D11_TEXTURE2D_DESC d{};
        a_depth->GetDesc(&d);
        if (d.Format != DXGI_FORMAT_R24G8_TYPELESS || d.SampleDesc.Count != 1 || d.ArraySize != 1) {
            static bool s_warned = false;
            if (!s_warned) { s_warned = true; REX::WARN("borrow: the main depth is format {} with {} samples; only single-sample R24G8 is handled", static_cast<int>(d.Format), d.SampleDesc.Count); }
            return;
        }
        if (!Size(d.Width, d.Height)) return;
        D3D11_TEXTURE2D_DESC c{}, m{};
        a_colour->GetDesc(&c);
        a_motion->GetDesc(&m);
        if (c.Width != d.Width || c.Height != d.Height || m.Width != d.Width || m.Height != d.Height) {
            static bool s_warned = false;
            if (!s_warned) { s_warned = true; REX::WARN("borrow: the colour ({}x{}) or motion ({}x{}) target isn't the depth's size, {}x{}", c.Width, c.Height, m.Width, m.Height, d.Width, d.Height); }
            return;
        }
        if (!CopyOf(a_ctx, a_colour, g_leftColour, g_leftColourSrv) || !CopyOf(a_ctx, a_motion, g_leftMotion, g_leftMotionSrv)) {
            static bool s_warned = false;
            if (!s_warned) { s_warned = true; REX::WARN("borrow: can't copy the left eye's colour (format {}) or motion (format {})", static_cast<int>(c.Format), static_cast<int>(m.Format)); }
            return;
        }
        a_ctx->CopyResource(g_leftDepth, a_depth);
        if (a_highlight) KeepHighlight(a_ctx, a_highlight);
        if (a_normals) {
            D3D11_TEXTURE2D_DESC n{};
            a_normals->GetDesc(&n);
            if (n.Width == d.Width && n.Height == d.Height && CopyOf(a_ctx, a_normals, g_leftNormals, g_leftNormalsSrv)) {
                g_haveNormals = true;
            } else {
                static bool s_warned = false;
                if (!s_warned) { s_warned = true; REX::WARN("borrow: can't keep the left eye's normals ({}x{}, format {}) for the right eye's AO", n.Width, n.Height, static_cast<int>(n.Format)); }
            }
        }
        std::memcpy(g_leftViewProj, a_left.viewProj, sizeof g_leftViewProj);
        std::memcpy(g_leftProj, a_left.proj, sizeof g_leftProj);
        std::memcpy(g_leftPos, a_left.pos, sizeof g_leftPos);
        g_leftHistory = a_left.current && a_left.previous && a_left.posNow && a_left.posThen;
        if (g_leftHistory) {
            std::memcpy(g_leftNow, a_left.current, sizeof g_leftNow);
            std::memcpy(g_leftThen, a_left.previous, sizeof g_leftThen);
            std::memcpy(g_leftPosNow, a_left.posNow, sizeof g_leftPosNow);
            std::memcpy(g_leftPosThen, a_left.posThen, sizeof g_leftPosThen);
        }
        g_haveLeft = true;
    }

    bool MaskRight(ID3D11DeviceContext* a_ctx, ID3D11DepthStencilView* a_dsv, const Camera& a_right)
    {
        g_maskedThisEye = false;
        if (!g_haveLeft || !a_ctx || !a_dsv || !a_right.viewProj || !a_right.proj || !a_right.pos) return false;
        g_haveLeft = false;
        // The renderer's camera has to be the right eye's by now, or the mask would be the left eye's own pixels.
        const float apart = std::hypot(a_right.pos[0] - g_leftPos[0], a_right.pos[1] - g_leftPos[1], a_right.pos[2] - g_leftPos[2]);
        static int s_logged = 0;
        if (s_logged < 2) { ++s_logged; REX::INFO("borrow: the eyes are {:.2f} units apart when the right eye clears its depth", apart); }
        if (apart < 0.01f) {
            static bool s_warned = false;
            if (!s_warned) { s_warned = true; REX::WARN("borrow: the renderer's camera is still the left eye's when the right eye clears its depth; nothing borrowed"); }
            return false;
        }
        const auto& s = GetSettings();
        Mat4 toRight{}, toLeft{};
        if (!EyeToEye(g_leftViewProj, g_leftPos, a_right.viewProj, a_right.pos, toRight) || !EyeToEye(a_right.viewProj, a_right.pos, g_leftViewProj, g_leftPos, toLeft)) return false;
        const double zNear = static_cast<double>(s.borrowFirstPersonNear) * math::kUnitsPerMetre * s.worldScale;
        const Zone zone = FirstPersonZone(toRight, g_leftProj, zNear, static_cast<int>(g_w), static_cast<int>(g_h), s.borrowMargin);
        if (!zone.ok) return false;
        g_zoneInfo = { zone.left, zone.right, zone.rows };

        Constants c{};
        ToFloats(toRight, c.toRight);
        ToFloats(toLeft, c.toLeft);
        c.size[0] = static_cast<float>(g_w); c.size[1] = static_cast<float>(g_h); c.size[2] = 1.0f / c.size[0]; c.size[3] = 1.0f / c.size[1];
        // With the first person at the world's depth, the depth of a point fBorrowNearMetres along the left eye's view.
        const float firstDepth = a_right.firstInWorld ? static_cast<float>(DepthAt(g_leftProj, static_cast<double>(s.borrowNearMetres) * math::kUnitsPerMetre * s.worldScale))
                                                      : s.borrowFirstPersonDepth;
        static int s_said = -1;
        if (s_said != static_cast<int>(a_right.firstInWorld)) {
            s_said = a_right.firstInWorld;
            REX::INFO("borrow: the left eye's first person is what's under depth {:.5f}{}", firstDepth, a_right.firstInWorld ? ", nearer than fBorrowNearMetres" : "");
        }
        c.opts[0] = firstDepth; c.opts[1] = s.borrowCrackTolerance; c.opts[2] = 0.6f; c.opts[3] = static_cast<float>(s.borrowCrackWidth);
        c.zone[0] = zone.left; c.zone[1] = zone.right; c.zone[2] = zone.rows; c.zone[3] = s.borrowEdgeZone ? 1 : 0;
        // [Stereo] bBorrowEdgeParts: the rows where the parts reach the strip the right eye sees past the left eye's right edge.
        const RowSpan edge = s.borrowEdgeParts && a_right.parts
            ? EdgeRows(a_right.parts, a_right.partCount, a_right.view, static_cast<int>(g_w), static_cast<int>(g_h), static_cast<int>(g_w) - 1 + zone.left, zone.rows)
            : RowSpan{};
        c.edge[0] = edge.first; c.edge[1] = edge.last;
        static int s_edgeLogged = 0;
        if (s.borrowEdgeParts && a_right.partCount > 0 && s_edgeLogged < 3) {
            ++s_edgeLogged;
            const auto& v = a_right.view;
            std::string balls;
            for (int i = 0; i < a_right.partCount; ++i)
                balls += std::format(" ({:.1f} {:.1f} {:.1f} r {:.1f})", a_right.parts[i].c[0], a_right.parts[i].c[1], a_right.parts[i].c[2], a_right.parts[i].r);
            REX::INFO("borrow: edge parts: {} from the eye at ({:.1f} {:.1f} {:.1f}) looking ({:.2f} {:.2f} {:.2f}), tangents {:.3f} {:.3f} {:.3f} {:.3f}; strip from column {}; rows {} to {};{}",
                a_right.partCount, v.at[0], v.at[1], v.at[2], v.forward[0], v.forward[1], v.forward[2], v.left, v.rightTan, v.top, v.bottom,
                static_cast<int>(g_w) - 1 + zone.left, edge.first, edge.last, balls);
        }
        g_zoneInfo.edgeFirst = edge.first; g_zoneInfo.edgeLast = edge.last;
        c.projR[0] = a_right.proj[10]; c.projR[1] = a_right.proj[14]; c.projR[2] = a_right.proj[11];
        // [Stereo] bBorrowBeforeForwardOwnSky. The game draws the sky in the forward stage (lbk0: with the right eye's skipped, its sky was
        // the left eye's at the same pixels), so the left eye kept before it holds, where the sky goes, what the colour target last had:
        // the right eye's picture a frame ago. Borrowed, each frame took the last frame's 7 % further right, and where the right eye's own
        // sky drew less than solid it showed through: veils in steps across the right eye's sky and far things repeated (the user's window,
        // 2026-11-17 23:24). Left unsplatted, the sky's pixels are the right eye's own, as they are past the left eye's right edge.
        c.motionFix[1] = s.borrowBeforeForward && s.borrowBeforeForwardOwnSky ? 1.0f : 0.0f;
        static int s_skySaid = -1;
        if (s_skySaid != static_cast<int>(c.motionFix[1])) {
            s_skySaid = static_cast<int>(c.motionFix[1]);
            if (s.borrowBeforeForward) REX::INFO("borrow: the sky {} ([Stereo] bBorrowBeforeForwardOwnSky)", s_skySaid ? "left to the right eye, which draws it in its forward stage" : "borrowed with the rest, from before the left eye drew it");
        }
        // [Stereo] bBorrowMotionFix: from the right eye's clip space to each eye's now and a frame ago, as the motion vectors are made.
        if (s.borrowMotionFix && g_leftHistory && a_right.current && a_right.previous && a_right.posNow && a_right.posThen) {
            Mat4 nowR{}, thenR{}, nowL{}, thenL{};
            if (EyeToEye(a_right.viewProj, a_right.pos, a_right.current, a_right.posNow, nowR) && EyeToEye(a_right.viewProj, a_right.pos, a_right.previous, a_right.posThen, thenR) &&
                EyeToEye(a_right.viewProj, a_right.pos, g_leftNow, g_leftPosNow, nowL) && EyeToEye(a_right.viewProj, a_right.pos, g_leftThen, g_leftPosThen, thenL)) {
                ToFloats(nowR, c.nowR); ToFloats(thenR, c.thenR); ToFloats(nowL, c.nowL); ToFloats(thenL, c.thenL);
                c.motionFix[0] = 1.0f;
            }
        }
        D3D11_MAPPED_SUBRESOURCE m{};
        if (FAILED(a_ctx->Map(g_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return false;
        std::memcpy(m.pData, &c, sizeof c);
        a_ctx->Unmap(g_cb, 0);

        // Every left pixel to the right eye, and the first person's zone.
        {
            SavedCompute saved(a_ctx);
            const UINT ones[4]{ 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu };
            a_ctx->ClearUnorderedAccessViewUint(g_splatUav, ones);
            a_ctx->ClearUnorderedAccessViewUint(g_rowsUav, ones);
            a_ctx->CSSetConstantBuffers(0, 1, &g_cb);
            a_ctx->CSSetShaderResources(0, 1, &g_leftDepthSrv);
            ID3D11UnorderedAccessView* splatViews[3]{ g_splatUav, g_rowsUav, nullptr };
            a_ctx->CSSetUnorderedAccessViews(0, 3, splatViews, nullptr);
            a_ctx->CSSetShader(g_csSplat, nullptr, 0);
            a_ctx->Dispatch((g_w + 7) / 8, (g_h + 7) / 8, 1);
            ID3D11UnorderedAccessView* zoneViews[3]{ nullptr, g_rowsUav, g_zoneUav };
            a_ctx->CSSetUnorderedAccessViews(0, 3, zoneViews, nullptr);
            a_ctx->CSSetShader(g_csZone, nullptr, 0);
            a_ctx->Dispatch((g_h + 63) / 64, 1, 1);
            ID3D11UnorderedAccessView* none[3]{};
            a_ctx->CSSetUnorderedAccessViews(0, 3, none, nullptr);
            ID3D11ShaderResourceView* noSrv = nullptr;
            a_ctx->CSSetShaderResources(0, 1, &noSrv);
        }
        // The mask: the near plane in the right eye's depth where it borrows, and the depth it borrows into our own target.
        {
            SavedDraw saved(a_ctx);
            const float notBorrowed[4]{ 2.0f, 2.0f, 2.0f, 2.0f };
            a_ctx->ClearRenderTargetView(g_borrowedRtv, notBorrowed);
            a_ctx->OMSetRenderTargets(1, &g_borrowedRtv, a_dsv);
            FullScreen(a_ctx);
            ID3D11ShaderResourceView* views[3]{ nullptr, g_splatSrv, g_zoneSrv };
            a_ctx->PSSetShaderResources(0, 3, views);
            a_ctx->PSSetShader(g_psMask, nullptr, 0);
            a_ctx->OMSetDepthStencilState(g_depthWrite, 0);
            const float factor[4]{};
            a_ctx->OMSetBlendState(g_blendOff, factor, 0xffffffff);
            a_ctx->Draw(3, 0);
        }
        g_maskedThisEye = true;
        return true;
    }

    // The kept highlight mask into a_highlight's borrowed pixels, once: the state is the caller's to save.
    void ComposeHighlight(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_highlight)
    {
        const bool have = g_haveHighlight;
        g_haveHighlight = false;
        D3D11_TEXTURE2D_DESC h{};
        if (have && a_highlight) a_highlight->GetDesc(&h);
        if (h.Width != g_w || h.Height != g_h || !ViewOf(a_highlight, g_highlightView, false)) return;
        const float factor[4]{};
        a_ctx->OMSetRenderTargets(1, &g_highlightView.rtv, nullptr);
        ID3D11ShaderResourceView* views[7]{ nullptr, nullptr, nullptr, g_borrowedSrv, nullptr, nullptr, g_leftHighlightSrv };
        a_ctx->PSSetShaderResources(0, 7, views);
        a_ctx->PSSetShader(g_psHighlight, nullptr, 0);
        a_ctx->OMSetDepthStencilState(g_depthOff, 0);
        a_ctx->OMSetBlendState(g_blendOff, factor, 0xffffffff);
        a_ctx->Draw(3, 0);
    }

    // [Stereo] bBorrowBeforeForward: the highlight mask is drawn in the forward stage or after it, so it's kept at the end of the left
    // eye's world and composed at the end of the right eye's, after a KeepLeft and a FinishRight with no highlight. Kept with the rest,
    // before the forward stage, it held what was there before this frame's mask, and that went into the right eye's borrowed pixels: the
    // sky tinted yellow-green in VATS (vhb1).
    void KeepLeftHighlight(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_highlight)
    {
        if (g_haveLeft && a_ctx && a_highlight) KeepHighlight(a_ctx, a_highlight);
    }
    void FinishRightHighlight(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_highlight)
    {
        if (!g_composed || !a_ctx || !a_highlight) return;
        g_composed = false;
        SavedDraw saved(a_ctx);
        FullScreen(a_ctx);
        ComposeHighlight(a_ctx, a_highlight);
    }

    void FinishRight(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_depth, ID3D11Texture2D* a_colour, ID3D11Texture2D* a_motion,
                     ID3D11Texture2D* a_highlight)
    {
        const bool masked = g_maskedThisEye;
        g_maskedThisEye = false;
        if (a_highlight) g_composed = false;
        if (!masked || !a_ctx || !a_depth || !a_colour || !a_motion) return;
        D3D11_TEXTURE2D_DESC d{};
        a_colour->GetDesc(&d);
        if (d.Width != g_w || d.Height != g_h) return;
        if (!ViewOf(a_colour, g_colourView, false) || !ViewOf(a_motion, g_motionView, false) || !ViewOf(a_depth, g_depthView, true)) return;
        SavedDraw saved(a_ctx);
        FullScreen(a_ctx);
        const float factor[4]{};
        // The compose: the left eye's colour and motion, and the borrowed depth, into every borrowed pixel.
        {
            ID3D11RenderTargetView* targets[2]{ g_colourView.rtv, g_motionView.rtv };
            a_ctx->OMSetRenderTargets(2, targets, g_depthView.dsv);
            ID3D11ShaderResourceView* views[6]{ nullptr, nullptr, nullptr, g_borrowedSrv, g_leftColourSrv, g_leftMotionSrv };
            a_ctx->PSSetShaderResources(0, 6, views);
            a_ctx->PSSetSamplers(0, 2, g_samplers);
            a_ctx->PSSetShader(g_psCompose, nullptr, 0);
            // [Debug] iBorrowStencilTest: a stencil value of its own at every borrowed pixel, which is 0 there, to find what in the
            // right eye's forward stage reads it (the water per eye, 21b)
            const int stencilTest = GetSettings().borrowStencilTest;
            if (stencilTest >= 0 && stencilTest <= 255 && g_depthWriteStencil) a_ctx->OMSetDepthStencilState(g_depthWriteStencil, static_cast<UINT>(stencilTest));
            else a_ctx->OMSetDepthStencilState(g_depthWrite, 0);
            a_ctx->OMSetBlendState(g_blendOff, factor, 0xffffffff);
            a_ctx->Draw(3, 0);
        }
        g_composed = true;
        // [Stereo] bBorrowHighlight: the left eye's highlight mask into the right eye's, the same way. The game's image-space draws the outline
        // from it, after this.
        if (a_highlight) ComposeHighlight(a_ctx, a_highlight);
        // [Debug] bBorrowShowMask: magenta over them.
        if (GetSettings().borrowShowMask) {
            a_ctx->OMSetRenderTargets(1, &g_colourView.rtv, nullptr);
            ID3D11ShaderResourceView* views[4]{ nullptr, nullptr, nullptr, g_borrowedSrv };
            a_ctx->PSSetShaderResources(0, 4, views);
            a_ctx->PSSetShader(g_psTint, nullptr, 0);
            a_ctx->OMSetDepthStencilState(g_depthOff, 0);
            a_ctx->OMSetBlendState(g_blendTint, factor, 0xffffffff);
            a_ctx->Draw(3, 0);
        }
    }

    bool AoDepth(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_depth, bool a_fill)
    {
        if (!g_maskedThisEye || !a_ctx || !a_depth || !g_psAoFill || !g_psAoUnfill) return false;
        D3D11_TEXTURE2D_DESC d{};
        a_depth->GetDesc(&d);
        if (d.Width != g_w || d.Height != g_h || !ViewOf(a_depth, g_depthView, true)) return false;
        // Binding the depth to write nulls any compute view of it the game has bound, and the game caches its binds: they go back after.
        ID3D11ShaderResourceView* csViews[D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT]{};
        a_ctx->CSGetShaderResources(0, D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT, csViews);
        {
            SavedDraw saved(a_ctx);
            FullScreen(a_ctx);
            a_ctx->OMSetRenderTargets(0, nullptr, g_depthView.dsv);
            ID3D11ShaderResourceView* views[4]{ nullptr, nullptr, nullptr, g_borrowedSrv };
            a_ctx->PSSetShaderResources(0, 4, views);
            a_ctx->PSSetShader(a_fill ? g_psAoFill : g_psAoUnfill, nullptr, 0);
            a_ctx->OMSetDepthStencilState(g_depthWrite, 0);
            const float factor[4]{};
            a_ctx->OMSetBlendState(g_blendOff, factor, 0xffffffff);
            a_ctx->Draw(3, 0);
        }
        a_ctx->CSSetShaderResources(0, D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT, csViews);
        for (auto* v : csViews) if (v) v->Release();
        return true;
    }

    void KeepLeftWater(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_target)
    {
        g_haveWater = false;
        if (!g_haveLeft || !a_ctx || !a_target) return;
        D3D11_TEXTURE2D_DESC d{};
        a_target->GetDesc(&d);
        if (d.Width != g_w || d.Height != g_h || d.SampleDesc.Count != 1 || !CopyOf(a_ctx, a_target, g_leftWater, g_leftWaterSrv)) {
            static bool s_warned = false;
            if (!s_warned) { s_warned = true; REX::WARN("borrow: can't keep the left eye's render target the water reads ({}x{}, format {}) ([Stereo] bBorrowWaterTarget)", d.Width, d.Height, static_cast<int>(d.Format)); }
            return;
        }
        g_haveWater = true;
    }

    bool FillWater(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_target)
    {
        if (!g_maskedThisEye || !g_haveWater || !a_ctx || !a_target || !g_psFillWater) return false;
        D3D11_TEXTURE2D_DESC d{};
        a_target->GetDesc(&d);
        if (d.Width != g_w || d.Height != g_h || !ViewOf(a_target, g_waterView, false)) return false;
        // Binding it to draw nulls every view of it the game has bound to read, and the game caches its binds: the water reads it at
        // slot 11, past the eight SavedDraw puts back, so every pixel and compute shader view goes back after.
        constexpr UINT kSlots = D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT;
        ID3D11ShaderResourceView* psViews[kSlots]{};
        ID3D11ShaderResourceView* csViews[kSlots]{};
        a_ctx->PSGetShaderResources(0, kSlots, psViews);
        a_ctx->CSGetShaderResources(0, kSlots, csViews);
        {
            SavedDraw saved(a_ctx);
            FullScreen(a_ctx);
            a_ctx->OMSetRenderTargets(1, &g_waterView.rtv, nullptr);
            ID3D11ShaderResourceView* views[9]{ nullptr, nullptr, nullptr, g_borrowedSrv, nullptr, nullptr, nullptr, nullptr, g_leftWaterSrv };
            a_ctx->PSSetShaderResources(0, 9, views);
            a_ctx->PSSetSamplers(0, 2, g_samplers);
            a_ctx->PSSetShader(g_psFillWater, nullptr, 0);
            a_ctx->OMSetDepthStencilState(g_depthOff, 0);
            const float factor[4]{};
            a_ctx->OMSetBlendState(g_blendOff, factor, 0xffffffff);
            a_ctx->Draw(3, 0);
        }
        a_ctx->PSSetShaderResources(0, kSlots, psViews);
        a_ctx->CSSetShaderResources(0, kSlots, csViews);
        for (auto* v : psViews) if (v) v->Release();
        for (auto* v : csViews) if (v) v->Release();
        return true;
    }

    bool AoInputs(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_normals, ID3D11Texture2D* a_motion)
    {
        if (!g_maskedThisEye || !g_haveNormals || !a_ctx || !a_normals || !a_motion || !g_psAoInputs) return false;
        D3D11_TEXTURE2D_DESC n{}, m{};
        a_normals->GetDesc(&n);
        a_motion->GetDesc(&m);
        if (n.Width != g_w || n.Height != g_h || m.Width != g_w || m.Height != g_h) return false;
        if (!ViewOf(a_normals, g_normalsView, false) || !ViewOf(a_motion, g_motionView, false)) return false;
        // As AoDepth: binding them to draw nulls any compute view of them the game has bound, which it expects back.
        ID3D11ShaderResourceView* csViews[D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT]{};
        a_ctx->CSGetShaderResources(0, D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT, csViews);
        {
            SavedDraw saved(a_ctx);
            FullScreen(a_ctx);
            ID3D11RenderTargetView* targets[2]{ g_normalsView.rtv, g_motionView.rtv };
            a_ctx->OMSetRenderTargets(2, targets, nullptr);
            ID3D11ShaderResourceView* views[8]{ nullptr, nullptr, nullptr, g_borrowedSrv, nullptr, g_leftMotionSrv, nullptr, g_leftNormalsSrv };
            a_ctx->PSSetShaderResources(0, 8, views);
            a_ctx->PSSetSamplers(0, 2, g_samplers);
            a_ctx->PSSetShader(g_psAoInputs, nullptr, 0);
            a_ctx->OMSetDepthStencilState(g_depthOff, 0);
            const float factor[4]{};
            a_ctx->OMSetBlendState(g_blendOff, factor, 0xffffffff);
            a_ctx->Draw(3, 0);
        }
        a_ctx->CSSetShaderResources(0, D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT, csViews);
        for (auto* v : csViews) if (v) v->Release();
        return true;
    }

    ID3D11Texture2D* BorrowedDepth() { return g_borrowed; }
    ID3D11ShaderResourceView* BorrowedView() { return g_maskedThisEye ? g_borrowedSrv : nullptr; }
    bool MaskedThisEye() { return g_maskedThisEye; }
    ZoneInfo LastZone() { return g_zoneInfo; }
}
