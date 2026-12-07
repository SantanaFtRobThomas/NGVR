// PSSharpen below follows AMD's FidelityFX Contrast Adaptive Sharpening (ffx_cas.h, 1.20190610), under this notice:
//
// Copyright (c) 2017-2019 Advanced Micro Devices, Inc. All rights reserved.
// Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation
// files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy,
// modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the
// Software is furnished to do so, subject to the following conditions:
// The above copyright notice and this permission notice shall be included in all copies or substantial portions of the
// Software.
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
// WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL THE AUTHORS OR
// COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE,
// ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

#include "Blit.h"
#include "Config.h"

#include <d3d11.h>
#include "ShaderCompile.h"
#include <d3dcompiler.h>
#undef ERROR

namespace ngvr::blit
{
    namespace
    {
        const char* kHlsl = R"(
Texture2D    tex : register(t0);
Texture2D    refTex : register(t2);   // opts.y 4: the picture a_src is told apart from; 5: the target's copy a_src goes under
Texture2D    ownTex0 : register(t3);  // PSScope's own reticle layers ([Scope] sReticleShapes)
Texture2D    ownTex1 : register(t4);
Texture2D    gameTex : register(t5);  // PSScope's game overlay ([Scope] bGameReticle)
SamplerState smp : register(s0);
cbuffer Params : register(b0) { float4 opts; float4 uvRect; float4 corners[4]; float4 colour; float4 frame; float4 frame2; float4 frameColour;
                                float4 glow; float4 glowQ; float4 glowCore; float4 glowDepth; float4 glowDepth2; float4 grade;
                                float4 scopeWin; float4 own[6]; float4 game; }
// scopeWin, own, game: PSScope's window, its own reticle's layers and the game's overlay.
// opts.x: 1 = encode sRGB; opts.y: keep alpha; opts.z: alpha times this; uvRect: source rect in uv. frame, frame2, frameColour: PSFramed's, with
// glow its texture's part (FrameLook::texRect), or PSScope's with glow.xy.
// glow, glowQ, glowCore, glowDepth, glowDepth2, colour: PSGlow's.
// grade, PSMain's and PSSharpen's, with w over 0: the picture x of the way to its grey, then times y ([Camera] fDeathGreySeconds).

float3 Graded(float3 c)
{
    [branch] if (grade.w > 0) c = lerp(c, dot(c, float3(0.2126, 0.7152, 0.0722)).xxx, grade.x) * grade.y;
    return c;
}

struct VSOut { float4 pos : SV_Position; float2 uv : TEXCOORD0; float units : TEXCOORD1; };   // units: a quad's distance along the eye's view

VSOut VSMain(uint id : SV_VertexID)
{
    VSOut o;
    float2 uv = float2((id << 1) & 2, id & 2);          // 0,0  2,0  0,2
    o.pos = float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);
    o.uv = uvRect.xy + uv * uvRect.zw;
    o.units = 0;
    return o;
}

VSOut VSQuad(uint id : SV_VertexID)
{
    VSOut o;
    o.pos = corners[id];
    o.uv = uvRect.xy + float2(id & 1, id >> 1) * uvRect.zw;
    o.units = corners[id].w;   // the clip w a quad's corners come with is the distance along the eye's view
    return o;
}

float4 PSSolid(VSOut i) : SV_Target { return colour; }

// A laser's light. glowQ: each corner's half-width. Across a strip whose ends differ, the share of the way across is the offset over the
// width there, which isn't linear over the quad; both are, so the rasteriser carries u times the width and the width, and the pixel
// divides. glow.x: 1 = a spot; glow.y: the core's share; glow.z: the halo's strength at the far end. colour: the halo; glowCore: the core.
struct VSGlowOut { float4 pos : SV_Position; float3 uq : TEXCOORD0; float metres : TEXCOORD1; };
Texture2D<float> sceneDepth : register(t1);

// How far the eye's own picture has something at this pixel, in metres along the view, from its depth. glowDepth: x = 1 to test, y and z
// the world's d = y + z / units; w = units per metre. glowDepth2: x, y = the share of the depth drawn over the target's size; z = the top of the first-person pass's
// range, below which d = z * (1 - w / units).
float SceneMetres(float2 a_pixel)
{
    uint w, h;
    sceneDepth.GetDimensions(w, h);
    float d = sceneDepth.Load(int3(min(uint2(a_pixel * glowDepth2.xy * float2(w, h)), uint2(w - 1, h - 1)), 0));
    if (d >= 1) return 1e30;
    float units = d < glowDepth2.z ? glowDepth2.w / max(1 - d / glowDepth2.z, 1e-6) : glowDepth.z / min(d - glowDepth.y, -1e-9);
    return units / glowDepth.w;
}

VSGlowOut VSGlow(uint id : SV_VertexID)
{
    VSGlowOut o;
    o.pos = corners[id];
    float q = glowQ[id];
    o.uq = float3((id & 1) * q, id >> 1, q);
    o.metres = corners[id].w;   // the clip w the corners come with is the distance along the eye's view
    return o;
}

float4 PSGlow(VSGlowOut i) : SV_Target
{
    float2 uv = float2(i.uq.x / i.uq.z, i.uq.y);   // across 0 to 1; along, 0 at the far end
    if (glowDepth.x > 0.5 && i.metres * 0.99 > SceneMetres(i.pos.xy)) discard;   // behind something; a spot on a surface stays on it
    float share = glow.y;
    if (glow.x > 1.5) {   // a ring ([Holsters] iShowSlots): glow.y wide at the rim in glowCore, the inside in colour, both over
        float2 d = abs(uv * 2 - 1);
        float r = glow.x > 2.5 ? max(d.x, d.y) : length(uv * 2 - 1);   // 3: a square's ([Holsters] bZones)
        float aa = max(fwidth(r), 1e-4);
        float inside = saturate((1 - r) / aa + 0.5);
        float band = inside * saturate((r - (1 - share)) / aa + 0.5);
        float a = lerp(colour.a * inside, glowCore.a, band);
        return float4(lerp(colour.rgb, glowCore.rgb, band) * a, a);
    }
    if (glow.x > 0.5) {
        float r = length(uv * 2 - 1);
        float aa = max(fwidth(r), 1e-4);
        float core = glowCore.a * saturate((share - r) / aa + 0.5);
        float3 c = colour.rgb * colour.a * saturate(1 - r) + lerp(glowCore.rgb, colour.rgb, saturate(r / share)) * core;
        return float4(c, core);   // the rim added, the middle over, so it shows on a bright surface too
    }
    float x = abs(uv.x * 2 - 1);
    float aa = max(fwidth(x), 1e-4);
    float halo = colour.a * saturate(1 - x) * lerp(glow.z, 1, saturate(uv.y));
    float core = glowCore.a * saturate((share - x) / aa + 0.5);
    return float4(colour.rgb * halo + glowCore.rgb * core, core);   // the halo added, the core over
}

float3 EncodeSrgb(float3 c)
{
    c = saturate(c);
    return c <= 0.0031308 ? c * 12.92 : 1.055 * pow(c, 1.0 / 2.4) - 0.055;
}

// Contrast adaptive sharpening, after AMD's FidelityFX CAS (MIT): a small negative lobe from the four neighbours, scaled back where the
// local contrast is already high, so edges don't ring. It works on what the eye sees, so the sRGB encoding comes first. opts.w: 0 to 1.
float4 PSSharpen(VSOut i) : SV_Target
{
    int w, h;
    tex.GetDimensions(w, h);
    int2 p = int2(i.pos.xy);
    float3 e = EncodeSrgb(tex.Load(int3(p, 0)).rgb);
    float3 b = EncodeSrgb(tex.Load(int3(p.x, max(p.y - 1, 0), 0)).rgb);
    float3 d = EncodeSrgb(tex.Load(int3(max(p.x - 1, 0), p.y, 0)).rgb);
    float3 f = EncodeSrgb(tex.Load(int3(min(p.x + 1, w - 1), p.y, 0)).rgb);
    float3 g = EncodeSrgb(tex.Load(int3(p.x, min(p.y + 1, h - 1), 0)).rgb);
    float3 lo = min(e, min(b, min(d, min(f, g))));
    float3 hi = max(e, max(b, max(d, max(f, g))));
    float3 amount = sqrt(saturate(min(lo, 1.0 - hi) * rcp(max(hi, 1e-4))));
    float3 lobe = amount * -rcp(lerp(8.0, 5.0, opts.w));
    return float4(saturate(Graded((e + (b + d + f + g) * lobe) * rcp(1.0 + 4.0 * lobe))), 1);
}

// The Pip-Boy's screen in FO4VR's frame. frame: the screen's aspect, the quad's margin, the sides' bow, the corners' radius; frame2.x: the
// outline's width, frame2.y: how dark the screen's black is over the world. All in the screen's half-height, as ui::Frame (UiLogic.h) has
// them, which works the laser out the same way. Premultiplied out: the screen's picture adds to the world it darkens.
// How far p is past the frame's outer edge, under 0 inside it, and the frame's half-sizes at p (h). Rounded corners of a_radius; each
// side bowed out by a_bulge at its middle, none at the corners.
float FrameDistance(float2 p, float aspect, float bulge, float radius, out float2 h)
{
    float2 t = clamp(float2(p.x / aspect, p.y), -1, 1);
    h = float2(aspect + bulge * (1 - t.y * t.y), 1 + bulge * (1 - t.x * t.x));
    float2 q = abs(p) - h + radius;
    return length(max(q, 0)) + min(max(q.x, q.y), 0) - radius;
}

float4 PSFramed(VSOut i) : SV_Target
{
    float aspect = frame.x, margin = frame.y, bulge = frame.z, radius = frame.w, border = frame2.x;
    float2 p = (i.uv - 0.5) * 2 * float2(aspect + margin, 1 + margin);
    float2 h;
    float d = FrameDistance(p, aspect, bulge, radius, h);
    float aa = max(fwidth(d), 1e-4);
    float outer = saturate(0.5 - d / aa), inner = saturate(0.5 - (d + border) / aa);
    float3 c = tex.Sample(smp, glow.xy + glow.zw * (0.5 + 0.5 * p / (h - border))).rgb;   // glow: FrameLook's texRect
    if (colour.a > 0) c = dot(c, float3(0.2126, 0.7152, 0.0722)) * colour.rgb;
    return float4(lerp(frameColour.rgb, c, inner) * outer, lerp(1, frame2.y, inner) * outer);
}

// [UI] bMenuFrame: the same frame with no picture, for a menu drawn over it: its outline in frameColour and, inside, black frame2.y dark
// over the world. Premultiplied out.
float4 PSFrameLine(VSOut i) : SV_Target
{
    float aspect = frame.x, margin = frame.y;
    float2 p = (i.uv - 0.5) * 2 * float2(aspect + margin, 1 + margin);
    float2 h;
    float d = FrameDistance(p, aspect, frame.z, frame.w, h);
    float aa = max(fwidth(d), 1e-4);
    float outer = saturate(0.5 - d / aa), inner = saturate(0.5 - (d + frame2.x) / aa);
    return float4(frameColour.rgb * (1 - inner) * outer, lerp(1, frame2.y, inner) * outer);
}

// [Scope] bDraw: the scope's picture on its eyepiece as an eye sees it through a real scope: ScopeLogic.h's SampleDisc, line for line, so
// the tests hold for it. The quad is the disc's square, uv 0,0 its top left. frame: x the crosshair's thin line's half-width in the field
// stop's radius, y the rim's share of that radius, z how dark the rim gets, w the field stop's tangent; frame2: the eye on the scope's
// frame (x right, y up, z behind the eyepiece), w the disc's radius; frameColour: x the exit pupil's distance behind the eyepiece, y its
// radius, z its edge's width; glow: x, y the picture's half extents as tangents at the eye; colour: the crosshair, its strength in alpha.
// Off the disc nothing; on it, outside the field or the pupil, black. The picture is already sRGB. Premultiplied out.
)"   // MSVC takes at most 16380 characters in one literal: the shader in two, joined
        R"(
// scopeWin.x 1: a window ([Scope] sEyepieces' five numbers), scopeWin.y by scopeWin.z, in place of the disc: no field stop but the
// picture's own edge, no rim, and past that edge or off the pupil clear rather than black, so the sight's own window shows. scopeWin.w: how many of the
// scope's own reticle layers ([Scope] sReticleShapes), each own[3k] its half sizes and how far in front of the eyepiece, own[3k+1] the
// colour its texture is multiplied by, own[3k+2].x 1 to encode the sample to sRGB: ScopeLogic.h's SampleReticle. own[3k+2].y ([Scope]
// fReticleSpreadPixels): each pixel takes the strongest of the texture within that many of the eye's pixels, 3 by 3 taps, each at the
// mip whose texel is a tap's spacing, so a line thinner than a pixel (See-Through Scopes' crosses: 8 texels of 512, under a pixel)
// comes out solid rather than averaged faint. Every line grows by about twice it. 0 = the texture's own mips. rdx, rdy: ray's ddx, ddy.
float4 OwnLayer(Texture2D t, float2 ray, float2 rdx, float2 rdy, int k)
{
    float d = frame2.z + own[3 * k].z;
    float2 sc = 0.5 * d / own[3 * k].xy * float2(1, -1);
    float2 ru = 0.5 + ray * sc;
    float spread = own[3 * k + 2].y;
    float4 s = 0;
    [branch] if (spread > 0) {
        uint w, h;
        t.GetDimensions(w, h);
        float2 ux = rdx * sc * spread, uy = rdy * sc * spread;   // a tap's step in the texture
        float lod = log2(max(max(length(ux * float2(w, h)), length(uy * float2(w, h))), 1));
        [unroll] for (int a = -1; a <= 1; ++a)
            [unroll] for (int b = -1; b <= 1; ++b) {
                float2 u = ru + a * ux + b * uy;
                float4 v = t.SampleLevel(smp, u, lod);
                if (any(u < 0) || any(u > 1)) v = 0;             // the sampler clamps: nothing past the shape
                if (v.a > s.a) s = v;
            }
    } else {
        s = t.Sample(smp, ru);
        if (any(ru < 0) || any(ru > 1)) s = 0;
    }
    float3 c = s.rgb * own[3 * k + 1].rgb;
    if (own[3 * k + 2].x > 0.5) c = EncodeSrgb(saturate(c));
    return float4(saturate(c), saturate(s.a * own[3 * k + 1].a));
}
// [Scope] bGameReticle (game.x 1): the game's scope overlay (ScopeMenu's frame, GameReticle.cpp), a square round its movie's middle as
// tall as the movie, with mipmaps, premultiplied as Scaleform drew it onto nothing: its clear circle, game.y of the square's half
// ([Scope] fGameReticleAperture), on the field stop. f, fdx, fdy: the ray in the field stop's radius, and its ddx, ddy. game.z: [Scope]
// fReticleSpreadPixels, as OwnLayer's.
float4 GameLayer(float2 f, float2 fdx, float2 fdy)
{
    float2 sc = 0.5 * game.y * float2(1, -1);
    float2 gu = 0.5 + f * sc;
    float spread = game.z;
    float4 s = 0;
    [branch] if (spread > 0) {
        uint w, h;
        gameTex.GetDimensions(w, h);
        float2 ux = fdx * sc * spread, uy = fdy * sc * spread;
        float lod = log2(max(max(length(ux * float2(w, h)), length(uy * float2(w, h))), 1));
        [unroll] for (int a = -1; a <= 1; ++a)
            [unroll] for (int b = -1; b <= 1; ++b) {
                float2 u = gu + a * ux + b * uy;
                float4 v = gameTex.SampleLevel(smp, u, lod);
                if (any(u < 0) || any(u > 1)) v = 0;
                if (v.a > s.a) s = v;
            }
    } else {
        s = gameTex.Sample(smp, gu);
        if (any(gu < 0) || any(gu > 1)) s = 0;
    }
    return s;
}
float4 PSScope(VSOut i) : SV_Target
{
    // Hidden where the eye's depth has something more than glowQ.x units nearer ([Scope] bScreenDepth for a recon screen, bEyepieceDepth
    // for a round eyepiece; glowDepth as PSGlow's, in units): the scope's own rim over a screen's edge, a hand.
    if (glowDepth.x > 0.5 && i.units - glowQ.x > SceneMetres(i.pos.xy)) discard;
    // frameColour.w 1: the quad is a recon screen (sScreenShapes), and the picture fills it as a display, whatever the eye: glow.zw the
    // shares of its half extents shown (ScopeLogic.h's SampleScreen), the crosshair at its middle in the shorter half's share.
    [branch] if (frameColour.w > 0.5) {
        float3 sc = tex.Sample(smp, 0.5 + (i.uv - 0.5) * glow.zw).rgb;
        float2 e = glow.zw * glow.xy;
        float2 sf = (i.uv * 2 - 1) * float2(1, -1) * e / max(min(e.x, e.y), 1e-6);
        float2 sq = abs(sf), saa = max(fwidth(sf), 1e-5);
        float sacross = saturate(((sq.x < 0.5 ? 1 : 3) * frame.x - sq.y) / saa.y + 0.5);
        float sdown = saturate(((sq.y < 0.5 ? 1 : 3) * frame.x - sq.x) / saa.x + 0.5);
        return float4(lerp(sc, colour.rgb, max(sacross, sdown) * colour.a), 1);
    }
    bool win = scopeWin.x > 0.5;
    float2 p = (i.uv * 2 - 1) * float2(1, -1) * (win ? scopeWin.yz : frame2.ww);   // the point on the disc: right and up of its middle
    float pr = length(p);
    float onDisc;
    [branch] if (win) {
        float2 e = scopeWin.yz - abs(p), ea = max(fwidth(p), 1e-5);
        onDisc = saturate(e.x / ea.x + 0.5) * saturate(e.y / ea.y + 0.5);
    } else onDisc = saturate((frame2.w - pr) / max(fwidth(pr), 1e-5) + 0.5);
    float2 t = (p - frame2.xy) / frame2.z;                       // SampleDisc's tx, ty
    float2 tdx = ddx(t), tdy = ddy(t);                           // for OwnLayer's spread, out of its branches
    float2 uv = float2(0.5 + 0.5 * t.x / glow.x, 0.5 - 0.5 * t.y / glow.y);
    float2 f = t / frame.w;                                      // in the field stop's radius
    float fr = length(f);
    float inField;
    [branch] if (win) {
        float2 g = glow.xy - abs(t), ga = max(fwidth(t), 1e-6);
        inField = saturate(g.x / ga.x + 0.5) * saturate(g.y / ga.y + 0.5);
    } else inField = saturate((1 - fr) / max(fwidth(fr), 1e-5) + 0.5);
    float2 c = frame2.xy + t * (frame2.z - frameColour.x);       // where the ray crosses the exit pupil's plane
    float lit = saturate((frameColour.y - length(c)) / max(frameColour.z, 1e-4) + 0.5);
    float3 col = tex.Sample(smp, uv).rgb * (win ? 1 : 1 - frame.z * smoothstep(1 - frame.y, 1, fr));
    float2 q = abs(f), aa = max(fwidth(f), 1e-5);
    float across = saturate(((q.x < 0.5 ? 1 : 3) * frame.x - q.y) / aa.y + 0.5);   // the horizontal line
    float down = saturate(((q.y < 0.5 ? 1 : 3) * frame.x - q.x) / aa.x + 0.5);     // the vertical one
    col = lerp(col, colour.rgb, max(across, down) * colour.a);
    [branch] if (scopeWin.w > 0.5) { float4 o = OwnLayer(ownTex0, t, tdx, tdy, 0); col = lerp(col, o.rgb, o.a); }
    [branch] if (scopeWin.w > 1.5) { float4 o = OwnLayer(ownTex1, t, tdx, tdy, 1); col = lerp(col, o.rgb, o.a); }
    [branch] if (game.x > 0.5) { float4 g = GameLayer(f, tdx / frame.w, tdy / frame.w); col = col * (1 - g.a) + g.rgb; }
    return win ? float4(col * (inField * lit * onDisc), inField * lit * onDisc) : float4(col * (inField * lit * onDisc), onDisc);
}

float4 PSMain(VSOut i) : SV_Target
{
    float4 t = tex.Sample(smp, i.uv);
    float3 c = t.rgb;
    if (colour.a > 0) c = dot(c, float3(0.2126, 0.7152, 0.0722)) * colour.rgb;   // a tint: its brightness in this colour
    c = Graded(c);
    if (opts.x > 0.5) c = EncodeSrgb(c);
    // opts.y: 0 opaque, 1 straight alpha, 2 premultiplied (the colour already carries its alpha, as ImGui's picture over a clear target
    // does), so the alpha multiplier scales the colour too; 3 keyed: straight alpha that's solid wherever the source isn't black, for a
    // target cleared to black whose alpha the game leaves at 0 (ExamineMenu's model in render target 25); 4 told apart: solid where the
    // source differs by 6 of 255 or more both from refTex and from refTex at frame.x of its brightness; where it matches the shaded one,
    // black at 1 - frame.x, and where it matches refTex, clear (the flat screen against the world before its UI, which the console's
    // backdrop halves inside its box).
    if (opts.y > 1.5 && opts.y < 2.5) c *= opts.z;
    float a = opts.y > 2.5 ? saturate(max(t.r, max(t.g, t.b)) * 255) : opts.y > 0.5 ? t.a : 1;
    // opts.y 5, under: keyed as 3, but under refTex, a copy of the target with straight alpha, as the flat screen draws its UI over
    // the model: the copy's own colour over the model by its alpha, written with no blending.
    [branch] if (opts.y > 4.5) {
        const float4 l = refTex.Sample(smp, i.uv);
        const float o = l.a + a * (1 - l.a);
        c = (l.rgb * l.a + c * a * (1 - l.a)) / max(o, 1e-4);
        return float4(c, o);
    }
    [branch] if (opts.y > 3.5) {
        const float3 r = refTex.Sample(smp, i.uv).rgb;
        // frame.y 1: any even darkening from frame.x to none is the backdrop, its share fitted here: the soft band at the top of the
        // console's box takes the world from 0.96 to 0.5 over 14 rows (cst1), which matched neither and showed as the flat world.
        const float k = frame.y > 0.5 ? clamp(dot(t.rgb, r) / max(dot(r, r), 1e-6), frame.x, 1) : frame.x;
        const float3 dw = abs(t.rgb - r), ds = abs(t.rgb - r * k);
        const float notWorld = saturate(max(dw.r, max(dw.g, dw.b)) * 42.5), notShaded = saturate(max(ds.r, max(ds.g, ds.b)) * 42.5);
        const float ui = min(notWorld, notShaded);   // neither the world as it was nor the world under the shade
        const float shade = (1 - k) * notWorld;   // outside the backdrop the world is as it was: nothing over it
        a = ui + (1 - ui) * shade;
        c *= ui / max(a, 1e-4);
    }
    return float4(c, a * opts.z);
}
)";
        // Compiled after kHlsl, as its own source: a mistake in it leaves the other passes as they were.
        const char* kAntialiasHlsl = R"(
// [Stereo] bEdgeAntialias: smoothed edges for each eye when nothing else antialiases it: DLSS off, the game's TAA off in stereo, and its
// FXAA among the image-space effects that run after the eye's picture is taken. Written from the published outline of FXAA's quality
// path (Lottes, NVIDIA, 2009 to 2011), not its code: where the perceptual brightness steps by more than its surroundings, tell a step
// across rows from one across columns, walk along it both ways to its ends, and sample across it by how near the nearer end is; and
// by how far the pixel stands out of its 3x3 neighbourhood, for steps thinner than a pixel. Pixels with no step are sharpened as
// PSSharpen has them (opts.w), from the same four neighbours.
static const float kEdgeSteps[10] = { 1, 1, 1, 1, 1.5, 2, 2, 4, 8, 8 };
float LumaOf(float3 c) { return dot(c, float3(0.299, 0.587, 0.114)); }
float3 EyeAt(float2 uv) { return EncodeSrgb(tex.SampleLevel(smp, uv, 0).rgb); }
float LumaAt(int2 p) { return LumaOf(EncodeSrgb(tex.Load(int3(p, 0)).rgb)); }
float4 PSAntialias(VSOut i) : SV_Target
{
    int w, h;
    tex.GetDimensions(w, h);
    int2 p = int2(i.pos.xy);
    float2 px = 1.0 / float2(w, h);
    float2 uv = (float2(p) + 0.5) * px;
    int2 lo2 = max(p - 1, 0), hi2 = min(p + 1, int2(w - 1, h - 1));
    float3 e = EncodeSrgb(tex.Load(int3(p, 0)).rgb);
    float3 b = EncodeSrgb(tex.Load(int3(p.x, lo2.y, 0)).rgb);   // above
    float3 d = EncodeSrgb(tex.Load(int3(lo2.x, p.y, 0)).rgb);   // left
    float3 f = EncodeSrgb(tex.Load(int3(hi2.x, p.y, 0)).rgb);   // right
    float3 g = EncodeSrgb(tex.Load(int3(p.x, hi2.y, 0)).rgb);   // below
    float lm = LumaOf(e), lu = LumaOf(b), ll = LumaOf(d), lr = LumaOf(f), ld = LumaOf(g);
    float lo = min(lm, min(min(lu, ld), min(ll, lr)));
    float hi = max(lm, max(max(lu, ld), max(ll, lr)));
    float range = hi - lo;
    [branch] if (range < max(0.0312, hi * 0.125)) {
        [branch] if (opts.w <= 0) return float4(saturate(Graded(e)), 1);
        float3 clo = min(e, min(b, min(d, min(f, g))));
        float3 chi = max(e, max(b, max(d, max(f, g))));
        float3 amount = sqrt(saturate(min(clo, 1.0 - chi) * rcp(max(chi, 1e-4))));
        float3 lobe = amount * -rcp(lerp(8.0, 5.0, opts.w));
        return float4(saturate(Graded((e + (b + d + f + g) * lobe) * rcp(1.0 + 4.0 * lobe))), 1);
    }
    float lul = LumaAt(lo2), lur = LumaAt(int2(hi2.x, lo2.y)), ldl = LumaAt(int2(lo2.x, hi2.y)), ldr = LumaAt(hi2);
    // A step across rows (a horizontal edge) bends the columns' brightness; one across columns bends the rows'.
    float acrossRows = abs(lul + ldl - 2 * ll) + 2 * abs(lu + ld - 2 * lm) + abs(lur + ldr - 2 * lr);
    float acrossCols = abs(lul + lur - 2 * lu) + 2 * abs(ll + lr - 2 * lm) + abs(ldl + ldr - 2 * ld);
    bool rows = acrossRows >= acrossCols;
    // The step lies toward the neighbour across it that differs more.
    float l1 = rows ? lu : ll, l2 = rows ? ld : lr;
    float g1 = abs(l1 - lm), g2 = abs(l2 - lm);
    bool toLow = g1 >= g2;
    float across = (rows ? px.y : px.x) * (toLow ? -1 : 1);
    float stepLuma = 0.5 * (lm + (toLow ? l1 : l2));
    float enough = 0.25 * max(g1, g2);
    float2 along = rows ? float2(px.x, 0) : float2(0, px.y);
    float2 onStep = uv + (rows ? float2(0, 0.5 * across) : float2(0.5 * across, 0));
    // Walk both ways until the brightness along the step's line leaves the step's own by a quarter of the step.
    float2 uvN = onStep - along, uvP = onStep + along;
    float dN = LumaOf(EyeAt(uvN)) - stepLuma, dP = LumaOf(EyeAt(uvP)) - stepLuma;
    bool endN = abs(dN) >= enough, endP = abs(dP) >= enough;
    [loop] for (int k = 1; k < 10 && !(endN && endP); ++k) {
        [branch] if (!endN) { uvN -= along * kEdgeSteps[k]; dN = LumaOf(EyeAt(uvN)) - stepLuma; endN = abs(dN) >= enough; }
        [branch] if (!endP) { uvP += along * kEdgeSteps[k]; dP = LumaOf(EyeAt(uvP)) - stepLuma; endP = abs(dP) >= enough; }
    }
    float distN = rows ? uv.x - uvN.x : uv.y - uvN.y;
    float distP = rows ? uvP.x - uv.x : uvP.y - uv.y;
    bool nearN = distN < distP;
    // Sample across only where the nearer end turns the other way from this pixel: that end is where the step begins.
    bool turns = ((nearN ? dN : dP) < 0) != (lm < stepLuma);
    float edgeShare = turns ? 0.5 - min(distN, distP) / (distN + distP) : 0;
    float avg = (2 * (lu + ld + ll + lr) + lul + lur + ldl + ldr) / 12.0;
    float sub = smoothstep(0, 1, saturate(abs(avg - lm) / range));
    float share = max(edgeShare, sub * sub * 0.75);
    float2 at = uv + (rows ? float2(0, share * across) : float2(share * across, 0));
    return float4(saturate(Graded(EyeAt(at))), 1);
}
)";
        ID3D11VertexShader* g_vs = nullptr;
        ID3D11VertexShader* g_vsQuad = nullptr;
        ID3D11PixelShader*  g_ps = nullptr;
        ID3D11PixelShader*  g_psSolid = nullptr;
        ID3D11PixelShader*  g_psSharpen = nullptr;
        ID3D11PixelShader*  g_psAntialias = nullptr;
        ID3D11PixelShader*  g_psFramed = nullptr;
        ID3D11VertexShader* g_vsGlow = nullptr;
        ID3D11PixelShader*  g_psGlow = nullptr;
        ID3D11PixelShader*  g_psScope = nullptr;
        ID3D11PixelShader*  g_psFrameLine = nullptr;
        ID3D11SamplerState* g_sampler = nullptr;
        ID3D11Buffer*       g_cb = nullptr;
        ID3D11RasterizerState*   g_raster = nullptr;
        ID3D11DepthStencilState* g_depth = nullptr;
        ID3D11BlendState*        g_blend = nullptr;
        ID3D11BlendState*        g_blendAlpha = nullptr;
        ID3D11BlendState*        g_blendPremul = nullptr;
        ID3D11BlendState*        g_blendMax = nullptr;     // DrawMax: each channel the larger of the two
        ID3D11Device*       g_device = nullptr;
        bool                g_ready = false;

        using shader::D3DCompileFn;

        ID3DBlob* Compile(D3DCompileFn a_compile, const char* a_entry, const char* a_target)
        {
            return shader::Compile(a_compile, kHlsl, "ngvr_blit", a_entry, a_target, "blit");
        }
    }

    ID3D11Texture2D* WithMips(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, MipCopy& a_copy)
    {
        if (!a_src || !a_ctx || !g_ready || !GetSettings().uiMips) return a_src;
        D3D11_TEXTURE2D_DESC sd{};
        a_src->GetDesc(&sd);
        if (a_copy.tex) {
            D3D11_TEXTURE2D_DESC cd{};
            a_copy.tex->GetDesc(&cd);
            if (cd.Width != sd.Width || cd.Height != sd.Height || cd.Format != sd.Format) {
                a_copy.srv->Release(); a_copy.srv = nullptr;
                a_copy.tex->Release(); a_copy.tex = nullptr;
            }
        }
        if (!a_copy.tex) {
            auto d = sd;
            d.MipLevels = 4;   // a quarter of a quarter is as small as a UI gets on anything it's drawn on
            d.ArraySize = 1;
            d.SampleDesc = { 1, 0 };
            d.Usage = D3D11_USAGE_DEFAULT;
            d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
            d.CPUAccessFlags = 0;
            d.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
            if (FAILED(g_device->CreateTexture2D(&d, nullptr, &a_copy.tex))) { a_copy.tex = nullptr; return a_src; }
            if (FAILED(g_device->CreateShaderResourceView(a_copy.tex, nullptr, &a_copy.srv))) {
                a_copy.srv = nullptr;
                a_copy.tex->Release(); a_copy.tex = nullptr;
                return a_src;
            }
            REX::INFO("blit: mipmaps for a {}x{} texture, format {}", d.Width, d.Height, static_cast<int>(d.Format));
        }
        a_ctx->CopySubresourceRegion(a_copy.tex, 0, 0, 0, 0, a_src, 0, nullptr);
        a_ctx->GenerateMips(a_copy.srv);
        return a_copy.tex;
    }

    bool Init(ID3D11Device* a_device)
    {
        if (g_ready) return true;
        g_device = a_device;
        // d3dcompiler_47 is a Windows system DLL; Proton has its own. Loaded by hand so a missing one is a log line, not a crash.
        auto* lib = REX::W32::LoadLibraryW(L"d3dcompiler_47.dll");
        auto compile = lib ? reinterpret_cast<D3DCompileFn>(REX::W32::GetProcAddress(lib, "D3DCompile")) : nullptr;
        if (!compile) { REX::ERROR("blit: d3dcompiler_47.dll / D3DCompile not found; the headset can't get converted frames"); return false; }
        auto* vs = Compile(compile, "VSMain", "vs_5_0");
        auto* ps = Compile(compile, "PSMain", "ps_5_0");
        auto* vq = Compile(compile, "VSQuad", "vs_5_0");
        auto* pc = Compile(compile, "PSSolid", "ps_5_0");
        auto* pz = Compile(compile, "PSSharpen", "ps_5_0");
        auto* pf = Compile(compile, "PSFramed", "ps_5_0");
        auto* vg = Compile(compile, "VSGlow", "vs_5_0");
        auto* pg = Compile(compile, "PSGlow", "ps_5_0");
        auto* po = Compile(compile, "PSScope", "ps_5_0");
        auto* pl = Compile(compile, "PSFrameLine", "ps_5_0");
        if (!vs || !ps || !vq || !pc || !pz || !pf || !vg || !pg || !po || !pl) { for (auto* b : { vs, ps, vq, pc, pz, pf, vg, pg, po, pl }) if (b) b->Release(); return false; }
        bool ok = SUCCEEDED(a_device->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, &g_vs)) &&
                  SUCCEEDED(a_device->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, &g_ps)) &&
                  SUCCEEDED(a_device->CreateVertexShader(vq->GetBufferPointer(), vq->GetBufferSize(), nullptr, &g_vsQuad)) &&
                  SUCCEEDED(a_device->CreatePixelShader(pc->GetBufferPointer(), pc->GetBufferSize(), nullptr, &g_psSolid)) &&
                  SUCCEEDED(a_device->CreatePixelShader(pz->GetBufferPointer(), pz->GetBufferSize(), nullptr, &g_psSharpen)) &&
                  SUCCEEDED(a_device->CreatePixelShader(pf->GetBufferPointer(), pf->GetBufferSize(), nullptr, &g_psFramed)) &&
                  SUCCEEDED(a_device->CreateVertexShader(vg->GetBufferPointer(), vg->GetBufferSize(), nullptr, &g_vsGlow)) &&
                  SUCCEEDED(a_device->CreatePixelShader(pg->GetBufferPointer(), pg->GetBufferSize(), nullptr, &g_psGlow)) &&
                  SUCCEEDED(a_device->CreatePixelShader(po->GetBufferPointer(), po->GetBufferSize(), nullptr, &g_psScope)) &&
                  SUCCEEDED(a_device->CreatePixelShader(pl->GetBufferPointer(), pl->GetBufferSize(), nullptr, &g_psFrameLine));
        for (auto* b : { vs, ps, vq, pc, pz, pf, vg, pg, po, pl }) b->Release();
        // [Stereo] bEdgeAntialias's pass on its own, made whether the key is on or not, so the menu can turn it on: without it the
        // eyes go as before.
        {
            const std::string source = std::string(kHlsl) + kAntialiasHlsl;
            if (auto* pa = shader::Compile(compile, source.c_str(), "ngvr_blit_aa", "PSAntialias", "ps_5_0", "blit")) {
                if (FAILED(a_device->CreatePixelShader(pa->GetBufferPointer(), pa->GetBufferSize(), nullptr, &g_psAntialias))) g_psAntialias = nullptr;
                pa->Release();
            }
            REX::INFO("blit: bEdgeAntialias's pass {}", g_psAntialias ? "ready" : "didn't compile; the eyes go without it");
        }
        D3D11_SAMPLER_DESC sd{};
        sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;   // no different on a texture with no mipmaps
        sd.MipLODBias = GetSettings().uiMipBias;
        sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.MaxLOD = D3D11_FLOAT32_MAX;
        ok = ok && SUCCEEDED(a_device->CreateSamplerState(&sd, &g_sampler));
        D3D11_BUFFER_DESC bd{};
        bd.ByteWidth = 384; bd.Usage = D3D11_USAGE_DYNAMIC; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER; bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        ok = ok && SUCCEEDED(a_device->CreateBuffer(&bd, nullptr, &g_cb));
        D3D11_RASTERIZER_DESC rd{};
        rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; rd.DepthClipEnable = TRUE;
        ok = ok && SUCCEEDED(a_device->CreateRasterizerState(&rd, &g_raster));
        D3D11_DEPTH_STENCIL_DESC dd{};
        dd.DepthEnable = FALSE; dd.StencilEnable = FALSE;
        ok = ok && SUCCEEDED(a_device->CreateDepthStencilState(&dd, &g_depth));
        D3D11_BLEND_DESC bld{};
        bld.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        ok = ok && SUCCEEDED(a_device->CreateBlendState(&bld, &g_blend));
        bld.RenderTarget[0].BlendEnable = TRUE;
        bld.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
        bld.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
        bld.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
        bld.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
        bld.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
        bld.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
        ok = ok && SUCCEEDED(a_device->CreateBlendState(&bld, &g_blendAlpha));
        bld.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;   // premultiplied
        ok = ok && SUCCEEDED(a_device->CreateBlendState(&bld, &g_blendPremul));
        bld.RenderTarget[0].SrcBlend = bld.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
        bld.RenderTarget[0].SrcBlendAlpha = bld.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
        bld.RenderTarget[0].BlendOp = bld.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_MAX;
        ok = ok && SUCCEEDED(a_device->CreateBlendState(&bld, &g_blendMax));
        g_ready = ok;
        REX::INFO("blit: {}", ok ? "shaders ready" : "creating objects FAILED");
        return ok;
    }

    namespace
    {
        struct Job
        {
            ID3D11Texture2D* src = nullptr;   // null: a solid colour
            ID3D11Texture2D* dst = nullptr;
            bool srgb = false, clear = false, blend = false;
            bool premultiplied = false;       // with blend: the source's colour already carries its alpha
            bool keyed = false;               // with blend: solid wherever the source isn't black, its own alpha unread
            bool under = false;               // with ref, a copy of the target: keyed, but under that copy (no blending)
            bool max = false;                 // with blend and premultiplied: each channel the larger of source and target (DrawMax)
            ID3D11Texture2D* ref = nullptr;   // with a source of its size: written solid where the source differs from it, clear where not
            float refShade = 1.0f;            // with ref: the share of it the source has where nothing's drawn over it
            bool refAnyShade = false;         // with ref: any share from refShade to 1 counts as the backdrop's
            const float* rect = nullptr;
            const float* srcRect = nullptr;
            const float* shapeUv = nullptr;   // with frame: the part of the frame's quad these corners are, {u, v, width, height}
            const float (*corners)[4] = nullptr;   // a quad in clip space, rather than the fullscreen triangle
            const float* colour = nullptr;
            const float* tint = nullptr;      // with a source: its brightness in this colour (rgb, a > 0)
            const FrameLook* frame = nullptr; // with a source and corners: the Pip-Boy's frame, premultiplied over the target
            const GlowLook* glow = nullptr;   // with corners and no source: a laser's light, premultiplied over the target
            const float* halfWidth = nullptr; // with glow: each corner's half-width
            const ScopeLook* scope = nullptr; // with a source and corners: the scope's picture on its eyepiece, premultiplied over the target
            float alpha = 1.0f;
            float sharpen = 0.0f;   // over 0: contrast adaptive sharpening, which needs a source the size of the target
            bool antialias = false; // PSAntialias: edges smoothed, the rest sharpened by sharpen; a source the size of the target
            const float* grade = nullptr;   // with a source, PSMain or PSSharpen: {share of the way to grey, brightness}
        };
        bool Run(ID3D11DeviceContext* a_ctx, const Job& a_job);
    }

    bool DrawQuad(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, const float a_corners[4][4], bool a_blend, bool a_clear, const float* a_srcRect, float a_alpha, bool a_srgbEncode, const float* a_tint, bool a_premultiplied)
    {
        Job j; j.src = a_src; j.dst = a_dst; j.corners = a_corners; j.blend = a_blend; j.clear = a_clear; j.srcRect = a_srcRect; j.alpha = a_alpha; j.srgb = a_srgbEncode; j.tint = a_tint; j.premultiplied = a_premultiplied;
        return Run(a_ctx, j);
    }

    bool DrawFramed(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, const float a_corners[4][4], const FrameLook& a_look, const float* a_tint, const float* a_shapeUv)
    {
        Job j; j.src = a_src; j.dst = a_dst; j.corners = a_corners; j.frame = &a_look; j.tint = a_tint; j.blend = true; j.shapeUv = a_shapeUv;
        return Run(a_ctx, j);
    }

    bool DrawFrameLine(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_dst, const float a_corners[4][4], const FrameLook& a_look, const float* a_shapeUv)
    {
        Job j; j.dst = a_dst; j.corners = a_corners; j.frame = &a_look; j.blend = true; j.shapeUv = a_shapeUv;
        return Run(a_ctx, j);
    }

    bool DrawGlow(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_dst, const float a_corners[4][4], const float* a_halfWidth, const GlowLook& a_look)
    {
        Job j; j.dst = a_dst; j.corners = a_corners; j.glow = &a_look; j.halfWidth = a_halfWidth; j.blend = true;
        return Run(a_ctx, j);
    }

    bool DrawScope(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, const float a_corners[4][4], const ScopeLook& a_look)
    {
        Job j; j.src = a_src; j.dst = a_dst; j.corners = a_corners; j.scope = &a_look; j.blend = true;
        return Run(a_ctx, j);
    }

    bool DrawSolid(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_dst, const float a_corners[4][4], const float a_rgba[4])
    {
        Job j; j.dst = a_dst; j.corners = a_corners; j.colour = a_rgba; j.blend = true;
        return Run(a_ctx, j);
    }

    bool DrawSharpened(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, float a_amount)
    {
        Job j; j.src = a_src; j.dst = a_dst; j.srgb = true; j.sharpen = a_amount;
        return Run(a_ctx, j);
    }

    bool DrawEye(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, float a_sharpen, const float* a_grade, bool a_antialias)
    {
        Job j; j.src = a_src; j.dst = a_dst; j.srgb = true; j.sharpen = a_sharpen; j.grade = a_grade; j.antialias = a_antialias;
        return Run(a_ctx, j);
    }

    bool DrawMax(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, bool a_clear)
    {
        Job j; j.src = a_src; j.dst = a_dst; j.clear = a_clear; j.blend = true; j.premultiplied = true; j.max = true;
        return Run(a_ctx, j);
    }

    bool DrawKeyed(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, const float* a_rect, const float* a_srcRect)
    {
        Job j; j.src = a_src; j.dst = a_dst; j.rect = a_rect; j.srcRect = a_srcRect; j.blend = true; j.keyed = true;
        return Run(a_ctx, j);
    }

    bool DrawKeyedUnder(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, ID3D11Texture2D*& a_copy)
    {
        if (!g_ready || !a_ctx || !a_src || !a_dst) return false;
        D3D11_TEXTURE2D_DESC dd{};
        a_dst->GetDesc(&dd);
        if (a_copy) {
            D3D11_TEXTURE2D_DESC cd{};
            a_copy->GetDesc(&cd);
            if (cd.Width != dd.Width || cd.Height != dd.Height || cd.Format != dd.Format) { a_copy->Release(); a_copy = nullptr; }
        }
        if (!a_copy) {
            auto d = dd;
            d.MipLevels = 1;
            d.ArraySize = 1;
            d.SampleDesc = { 1, 0 };
            d.Usage = D3D11_USAGE_DEFAULT;
            d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            d.CPUAccessFlags = 0;
            d.MiscFlags = 0;
            if (dd.SampleDesc.Count != 1 || dd.MipLevels != 1 || FAILED(g_device->CreateTexture2D(&d, nullptr, &a_copy))) { a_copy = nullptr; return false; }
            REX::INFO("blit: a {}x{} copy for drawing under, format {}", d.Width, d.Height, static_cast<int>(d.Format));
        }
        a_ctx->CopyResource(a_copy, a_dst);
        Job j; j.src = a_src; j.dst = a_dst; j.ref = a_copy; j.under = true; j.keyed = true;
        return Run(a_ctx, j);
    }

    bool DrawToldApart(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_ref, float a_shade, ID3D11Texture2D* a_dst, const float* a_rect, const float* a_srcRect, bool a_anyShade)
    {
        if (!a_ref) return false;
        D3D11_TEXTURE2D_DESC sd{}, rd{};
        a_src->GetDesc(&sd); a_ref->GetDesc(&rd);
        if (sd.Width != rd.Width || sd.Height != rd.Height) return false;
        Job j; j.src = a_src; j.ref = a_ref; j.refShade = std::clamp(a_shade, 0.0f, 1.0f); j.refAnyShade = a_anyShade; j.dst = a_dst; j.rect = a_rect; j.srcRect = a_srcRect;
        return Run(a_ctx, j);
    }

    bool DrawPremultipliedOver(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst)
    {
        Job j; j.src = a_src; j.dst = a_dst; j.blend = true; j.premultiplied = true;
        return Run(a_ctx, j);
    }

    bool Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D* a_dst, bool a_srgbEncode, const float* a_rect, bool a_clear, bool a_blend, const float* a_srcRect)
    {
        Job j; j.src = a_src; j.dst = a_dst; j.srgb = a_srgbEncode; j.rect = a_rect; j.clear = a_clear; j.blend = a_blend; j.srcRect = a_srcRect;
        return Run(a_ctx, j);
    }

    namespace
    {
    bool Run(ID3D11DeviceContext* a_ctx, const Job& a_job)

    {
        ID3D11Texture2D* a_src = a_job.src;
        ID3D11Texture2D* a_dst = a_job.dst;
        const float* a_rect = a_job.rect;
        const float* a_srcRect = a_job.srcRect;
        const bool a_srgbEncode = a_job.srgb, a_clear = a_job.clear, a_blend = a_job.blend;
        if (!g_ready || !a_dst || (!a_src && !a_job.colour && !a_job.glow && !a_job.frame) || ((a_job.glow || (a_job.frame && !a_src)) && !a_job.corners)) return false;
        ID3D11ShaderResourceView* srv = nullptr;
        ID3D11RenderTargetView* rtv = nullptr;
        ID3D11ShaderResourceView* refSrv = nullptr;
        if ((a_src && FAILED(g_device->CreateShaderResourceView(a_src, nullptr, &srv))) || FAILED(g_device->CreateRenderTargetView(a_dst, nullptr, &rtv))
            || (a_job.ref && FAILED(g_device->CreateShaderResourceView(a_job.ref, nullptr, &refSrv)))) {
            if (srv) srv->Release(); if (rtv) rtv->Release(); if (refSrv) refSrv->Release();
            return false;
        }
        D3D11_TEXTURE2D_DESC dd{}, sd{};
        a_dst->GetDesc(&dd);
        if (a_src) a_src->GetDesc(&sd);

        // Save what we touch.
        ID3D11RenderTargetView* oldRtv[8]{}; ID3D11DepthStencilView* oldDsv = nullptr;
        a_ctx->OMGetRenderTargets(8, oldRtv, &oldDsv);
        UINT nvp = 1; D3D11_VIEWPORT oldVp{}; a_ctx->RSGetViewports(&nvp, &oldVp);
        ID3D11VertexShader* oldVs = nullptr; ID3D11PixelShader* oldPs = nullptr; ID3D11GeometryShader* oldGs = nullptr;
        ID3D11HullShader* oldHs = nullptr; ID3D11DomainShader* oldDs = nullptr;
        a_ctx->VSGetShader(&oldVs, nullptr, nullptr); a_ctx->PSGetShader(&oldPs, nullptr, nullptr); a_ctx->GSGetShader(&oldGs, nullptr, nullptr);
        a_ctx->HSGetShader(&oldHs, nullptr, nullptr); a_ctx->DSGetShader(&oldDs, nullptr, nullptr);
        ID3D11InputLayout* oldLayout = nullptr; a_ctx->IAGetInputLayout(&oldLayout);
        D3D11_PRIMITIVE_TOPOLOGY oldTopo{}; a_ctx->IAGetPrimitiveTopology(&oldTopo);
        ID3D11ShaderResourceView* oldSrv = nullptr; a_ctx->PSGetShaderResources(0, 1, &oldSrv);
        ID3D11ShaderResourceView* oldSrv1 = nullptr; a_ctx->PSGetShaderResources(1, 1, &oldSrv1);
        ID3D11ShaderResourceView* oldSrv2 = nullptr; if (refSrv) a_ctx->PSGetShaderResources(2, 1, &oldSrv2);
        ID3D11ShaderResourceView* ownSrv[3]{ a_job.scope && a_job.scope->ownCount > 0 ? a_job.scope->own[0].texture : nullptr,
                                             a_job.scope && a_job.scope->ownCount > 1 ? a_job.scope->own[1].texture : nullptr,
                                             a_job.scope ? a_job.scope->game : nullptr };
        const bool anyOwn = ownSrv[0] || ownSrv[2];
        ID3D11ShaderResourceView* oldOwn[3]{}; if (anyOwn) a_ctx->PSGetShaderResources(3, 3, oldOwn);
        ID3D11SamplerState* oldSampler = nullptr; a_ctx->PSGetSamplers(0, 1, &oldSampler);
        ID3D11Buffer* oldCb = nullptr; a_ctx->PSGetConstantBuffers(0, 1, &oldCb);
        ID3D11Buffer* oldVsCb = nullptr; a_ctx->VSGetConstantBuffers(0, 1, &oldVsCb);
        ID3D11RasterizerState* oldRaster = nullptr; a_ctx->RSGetState(&oldRaster);
        ID3D11DepthStencilState* oldDepth = nullptr; UINT oldStencilRef = 0; a_ctx->OMGetDepthStencilState(&oldDepth, &oldStencilRef);
        ID3D11BlendState* oldBlend = nullptr; float oldBlendFactor[4]{}; UINT oldSampleMask = 0; a_ctx->OMGetBlendState(&oldBlend, oldBlendFactor, &oldSampleMask);

        // Draw.
        D3D11_MAPPED_SUBRESOURCE m{};
        if (SUCCEEDED(a_ctx->Map(g_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
            float params[96]{ a_srgbEncode ? 1.0f : 0.0f, a_job.under ? 5.0f : a_job.ref ? 4.0f : a_blend ? (a_job.keyed ? 3.0f : a_job.premultiplied ? 2.0f : 1.0f) : 0.0f, a_job.alpha, a_job.sharpen, 0, 0, 1, 1 };
            if (a_job.corners) std::memcpy(params + 8, a_job.corners, 16 * sizeof(float));
            if (a_job.colour) std::memcpy(params + 24, a_job.colour, 4 * sizeof(float));
            else if (a_job.tint) std::memcpy(params + 24, a_job.tint, 4 * sizeof(float));
            if (const auto* o = a_job.scope) {
                std::memcpy(params + 24, o->reticle, 4 * sizeof(float));
                params[28] = o->reticleWidth; params[29] = o->rimShare; params[30] = o->rimDarkness; params[31] = o->tanField;
                params[32] = o->eye[0]; params[33] = o->eye[1]; params[34] = o->eye[2]; params[35] = o->radius;
                params[36] = o->relief; params[37] = o->pupil; params[38] = o->edge;
                params[40] = o->tanX; params[41] = o->tanY;
                params[39] = o->screen ? 1.0f : 0.0f; params[42] = o->cropX; params[43] = o->cropY;
                params[64] = o->window ? 1.0f : 0.0f; params[65] = o->halfWidth; params[66] = o->halfHeight;
                // [Scope] sReticleShapes: the scope's own reticle's layers, a texture whose view decodes sRGB encoded again, as the picture is.
                int layers = 0;
                for (int k = 0; k < 2 && k < o->ownCount; ++k) {
                    if (!o->own[k].texture) break;
                    float* const l = params + 68 + 12 * layers++;
                    l[0] = o->own[k].halfX; l[1] = o->own[k].halfY; l[2] = o->own[k].ahead; l[9] = o->ownSpread;
                    std::memcpy(l + 4, o->own[k].colour, 4 * sizeof(float));
                    D3D11_SHADER_RESOURCE_VIEW_DESC vd{};
                    o->own[k].texture->GetDesc(&vd);
                    switch (vd.Format) {
                    case DXGI_FORMAT_BC1_UNORM_SRGB: case DXGI_FORMAT_BC2_UNORM_SRGB: case DXGI_FORMAT_BC3_UNORM_SRGB: case DXGI_FORMAT_BC7_UNORM_SRGB:
                    case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB: case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB: case DXGI_FORMAT_B8G8R8X8_UNORM_SRGB: l[8] = 1.0f; break;
                    default: break;
                    }
                }
                params[67] = static_cast<float>(layers);
                if (o->game) { params[92] = 1.0f; params[93] = o->gameAperture; params[94] = o->ownSpread; }   // [Scope] bGameReticle
                if (o->depth) {   // PSScope's depth test, in units: unitsPerMetre 1
                    params[44] = o->depthMargin;
                    const float depth[8]{ 1.0f, o->p22, o->p32, 1.0f, o->drawnX / static_cast<float>(dd.Width), o->drawnY / static_cast<float>(dd.Height), o->firstTop, o->firstNear };
                    std::memcpy(params + 52, depth, sizeof depth);
                }
            }
            if (const auto* f = a_job.frame) {
                const float look[12]{ f->aspect, f->margin, f->bulge, f->corner, f->border, f->backdrop, 0, 0, f->colour[0], f->colour[1], f->colour[2], f->colour[3] };
                std::memcpy(params + 28, look, sizeof look);
                std::memcpy(params + 40, f->texRect, 4 * sizeof(float));   // PSFramed's glow
            }
            if (const auto* g = a_job.glow) {
                std::memcpy(params + 24, g->halo, 4 * sizeof(float));
                params[40] = g->round ? (g->ring ? (g->square ? 3.0f : 2.0f) : 1.0f) : 0.0f; params[41] = g->coreShare; params[42] = g->farShare;
                for (int i = 0; i < 4; ++i) params[44 + i] = a_job.halfWidth && a_job.halfWidth[i] > 0 ? a_job.halfWidth[i] : 1.0f;
                std::memcpy(params + 48, g->core, 4 * sizeof(float));
                if (g->depth) {
                    const float depth[8]{ 1.0f, g->p22, g->p32, g->unitsPerMetre, g->drawnX / static_cast<float>(dd.Width), g->drawnY / static_cast<float>(dd.Height), g->firstTop, g->firstNear };
                    std::memcpy(params + 52, depth, sizeof depth);
                }
            }
            if (a_job.ref) { params[28] = a_job.refShade; params[29] = a_job.refAnyShade ? 1.0f : 0.0f; }
            if (a_job.grade) { params[60] = a_job.grade[0]; params[61] = a_job.grade[1]; params[63] = 1.0f; }
            if (a_job.frame && a_job.shapeUv) std::memcpy(params + 4, a_job.shapeUv, 4 * sizeof(float));
            if (a_srcRect) {
                params[4] = a_srcRect[0] / static_cast<float>(sd.Width); params[5] = a_srcRect[1] / static_cast<float>(sd.Height);
                params[6] = a_srcRect[2] / static_cast<float>(sd.Width); params[7] = a_srcRect[3] / static_cast<float>(sd.Height);
            }
            std::memcpy(m.pData, params, sizeof params);
            a_ctx->Unmap(g_cb, 0);
        }
        ID3D11ShaderResourceView* nullSrv = nullptr;
        a_ctx->PSSetShaderResources(0, 1, &nullSrv);   // in case the destination is still bound as input
        a_ctx->OMSetRenderTargets(1, &rtv, nullptr);
        if (a_clear) { const float black[4]{ 0, 0, 0, a_job.max ? 0.0f : 1.0f }; a_ctx->ClearRenderTargetView(rtv, black); }
        D3D11_VIEWPORT vp{ 0, 0, static_cast<float>(dd.Width), static_cast<float>(dd.Height), 0, 1 };
        if (a_rect) { vp.TopLeftX = a_rect[0]; vp.TopLeftY = a_rect[1]; vp.Width = a_rect[2]; vp.Height = a_rect[3]; }
        a_ctx->RSSetViewports(1, &vp);
        a_ctx->IASetInputLayout(nullptr);
        a_ctx->IASetPrimitiveTopology(a_job.corners ? D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP : D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        a_ctx->VSSetShader(a_job.glow ? g_vsGlow : a_job.corners ? g_vsQuad : g_vs, nullptr, 0);
        a_ctx->GSSetShader(nullptr, nullptr, 0);
        a_ctx->HSSetShader(nullptr, nullptr, 0);
        a_ctx->DSSetShader(nullptr, nullptr, 0);
        a_ctx->PSSetShader(a_job.glow ? g_psGlow : !a_src ? (a_job.frame ? g_psFrameLine : g_psSolid) : a_job.scope ? g_psScope : a_job.frame ? g_psFramed : a_job.antialias && g_psAntialias ? g_psAntialias : a_job.sharpen > 0.0f ? g_psSharpen : g_ps, nullptr, 0);
        a_ctx->PSSetShaderResources(0, 1, &srv);
        ID3D11ShaderResourceView* depthSrv = a_job.glow ? a_job.glow->depth : a_job.scope ? a_job.scope->depth : nullptr;
        if (depthSrv) a_ctx->PSSetShaderResources(1, 1, &depthSrv);
        if (refSrv) a_ctx->PSSetShaderResources(2, 1, &refSrv);
        if (anyOwn) a_ctx->PSSetShaderResources(3, 3, ownSrv);
        a_ctx->PSSetSamplers(0, 1, &g_sampler);
        a_ctx->PSSetConstantBuffers(0, 1, &g_cb);
        a_ctx->VSSetConstantBuffers(0, 1, &g_cb);   // the vertex shader reads the source rectangle
        a_ctx->RSSetState(g_raster);
        a_ctx->OMSetDepthStencilState(g_depth, 0);
        const float blendFactor[4]{ 0, 0, 0, 0 };
        a_ctx->OMSetBlendState(a_job.max ? g_blendMax : a_job.frame || a_job.glow || a_job.scope || (a_blend && a_job.premultiplied) ? g_blendPremul : a_blend ? g_blendAlpha : g_blend, blendFactor, 0xffffffff);
        a_ctx->Draw(a_job.corners ? 4 : 3, 0);

        // Restore.
        a_ctx->PSSetShaderResources(0, 1, &nullSrv);
        if (depthSrv) a_ctx->PSSetShaderResources(1, 1, &nullSrv);   // before the game's depth goes back as a target
        a_ctx->OMSetRenderTargets(8, oldRtv, oldDsv);
        for (auto* r : oldRtv) if (r) r->Release();
        if (oldDsv) oldDsv->Release();
        if (nvp) a_ctx->RSSetViewports(1, &oldVp);
        a_ctx->VSSetShader(oldVs, nullptr, 0); if (oldVs) oldVs->Release();
        a_ctx->PSSetShader(oldPs, nullptr, 0); if (oldPs) oldPs->Release();
        a_ctx->GSSetShader(oldGs, nullptr, 0); if (oldGs) oldGs->Release();
        a_ctx->HSSetShader(oldHs, nullptr, 0); if (oldHs) oldHs->Release();
        a_ctx->DSSetShader(oldDs, nullptr, 0); if (oldDs) oldDs->Release();
        a_ctx->IASetInputLayout(oldLayout); if (oldLayout) oldLayout->Release();
        a_ctx->IASetPrimitiveTopology(oldTopo);
        a_ctx->PSSetShaderResources(0, 1, &oldSrv); if (oldSrv) oldSrv->Release();
        a_ctx->PSSetShaderResources(1, 1, &oldSrv1); if (oldSrv1) oldSrv1->Release();
        if (refSrv) { a_ctx->PSSetShaderResources(2, 1, &oldSrv2); if (oldSrv2) oldSrv2->Release(); refSrv->Release(); }
        if (anyOwn) { a_ctx->PSSetShaderResources(3, 3, oldOwn); for (auto* o : oldOwn) if (o) o->Release(); }
        a_ctx->PSSetSamplers(0, 1, &oldSampler); if (oldSampler) oldSampler->Release();
        a_ctx->PSSetConstantBuffers(0, 1, &oldCb); if (oldCb) oldCb->Release();
        a_ctx->VSSetConstantBuffers(0, 1, &oldVsCb); if (oldVsCb) oldVsCb->Release();
        a_ctx->RSSetState(oldRaster); if (oldRaster) oldRaster->Release();
        a_ctx->OMSetDepthStencilState(oldDepth, oldStencilRef); if (oldDepth) oldDepth->Release();
        a_ctx->OMSetBlendState(oldBlend, oldBlendFactor, oldSampleMask); if (oldBlend) oldBlend->Release();
        if (srv) srv->Release();
        rtv->Release();
        return true;
    }
    }
}
