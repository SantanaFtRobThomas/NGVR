# Comments from src/Blit.cpp

The comments taken out of `src/Blit.cpp` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 30**, after `Texture2D    ownTex0 : register(t3);`: PSScope's own reticle layers ([Scope] sReticleShapes)

**Line 32**, after `Texture2D    gameTex : register(t5);`: PSScope's game overlay ([Scope] bGameReticle)

**Line 37**, before `float3 Graded(float3 c)`:

scopeWin, own, game: PSScope's window, its own reticle's layers and the game's overlay.
opts.x: 1 = encode sRGB; opts.y: keep alpha; opts.z: alpha times this; uvRect: source rect in uv. frame, frame2, frameColour: PSFramed's, with
glow its texture's part (FrameLook::texRect), or PSScope's with glow.xy.
glow, glowQ, glowCore, glowDepth, glowDepth2, colour: PSGlow's.
grade, PSMain's and PSSharpen's, with w over 0: the picture x of the way to its grey, then times y ([Camera] fDeathGreySeconds).

**Line 49**, after `struct VSOut { float4 pos : SV_Position; float2 uv : TEXCOORD0; float units : TEXCOORD1; };`: units: a quad's distance along the eye's view

**Line 72**, before `struct VSGlowOut { float4 pos : SV_Position; float3 uq : TEXCOORD0; float metres : TEXCOORD1; };`:

A laser's light. glowQ: each corner's half-width. Across a strip whose ends differ, the share of the way across is the offset over the
width there, which isn't linear over the quad; both are, so the rasteriser carries u times the width and the width, and the pixel
divides. glow.x: 1 = a spot; glow.y: the core's share; glow.z: the halo's strength at the far end. colour: the halo; glowCore: the core.

**Line 78**, before `float SceneMetres(float2 a_pixel)`:

How far the eye's own picture has something at this pixel, in metres along the view, from its depth. glowDepth: x = 1 to test, y and z
the world's d = y + z / units; w = units per metre. glowDepth2: x, y = the share of the depth drawn over the target's size; z = the top of the first-person pass's
range, below which d = z * (1 - w / units).

**Line 154**, before `float FrameDistance(float2 p, float aspect, float bulge, float radius, out float2 h)`:

The Pip-Boy's screen in FO4VR's frame. frame: the screen's aspect, the quad's margin, the sides' bow, the corners' radius; frame2.x: the
outline's width, frame2.y: how dark the screen's black is over the world. All in the screen's half-height, as ui::Frame (UiLogic.h) has
them, which works the laser out the same way. Premultiplied out: the screen's picture adds to the world it darkens.
How far p is past the frame's outer edge, under 0 inside it, and the frame's half-sizes at p (h). Rounded corners of a_radius; each
side bowed out by a_bulge at its middle, none at the corners.

**Line 175**, after `float3 c = tex.Sample(smp, glow.xy + glow.zw * (0.5 + 0.5 * p / (h - border))).rgb;`: glow: FrameLook's texRect

**Line 180**, before `float4 PSFrameLine(VSOut i) : SV_Target`:

[UI] bMenuFrame: the same frame with no picture, for a menu drawn over it: its outline in frameColour and, inside, black frame2.y dark
over the world. Premultiplied out.

**Line 193**, before `)"   // MSVC takes at most 16380 characters in one literal: the shader in two, joined`:

[Scope] bDraw: the scope's picture on its eyepiece as an eye sees it through a real scope: ScopeLogic.h's SampleDisc, line for line, so
the tests hold for it. The quad is the disc's square, uv 0,0 its top left. frame: x the crosshair's thin line's half-width in the field
stop's radius, y the rim's share of that radius, z how dark the rim gets, w the field stop's tangent; frame2: the eye on the scope's
frame (x right, y up, z behind the eyepiece), w the disc's radius; frameColour: x the exit pupil's distance behind the eyepiece, y its
radius, z its edge's width; glow: x, y the picture's half extents as tangents at the eye; colour: the crosshair, its strength in alpha.
Off the disc nothing; on it, outside the field or the pupil, black. The picture is already sRGB. Premultiplied out.

**Line 199**, after `)"`: MSVC takes at most 16380 characters in one literal: the shader in two, joined

**Line 201**, before `float4 OwnLayer(Texture2D t, float2 ray, float2 rdx, float2 rdy, int k)`:

scopeWin.x 1: a window ([Scope] sEyepieces' five numbers), scopeWin.y by scopeWin.z, in place of the disc: no field stop but the
picture's own edge, no rim, and past that edge or off the pupil clear rather than black, so the sight's own window shows. scopeWin.w: how many of the
scope's own reticle layers ([Scope] sReticleShapes), each own[3k] its half sizes and how far in front of the eyepiece, own[3k+1] the
colour its texture is multiplied by, own[3k+2].x 1 to encode the sample to sRGB: ScopeLogic.h's SampleReticle. own[3k+2].y ([Scope]
fReticleSpreadPixels): each pixel takes the strongest of the texture within that many of the eye's pixels, 3 by 3 taps, each at the
mip whose texel is a tap's spacing, so a line thinner than a pixel (See-Through Scopes' crosses: 8 texels of 512, under a pixel)
comes out solid rather than averaged faint. Every line grows by about twice it. 0 = the texture's own mips. rdx, rdy: ray's ddx, ddy.

**Line 235**, before `float4 GameLayer(float2 f, float2 fdx, float2 fdy)`:

[Scope] bGameReticle (game.x 1): the game's scope overlay (ScopeMenu's frame, GameReticle.cpp), a square round its movie's middle as
tall as the movie, with mipmaps, premultiplied as Scaleform drew it onto nothing: its clear circle, game.y of the square's half
([Scope] fGameReticleAperture), on the field stop. f, fdx, fdy: the ray in the field stop's radius, and its ddx, ddy. game.z: [Scope]
fReticleSpreadPixels, as OwnLayer's.

**Line 265**, before `if (glowDepth.x > 0.5 && i.units - glowQ.x > SceneMetres(i.pos.xy)) discard;`:

Hidden where the eye's depth has something more than glowQ.x units nearer ([Scope] bScreenDepth for a recon screen, bEyepieceDepth
for a round eyepiece; glowDepth as PSGlow's, in units): the scope's own rim over a screen's edge, a hand.

**Line 268**, before `[branch] if (frameColour.w > 0.5) {`:

frameColour.w 1: the quad is a recon screen (sScreenShapes), and the picture fills it as a display, whatever the eye: glow.zw the
shares of its half extents shown (ScopeLogic.h's SampleScreen), the crosshair at its middle in the shorter half's share.

**Line 287**, after `float2 t = (p - frame2.xy) / frame2.z;`: SampleDisc's tx, ty

**Line 317**, before `if (opts.y > 1.5 && opts.y < 2.5) c *= opts.z;`:

opts.y: 0 opaque, 1 straight alpha, 2 premultiplied (the colour already carries its alpha, as ImGui's picture over a clear target
does), so the alpha multiplier scales the colour too; 3 keyed: straight alpha that's solid wherever the source isn't black, for a
target cleared to black whose alpha the game leaves at 0 (ExamineMenu's model in render target 25); 4 told apart: solid where the
source differs by 6 of 255 or more both from refTex and from refTex at frame.x of its brightness; where it matches the shaded one,
black at 1 - frame.x, and where it matches refTex, clear (the flat screen against the world before its UI, which the console's
backdrop halves inside its box).

**Line 325**, before `[branch] if (opts.y > 4.5) {`:

opts.y 5, under: keyed as 3, but under refTex, a copy of the target with straight alpha, as the flat screen draws its UI over
the model: the copy's own colour over the model by its alpha, written with no blending.

**Line 335**, before `const float k = frame.y > 0.5 ? clamp(dot(t.rgb, r) / max(dot(r, r), 1e-6), frame.x, 1) : frame.x;`:

frame.y 1: any even darkening from frame.x to none is the backdrop, its share fitted here: the soft band at the top of the
console's box takes the world from 0.96 to 0.5 over 14 rows (cst1), which matched neither and showed as the flat world.

**Line 348**, before `const char* kAntialiasHlsl = R"(`:

Compiled after kHlsl, as its own source: a mistake in it leaves the other passes as they were.

**Line 350**, before `static const float kEdgeSteps[10] = { 1, 1, 1, 1, 1.5, 2, 2, 4, 8, 8 };`:

[Stereo] bEdgeAntialias: smoothed edges for each eye when nothing else antialiases it: DLSS off, the game's TAA off in stereo, and its
FXAA among the image-space effects that run after the eye's picture is taken. Written from the published outline of FXAA's quality
path (Lottes, NVIDIA, 2009 to 2011), not its code: where the perceptual brightness steps by more than its surroundings, tell a step
across rows from one across columns, walk along it both ways to its ends, and sample across it by how near the nearer end is; and
by how far the pixel stands out of its 3x3 neighbourhood, for steps thinner than a pixel. Pixels with no step are sharpened as
PSSharpen has them (opts.w), from the same four neighbours.

**Line 386**, before `float acrossRows = abs(lul + ldl - 2 * ll) + 2 * abs(lu + ld - 2 * lm) + abs(lur + ldr - 2 * lr);`:

A step across rows (a horizontal edge) bends the columns' brightness; one across columns bends the rows'.

**Line 390**, before `float l1 = rows ? lu : ll, l2 = rows ? ld : lr;`:

The step lies toward the neighbour across it that differs more.

**Line 399**, before `float2 uvN = onStep - along, uvP = onStep + along;`:

Walk both ways until the brightness along the step's line leaves the step's own by a quarter of the step.

**Line 410**, before `bool turns = ((nearN ? dN : dP) < 0) != (lm < stepLuma);`:

Sample across only where the nearer end turns the other way from this pixel: that end is where the step begins.

**Line 438**, after `ID3D11BlendState*        g_blendMax = nullptr;`: DrawMax: each channel the larger of the two

**Line 489**, before `auto* lib = REX::W32::LoadLibraryW(L"d3dcompiler_47.dll");`:

d3dcompiler_47 is a Windows system DLL; Proton has its own. Loaded by hand so a missing one is a log line, not a crash.

**Line 515**, before `{`:

[Stereo] bEdgeAntialias's pass on its own, made whether the key is on or not, so the menu can turn it on: without it the
eyes go as before.

**Line 588**, after `bool antialias = false;`: PSAntialias: edges smoothed, the rest sharpened by sharpen; a source the size of the target

**Line 726**, before `ID3D11RenderTargetView* oldRtv[8]{}; ID3D11DepthStencilView* oldDsv = nullptr;`:

Save what we touch.

**Line 751**, before `D3D11_MAPPED_SUBRESOURCE m{};`:

Draw.

**Line 766**, before `int layers = 0;`:

[Scope] sReticleShapes: the scope's own reticle's layers, a texture whose view decodes sRGB encoded again, as the picture is.

**Line 783**, after `if (o->depth) {`: PSScope's depth test, in units: unitsPerMetre 1

**Line 792**, after `std::memcpy(params + 40, f->texRect, 4 * sizeof(float));`: PSFramed's glow

**Line 842**, before `a_ctx->PSSetShaderResources(0, 1, &nullSrv);`:

Restore.
