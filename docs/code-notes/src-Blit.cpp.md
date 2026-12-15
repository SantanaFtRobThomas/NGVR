# Comments from src/Blit.cpp

Every comment taken out of `src/Blit.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 27**, after `Texture2D    refTex : register(t2);`: opts.y 4: the picture a_src is told apart from; 5: the target's copy a_src goes under

**Line 28**, after `Texture2D    ownTex0 : register(t3);`: PSScope's own reticle layers ([Scope] sReticleShapes)

**Line 30**, after `Texture2D    gameTex : register(t5);`: PSScope's game overlay ([Scope] bGameReticle)

**Line 35**, before `float3 Graded(float3 c)`:

scopeWin, own, game: PSScope's window, its own reticle's layers and the game's overlay.
opts.x: 1 = encode sRGB; opts.y: keep alpha; opts.z: alpha times this; uvRect: source rect in uv. frame, frame2, frameColour: PSFramed's, with
glow its texture's part (FrameLook::texRect), or PSScope's with glow.xy.
glow, glowQ, glowCore, glowDepth, glowDepth2, colour: PSGlow's.
grade, PSMain's and PSSharpen's, with w over 0: the picture x of the way to its grey, then times y ([Camera] fDeathGreySeconds).

**Line 47**, after `struct VSOut { float4 pos : SV_Position; float2 uv : TEXCOORD0; float units : TEXCOORD1; };`: units: a quad's distance along the eye's view

**Line 52**, after `float2 uv = float2((id << 1) & 2, id & 2);`: 0,0  2,0  0,2

**Line 70**, before `struct VSGlowOut { float4 pos : SV_Position; float3 uq : TEXCOORD0; float metres : TEXCOORD1; };`:

A laser's light. glowQ: each corner's half-width. Across a strip whose ends differ, the share of the way across is the offset over the
width there, which isn't linear over the quad; both are, so the rasteriser carries u times the width and the width, and the pixel
divides. glow.x: 1 = a spot; glow.y: the core's share; glow.z: the halo's strength at the far end. colour: the halo; glowCore: the core.

**Line 76**, before `float SceneMetres(float2 a_pixel)`:

How far the eye's own picture has something at this pixel, in metres along the view, from its depth. glowDepth: x = 1 to test, y and z
the world's d = y + z / units; w = units per metre. glowDepth2: x, y = the share of the depth drawn over the target's size; z = the top of the first-person pass's
range, below which d = z * (1 - w / units).

**Line 101**, after `float2 uv = float2(i.uq.x / i.uq.z, i.uq.y);`: across 0 to 1; along, 0 at the far end

**Line 104**, after `if (glow.x > 1.5) {`: a ring ([Holsters] iShowSlots): glow.y wide at the rim in glowCore, the inside in colour, both over

**Line 106**, after `float r = glow.x > 2.5 ? max(d.x, d.y) : length(uv * 2 - 1);`: 3: a square's ([Holsters] bZones)

**Line 124**, after `return float4(colour.rgb * halo + glowCore.rgb * core, core);`: the halo added, the core over

**Line 133**, before `float4 PSSharpen(VSOut i) : SV_Target`:

Contrast adaptive sharpening, after AMD's FidelityFX CAS (MIT): a small negative lobe from the four neighbours, scaled back where the
local contrast is already high, so edges don't ring. It works on what the eye sees, so the sRGB encoding comes first. opts.w: 0 to 1.

**Line 152**, before `float FrameDistance(float2 p, float aspect, float bulge, float radius, out float2 h)`:

The Pip-Boy's screen in FO4VR's frame. frame: the screen's aspect, the quad's margin, the sides' bow, the corners' radius; frame2.x: the
outline's width, frame2.y: how dark the screen's black is over the world. All in the screen's half-height, as ui::Frame (UiLogic.h) has
them, which works the laser out the same way. Premultiplied out: the screen's picture adds to the world it darkens.
How far p is past the frame's outer edge, under 0 inside it, and the frame's half-sizes at p (h). Rounded corners of a_radius; each
side bowed out by a_bulge at its middle, none at the corners.

**Line 173**, after `float3 c = tex.Sample(smp, glow.xy + glow.zw * (0.5 + 0.5 * p / (h - border))).rgb;`: glow: FrameLook's texRect

**Line 178**, before `float4 PSFrameLine(VSOut i) : SV_Target`:

[UI] bMenuFrame: the same frame with no picture, for a menu drawn over it: its outline in frameColour and, inside, black frame2.y dark
over the world. Premultiplied out.

**Line 191**, before `)"   // MSVC takes at most 16380 characters in one literal: the shader in two, joined`:

[Scope] bDraw: the scope's picture on its eyepiece as an eye sees it through a real scope: ScopeLogic.h's SampleDisc, line for line, so
the tests hold for it. The quad is the disc's square, uv 0,0 its top left. frame: x the crosshair's thin line's half-width in the field
stop's radius, y the rim's share of that radius, z how dark the rim gets, w the field stop's tangent; frame2: the eye on the scope's
frame (x right, y up, z behind the eyepiece), w the disc's radius; frameColour: x the exit pupil's distance behind the eyepiece, y its
radius, z its edge's width; glow: x, y the picture's half extents as tangents at the eye; colour: the crosshair, its strength in alpha.
Off the disc nothing; on it, outside the field or the pupil, black. The picture is already sRGB. Premultiplied out.

**Line 197**, after `)"`: MSVC takes at most 16380 characters in one literal: the shader in two, joined

**Line 199**, before `float4 OwnLayer(Texture2D t, float2 ray, float2 rdx, float2 rdy, int k)`:

scopeWin.x 1: a window ([Scope] sEyepieces' five numbers), scopeWin.y by scopeWin.z, in place of the disc: no field stop but the
picture's own edge, no rim, and past that edge or off the pupil clear rather than black, so the sight's own window shows. scopeWin.w: how many of the
scope's own reticle layers ([Scope] sReticleShapes), each own[3k] its half sizes and how far in front of the eyepiece, own[3k+1] the
colour its texture is multiplied by, own[3k+2].x 1 to encode the sample to sRGB: ScopeLogic.h's SampleReticle. own[3k+2].y ([Scope]
fReticleSpreadPixels): each pixel takes the strongest of the texture within that many of the eye's pixels, 3 by 3 taps, each at the
mip whose texel is a tap's spacing, so a line thinner than a pixel (See-Through Scopes' crosses: 8 texels of 512, under a pixel)
comes out solid rather than averaged faint. Every line grows by about twice it. 0 = the texture's own mips. rdx, rdy: ray's ddx, ddy.

**Line 216**, after `float2 ux = rdx * sc * spread, uy = rdy * sc * spread;`: a tap's step in the texture

**Line 233**, before `float4 GameLayer(float2 f, float2 fdx, float2 fdy)`:

[Scope] bGameReticle (game.x 1): the game's scope overlay (ScopeMenu's frame, GameReticle.cpp), a square round its movie's middle as
tall as the movie, with mipmaps, premultiplied as Scaleform drew it onto nothing: its clear circle, game.y of the square's half
([Scope] fGameReticleAperture), on the field stop. f, fdx, fdy: the ray in the field stop's radius, and its ddx, ddy. game.z: [Scope]
fReticleSpreadPixels, as OwnLayer's.

**Line 263**, before `if (glowDepth.x > 0.5 && i.units - glowQ.x > SceneMetres(i.pos.xy)) discard;`:

Hidden where the eye's depth has something more than glowQ.x units nearer ([Scope] bScreenDepth for a recon screen, bEyepieceDepth
for a round eyepiece; glowDepth as PSGlow's, in units): the scope's own rim over a screen's edge, a hand.

**Line 266**, before `[branch] if (frameColour.w > 0.5) {`:

frameColour.w 1: the quad is a recon screen (sScreenShapes), and the picture fills it as a display, whatever the eye: glow.zw the
shares of its half extents shown (ScopeLogic.h's SampleScreen), the crosshair at its middle in the shorter half's share.

**Line 278**, after `float2 p = (i.uv * 2 - 1) * float2(1, -1) * (win ? scopeWin.yz : frame2.ww);`: the point on the disc: right and up of its middle

**Line 285**, after `float2 t = (p - frame2.xy) / frame2.z;`: SampleDisc's tx, ty

**Line 288**, after `float2 f = t / frame.w;`: in the field stop's radius

**Line 295**, after `float2 c = frame2.xy + t * (frame2.z - frameColour.x);`: where the ray crosses the exit pupil's plane

**Line 299**, after `float across = saturate(((q.x < 0.5 ? 1 : 3) * frame.x - q.y) / aa.y + 0.5);`: the horizontal line

**Line 300**, after `float down = saturate(((q.y < 0.5 ? 1 : 3) * frame.x - q.x) / aa.x + 0.5);`: the vertical one

**Line 312**, after `if (colour.a > 0) c = dot(c, float3(0.2126, 0.7152, 0.0722)) * colour.rgb;`: a tint: its brightness in this colour

**Line 315**, before `if (opts.y > 1.5 && opts.y < 2.5) c *= opts.z;`:

opts.y: 0 opaque, 1 straight alpha, 2 premultiplied (the colour already carries its alpha, as ImGui's picture over a clear target
does), so the alpha multiplier scales the colour too; 3 keyed: straight alpha that's solid wherever the source isn't black, for a
target cleared to black whose alpha the game leaves at 0 (ExamineMenu's model in render target 25); 4 told apart: solid where the
source differs by 6 of 255 or more both from refTex and from refTex at frame.x of its brightness; where it matches the shaded one,
black at 1 - frame.x, and where it matches refTex, clear (the flat screen against the world before its UI, which the console's
backdrop halves inside its box).

**Line 323**, before `[branch] if (opts.y > 4.5) {`:

opts.y 5, under: keyed as 3, but under refTex, a copy of the target with straight alpha, as the flat screen draws its UI over
the model: the copy's own colour over the model by its alpha, written with no blending.

**Line 333**, before `const float k = frame.y > 0.5 ? clamp(dot(t.rgb, r) / max(dot(r, r), 1e-6), frame.x, 1) : frame.x;`:

frame.y 1: any even darkening from frame.x to none is the backdrop, its share fitted here: the soft band at the top of the
console's box takes the world from 0.96 to 0.5 over 14 rows (cst1), which matched neither and showed as the flat world.

**Line 338**, after `const float ui = min(notWorld, notShaded);`: neither the world as it was nor the world under the shade

**Line 339**, after `const float shade = (1 - k) * notWorld;`: outside the backdrop the world is as it was: nothing over it

**Line 346**, before `const char* kAntialiasHlsl = R"(`:

Compiled after kHlsl, as its own source: a mistake in it leaves the other passes as they were.

**Line 348**, before `static const float kEdgeSteps[10] = { 1, 1, 1, 1, 1.5, 2, 2, 4, 8, 8 };`:

[Stereo] bEdgeAntialias: smoothed edges for each eye when nothing else antialiases it: DLSS off, the game's TAA off in stereo, and its
FXAA among the image-space effects that run after the eye's picture is taken. Written from the published outline of FXAA's quality
path (Lottes, NVIDIA, 2009 to 2011), not its code: where the perceptual brightness steps by more than its surroundings, tell a step
across rows from one across columns, walk along it both ways to its ends, and sample across it by how near the nearer end is; and
by how far the pixel stands out of its 3x3 neighbourhood, for steps thinner than a pixel. Pixels with no step are sharpened as
PSSharpen has them (opts.w), from the same four neighbours.

**Line 367**, after `float3 b = EncodeSrgb(tex.Load(int3(p.x, lo2.y, 0)).rgb);`: above

**Line 368**, after `float3 d = EncodeSrgb(tex.Load(int3(lo2.x, p.y, 0)).rgb);`: left

**Line 369**, after `float3 f = EncodeSrgb(tex.Load(int3(hi2.x, p.y, 0)).rgb);`: right

**Line 370**, after `float3 g = EncodeSrgb(tex.Load(int3(p.x, hi2.y, 0)).rgb);`: below

**Line 384**, before `float acrossRows = abs(lul + ldl - 2 * ll) + 2 * abs(lu + ld - 2 * lm) + abs(lur + ldr - 2 * lr);`:

A step across rows (a horizontal edge) bends the columns' brightness; one across columns bends the rows'.

**Line 388**, before `float l1 = rows ? lu : ll, l2 = rows ? ld : lr;`:

The step lies toward the neighbour across it that differs more.

**Line 397**, before `float2 uvN = onStep - along, uvP = onStep + along;`:

Walk both ways until the brightness along the step's line leaves the step's own by a quarter of the step.

**Line 408**, before `bool turns = ((nearN ? dN : dP) < 0) != (lm < stepLuma);`:

Sample across only where the nearer end turns the other way from this pixel: that end is where the step begins.

**Line 436**, after `ID3D11BlendState*        g_blendMax = nullptr;`: DrawMax: each channel the larger of the two

**Line 489**, before `auto* lib = REX::W32::LoadLibraryW(L"d3dcompiler_47.dll");`:

d3dcompiler_47 is a Windows system DLL; Proton has its own. Loaded by hand so a missing one is a log line, not a crash.

**Line 515**, before `{`:

[Stereo] bEdgeAntialias's pass on its own, made whether the key is on or not, so the menu can turn it on: without it the
eyes go as before.

**Line 551**, after `bld.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;`: premultiplied

**Line 567**, after `ID3D11Texture2D* src = nullptr;`: null: a solid colour

**Line 570**, after `bool premultiplied = false;`: with blend: the source's colour already carries its alpha

**Line 571**, after `bool keyed = false;`: with blend: solid wherever the source isn't black, its own alpha unread

**Line 572**, after `bool under = false;`: with ref, a copy of the target: keyed, but under that copy (no blending)

**Line 573**, after `bool max = false;`: with blend and premultiplied: each channel the larger of source and target (DrawMax)

**Line 574**, after `ID3D11Texture2D* ref = nullptr;`: with a source of its size: written solid where the source differs from it, clear where not

**Line 575**, after `float refShade = 1.0f;`: with ref: the share of it the source has where nothing's drawn over it

**Line 576**, after `bool refAnyShade = false;`: with ref: any share from refShade to 1 counts as the backdrop's

**Line 579**, after `const float* shapeUv = nullptr;`: with frame: the part of the frame's quad these corners are, {u, v, width, height}

**Line 580**, after `const float (*corners)[4] = nullptr;`: a quad in clip space, rather than the fullscreen triangle

**Line 582**, after `const float* tint = nullptr;`: with a source: its brightness in this colour (rgb, a > 0)

**Line 583**, after `const FrameLook* frame = nullptr;`: with a source and corners: the Pip-Boy's frame, premultiplied over the target

**Line 584**, after `const GlowLook* glow = nullptr;`: with corners and no source: a laser's light, premultiplied over the target

**Line 585**, after `const float* halfWidth = nullptr;`: with glow: each corner's half-width

**Line 586**, after `const ScopeLook* scope = nullptr;`: with a source and corners: the scope's picture on its eyepiece, premultiplied over the target

**Line 589**, after `bool antialias = false;`: PSAntialias: edges smoothed, the rest sharpened by sharpen; a source the size of the target

**Line 590**, after `const float* grade = nullptr;`: with a source, PSMain or PSSharpen: {share of the way to grey, brightness}

**Line 721**, before `ID3D11RenderTargetView* oldRtv[8]{}; ID3D11DepthStencilView* oldDsv = nullptr;`:

Save what we touch.

**Line 746**, before `D3D11_MAPPED_SUBRESOURCE m{};`:

Draw.

**Line 761**, before `int layers = 0;`:

[Scope] sReticleShapes: the scope's own reticle's layers, a texture whose view decodes sRGB encoded again, as the picture is.

**Line 777**, after `if (o->game) { params[92] = 1.0f; params[93] = o->gameAperture; params[94] = o->ownSpread; }`: [Scope] bGameReticle

**Line 778**, after `if (o->depth) {`: PSScope's depth test, in units: unitsPerMetre 1

**Line 787**, after `std::memcpy(params + 40, f->texRect, 4 * sizeof(float));`: PSFramed's glow

**Line 837**, before `a_ctx->PSSetShaderResources(0, 1, &nullSrv);`:

Restore.
