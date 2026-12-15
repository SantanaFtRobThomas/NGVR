# Comments from src/Borrow.cpp

Every comment taken out of `src/Borrow.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 25**, after `int4   zone;`: x, y: added to the left eye's first person's leftmost and rightmost columns; z: rows either side; w: 1 for bBorrowEdgeZone

**Line 31**, after `float4 motionFix;`: x: 1 to correct the left eye's motion vectors for the right eye; y: 1 to leave the sky to the right eye

**Line 32**, after `int4   edge;`: x, y: the first and last row in which the right eye's own first person reaches past the left eye's right edge

**Line 45**, before `[numthreads(8, 8, 1)]`:

One thread per left pixel: where it lands in the right eye, at what depth.

**Line 68**, before `[numthreads(64, 1, 1)]`:

One thread per row: the columns the right eye keeps for its own first person, from the left eye's in the rows round it.

**Line 79**, before `if (zone.w != 0) {`:

[Stereo] bBorrowEdgeZone. The left eye's first person leaving its view by its right edge goes on past it, where the left eye can't
see it, in the rows below: a forearm coming up from the bottom right. The right eye sees that far past the edge, so from the first
row where it touches the edge, less the rows either side, every row down keeps for the right eye the strip past it. Without it the
left eye's world behind the arm was borrowed there, over the right eye's own arm, along the zone's steps (play-test item 24, ex12).

**Line 89**, before `if (y >= edge.x && y <= edge.y) { lo = min(lo, w - 1); hi = max(hi, w - 1); }`:

[Stereo] bBorrowEdgeParts. The same strip in the rows where the right eye's own hands, forearms or what's held reach it, found from
where they're drawn: a blade held up and out to the right goes past the left eye's edge in rows the left eye's first person doesn't
reach, and was cut off there in the right eye by the left eye's world.

**Line 113**, before `float Borrowed(int2 p)`:

The depth the right eye borrows at p, or -1 where it draws for itself.

**Line 119**, before `int gap = (int)opts.w;`:

A gap no left pixel landed in: a crack in one surface if both sides are close in depth, else the edge of something.

**Line 150**, before `struct ComposeOut { float4 colour : SV_Target0; float4 motion : SV_Target1; float depth : SV_Depth; };`:

Each borrowed pixel back to where the left eye saw it: its colour there, blended between the four nearest, and its motion, the nearest's,
so motion isn't mixed across an edge. And the depth it was borrowed at, for image-space and DLSS.
The left eye's motion vector is where the point was a frame ago less where it is, in the left eye. The right eye's differs where the eyes
moving apart in the world shows: a near point when the head moves. So the camera's share of each is worked out for the point, and the
right's put in place of the left's; what the point itself did (a walking NPC) stays as the left eye saw it.

**Line 181**, before `Texture2D<float4> leftNormals : register(t7);`:

[Stereo] bBorrowAoNormals: before the right eye's AO, the left eye's normals and motion at each borrowed pixel, the nearest texel's. The AO
reads both beside the depth, and found nothing drawn there: dark at every borrowed pixel, which its blur spread into the right eye's own
pixels beside them (lk30, lk31).

**Line 198**, before `Texture2D<float4> leftWater : register(t8);`:

[Stereo] bBorrowWaterTarget: before the right eye's forward stage, the left eye's render target 24 (1.11.240) at each borrowed pixel,
the nearest texel to where the left eye saw it. The forward stage's water reads it (slot 11), and found nothing drawn there: it bent
nothing under it, the riverbed sharp in the right eye only (21b; bft24).

**Line 210**, before `Texture2D<float4> leftHighlight : register(t6);`:

[Stereo] bBorrowHighlight: the left eye's highlight mask from where it saw each borrowed pixel, the nearest texel, as the motion is.

**Line 220**, before `float PSAoFill(float4 pos : SV_Position) : SV_Depth`:

[Stereo] bBorrowAoDepth: the depth borrowed at each borrowed pixel into the right eye's depth, for the game's AO pass, and the near plane back
after it, as PSMask left it.

**Line 262**, after `ID3D11PixelShader*       g_psAoFill = nullptr;`: [Stereo] bBorrowAoDepth

**Line 264**, after `ID3D11PixelShader*       g_psAoInputs = nullptr;`: [Stereo] bBorrowAoNormals

**Line 265**, after `ID3D11PixelShader*       g_psFillWater = nullptr;`: [Stereo] bBorrowWaterTarget

**Line 270**, after `ID3D11DepthStencilState* g_depthWrite = nullptr;`: writes depth everywhere drawn, no stencil

**Line 271**, after `ID3D11DepthStencilState* g_depthWriteStencil = nullptr;`: and the stencil, the reference's ([Debug] iBorrowStencilTest)

**Line 278**, before `UINT                       g_w = 0, g_h = 0;`:

Sized to the world's render size.

**Line 294**, before `ID3D11Texture2D*           g_leftColour = nullptr;`:

The left eye's lit colour and motion vectors, copied as its world render leaves them.

**Line 299**, before `ID3D11Texture2D*           g_leftHighlight = nullptr;`:

[Stereo] bBorrowHighlight: the left eye's highlight mask, as its world render leaves it; g_haveHighlight while it's this frame's.

**Line 303**, after `bool                       g_composed = false;`: FinishRight composed this eye; FinishRightHighlight is still to come

**Line 304**, before `ID3D11Texture2D*           g_leftNormals = nullptr;`:

[Stereo] bBorrowAoNormals: the left eye's G-buffer normals, as its world render leaves them; g_haveNormals while they're this frame's.

**Line 308**, before `ID3D11Texture2D*           g_leftWater = nullptr;`:

[Stereo] bBorrowWaterTarget: the left eye's render target 24 as it reaches the forward stage; g_haveWater while it's this frame's.

**Line 313**, before `struct GameView`:

Views of the game's textures, made once for each texture seen; the textures aren't held.

**Line 368**, before `bool ViewOf(ID3D11Texture2D* a_tex, GameView& a_view, bool a_depth)`:

A view of one of the game's textures, made again if the texture has changed.

**Line 389**, before `bool CopyOf(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_src, ID3D11Texture2D*& a_copy, ID3D11ShaderResourceView*& a_srv)`:

a_copy made like a_src, for reading, if it isn't already, and a_src copied into it.

**Line 547**, before `void KeepHighlight(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_highlight)`:

The left eye's highlight mask into g_leftHighlight, at the eye's size (Size has set g_w and g_h).

**Line 624**, before `const float apart = std::hypot(a_right.pos[0] - g_leftPos[0], a_right.pos[1] - g_leftPos[1], a_right.pos[2] - g_leftPos[2]);`:

The renderer's camera has to be the right eye's by now, or the mask would be the left eye's own pixels.

**Line 645**, before `const float firstDepth = a_right.firstInWorld ? static_cast<float>(DepthAt(g_leftProj, static_cast<double>(s.borrowNearMetres) * math::kUnitsPerMetre `:

With the first person at the world's depth, the depth of a point fBorrowNearMetres along the left eye's view.

**Line 655**, before `const RowSpan edge = s.borrowEdgeParts && a_right.parts`:

[Stereo] bBorrowEdgeParts: the rows where the parts reach the strip the right eye sees past the left eye's right edge.

**Line 673**, before `c.motionFix[1] = s.borrowBeforeForward && s.borrowBeforeForwardOwnSky ? 1.0f : 0.0f;`:

[Stereo] bBorrowBeforeForwardOwnSky. The game draws the sky in the forward stage (lbk0: with the right eye's skipped, its sky was
the left eye's at the same pixels), so the left eye kept before it holds, where the sky goes, what the colour target last had:
the right eye's picture a frame ago. Borrowed, each frame took the last frame's 7 % further right, and where the right eye's own
sky drew less than solid it showed through: veils in steps across the right eye's sky and far things repeated (the user's window,
2026-11-17 23:24). Left unsplatted, the sky's pixels are the right eye's own, as they are past the left eye's right edge.

**Line 684**, before `if (s.borrowMotionFix && g_leftHistory && a_right.current && a_right.previous && a_right.posNow && a_right.posThen) {`:

[Stereo] bBorrowMotionFix: from the right eye's clip space to each eye's now and a frame ago, as the motion vectors are made.

**Line 698**, before `{`:

Every left pixel to the right eye, and the first person's zone.

**Line 719**, before `{`:

The mask: the near plane in the right eye's depth where it borrows, and the depth it borrows into our own target.

**Line 738**, before `void ComposeHighlight(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_highlight)`:

The kept highlight mask into a_highlight's borrowed pixels, once: the state is the caller's to save.

**Line 757**, before `void KeepLeftHighlight(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_highlight)`:

[Stereo] bBorrowBeforeForward: the highlight mask is drawn in the forward stage or after it, so it's kept at the end of the left
eye's world and composed at the end of the right eye's, after a KeepLeft and a FinishRight with no highlight. Kept with the rest,
before the forward stage, it held what was there before this frame's mask, and that went into the right eye's borrowed pixels: the
sky tinted yellow-green in VATS (vhb1).

**Line 788**, before `{`:

The compose: the left eye's colour and motion, and the borrowed depth, into every borrowed pixel.

**Line 796**, before `const int stencilTest = GetSettings().borrowStencilTest;`:

[Debug] iBorrowStencilTest: a stencil value of its own at every borrowed pixel, which is 0 there, to find what in the
right eye's forward stage reads it (the water per eye, 21b)

**Line 805**, before `if (a_highlight) ComposeHighlight(a_ctx, a_highlight);`:

[Stereo] bBorrowHighlight: the left eye's highlight mask into the right eye's, the same way. The game's image-space draws the outline
from it, after this.

**Line 808**, before `if (GetSettings().borrowShowMask) {`:

[Debug] bBorrowShowMask: magenta over them.

**Line 826**, before `ID3D11ShaderResourceView* csViews[D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT]{};`:

Binding the depth to write nulls any compute view of it the game has bound, and the game caches its binds: they go back after.

**Line 866**, before `constexpr UINT kSlots = D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT;`:

Binding it to draw nulls every view of it the game has bound to read, and the game caches its binds: the water reads it at
slot 11, past the eight SavedDraw puts back, so every pixel and compute shader view goes back after.

**Line 901**, before `ID3D11ShaderResourceView* csViews[D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT]{};`:

As AoDepth: binding them to draw nulls any compute view of them the game has bound, which it expects back.
