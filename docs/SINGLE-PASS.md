# Single-pass stereo: where it stands

Status: 2026-11-19. One shader's G-buffer draws (technique 1a's, 460 to 490 a frame at Sanctuary) are drawn once with their
instances doubled into a target twice an eye's width, each eye into its half from its own camera block by viewport index. The eye
whose viewport is at the origin gets the same pixels to the bit as its own draws. The other eye is within 16 depth steps of 2^24 at
99.96 to 99.99% of pixels. The other eye's camera block is made
from the left eye's at each of the game's uploads, every row but the first-person camera's (24 to 27) and the wetness (30). The user asked to
start on single-pass shaders, after Skyrim VR's approach. PLAN.md's Phase B has the background and the Boston ceiling.

## What single-pass means here

Today NGVR runs the game's world render twice a frame, once per eye. Single-pass draws each object once for both eyes:

- The render target holds both eyes side by side.
- Each draw has its instance count doubled. The vertex shader takes the eye from the instance number, places the vertex
  with that eye's camera and moves it into that eye's half. A clip distance cuts it at the middle.
- The per-frame camera constants (the game's constant buffer 12) need a second copy for the other eye, at each of the game's
  uploads of them.
- Pixel and compute passes either learn which half they are in, or keep running once per eye on their half.

The game ships compiled shaders, so every shader that draws the world has to be rebuilt from source with that change.
Community Shaders for Fallout 4 (refs/cs4, GPL-3.0-or-later with its modding exception, at 60f59c9) has HLSL for most
of the game's world shader families, written to match 1.11.240's own.

## Built so far

| Step | State | |
|---|---|---|
| Census: which vertex shaders the G-buffer draws (`[Debug] bShaderCensus`) | built, run at Sanctuary | measured |
| Swap one of the game's vertex shaders for one built from source (`[Debug] sShaderReplace`) | built | measured |
| The port's DFPrepass vertex shader for technique 1a, built by fxc, in the game | within the run-to-run floor | measured |
| The same moved a tenth of the view right | the move shows (33% of pixels change, floor 6 to 8%) | measured |
| Motion vectors with the swap (`spk1` against `spk0a`, `spk0b`) | differences only where the hand moves, as between plain runs | measured |
| Each eye's per-frame and per-object constants compared (`[Debug] bLogFrameConstants`, `cfc1`) | below | measured |
| The other eye's camera block made from the left eye's (`[Debug] iRightCameraBlock`, `CameraBlockLogic.h`) | all rows but 24 to 27 and 30 within 1e-5 of the game's at every upload, the camera's place within one float step | measured |
| The right eye's G-buffer drawn with the made blocks (`zqk1`) | the made blocks are the ones drawn: the control moves the picture | measured |
| The first-person camera's rows (24 to 27) and the wetness (30) for the other eye | not made | |
| One shader's draws doubled by instance into a target twice as wide (`[Debug] iSinglePassTest`, `SinglePassLogic.h`) | by viewport index, the eye at the origin is the same to the bit as its own draw; the eye 1307 pixels in loses the last bits; the control fails | measured |
| The game's pixel shaders at those draws read the left eye's motion rows for both | the right eye's motion within rounding | measured |
| The left eye's G-buffer draws replayed for the right at the API (`[Debug] iSinglePassReplay`), timed | 0.07 to 0.10 ms of main thread for 1324 draws, against 0.78 to 0.81 for the game's own right-eye submit | measured |
| Every G-buffer draw replayed for the right eye with its made block (`iSinglePassTest=5`), against its own | within rounding but for the moved viewport's last bits; the control fails | measured |
| The copies: the game's G-buffer out to a double-width half and back, depth and stencil by draws (`[Debug] iSinglePassCopy`) | the same to the bit; about 0.4 ms of GPU each way at the user's eye | measured |
| The replay into the right eye's own set, targets switched at each draw (`iSinglePassReplay=3`) | GPU 26.8 ms for the left eye's world against 2.5: out | measured |
| The live path, side by side (`[Stereo] bSinglePass`, `OnePass.cpp`) | every frame one pass; the right eye within the moved viewport's rounding of its own; stills on and off within the floor; main thread -0.45 to -1.1 ms, GPU +1.1 at the user's eye | measured |
| One cull, the other shaders, image passes | not started | |

At the user's Sanctuary spot the left eye's G-buffer is 1324 draws a frame through 29 vertex shaders. One shader (DXBC
checksum fa714f2e, techniques 1a, 11a, 400001a and 100001a) is behind 469 of them. 315 techniques are in DFPrepass's
table. The swap matches by the checksum of the game's bytecode as the device creates it, so every use gets the new one.

Recipe (the compiled files and the copied HLSL stay out of the repo):

```
fxc /T vs_5_0 /E main /D FRAMEBUFFER_REGISTER=b4 /D VSHADER=1 /D BSDFPREPASS_VS_SOURCE=1 /D MOTION_VECTORS=1
    /D TEXTURE=1 /D NORMALS=1 /D BINORMAL_TANGENT=1 DFPrepass.hlsl
```

The technique's bits give the other defines (Community Shaders' `AddPrepassDefines`, `PrepassTechnique.h`). fxc is the
Windows SDK's, run through msvc-wine. It fails on a path holding `\-`, so build outside the scratchpad. The game's and
the port's bytecode for 1a declare the same inputs (v0 to v3), outputs (o0 to o5) and constant buffers (cb12[37], cb1[1],
cb2[7]). The port's has more instructions: register moves the game's compiler folded.

## The two eyes' constants

`cfc1` read back one frame's constants at the user's Sanctuary spot. Both eyes use the same buffer 12, uploaded again for the
right eye, and the pixel stage reads the vertex stage's.

- Per object (buffer 2): of the right eye's 1280 G-buffer draws, 1275 have a block byte for byte the same as one the left eye
  drew. By distinct blocks (`cfc5`, the same spot): the right eye's 1283 draws use 1076, and 1072 of them are the left eye's too. The world transform is absolute and the camera's position comes off in the shader (`PosAdjust`). So doubled instances
  can share one draw's per-object constants.
- Per frame (buffer 12, 47 rows): the world-to-view rotation is the same in both eyes. They differ in the projection's x
  offset (row 4: 0.0696 left, -0.0702 right), the matrices made from it (world-to-clip, clip-to-world, clip-to-view, the
  first-person one, previous and unjittered world-to-clip), and the camera's position (`PosAdjust`, about 1.9 units either
  side). Each eye's world-to-clip row is its view-to-clip times the shared world-to-view, to the log's six figures (checked
  by hand for row 8 in both eyes).
- Three w components differ too (rows 30, 35, 36: 10 to 175 left, 0.125 right). None of the port's DFPrepass or DFLight
  code reads them.

So the other eye's block is the left eye's with its own projection offset and position, and what follows from them.

## The other eye's camera block, made

`[Debug] iRightCameraBlock` (2026-11-19, batches 697 to 708, Sanctuary, borrowing off). The made block's rows are worked out in
`CameraBlockLogic.h`, with a unit test against `cfc1`'s two eyes.

Where the game's comes from: `cfc4` matched buffer 12's rows to `BSGraphics::State`'s `cameraDataCache` (at 0x140). Entry 3,
whose reference camera is the world root's, is the eye's jittered camera, stored column by column; entry 4 is the unjittered
one. `cameraState` (0x160) at the G-buffer is another camera. The binding census (`cfc2`) found each eye's whole G-buffer bound
to the same buffer 12 at offset 0, over 1330 draws.

The bound buffer isn't one block, though. The game uploads it again inside the stage by a discarding map: 4 uploads in each
eye's G-buffer at this spot, so 5 blocks counting the one already in the buffer as the stage starts (measured). The camera's
place (`PosAdjust`, row 35) is near the player's feet in some and in world units in others (`zqh4`). Binding one made copy for
the whole stage froze the first, and the right eye lost rectangles of near ground (`rcb1`, `zqa1`; the game's own block copied and
bound the same way did it too, `zqd4`). So the test catches each upload at the game's `Unmap`: the left eye's are kept in order,
and the right eye's k-th is compared with one made from the left eye's k-th, and with 1 overwritten by it before the GPU has it.

What's made, from NGVR's eye placing at the left eye, before either eye renders: the projection's offset change (from the
headset's eye tangents) and the eye's place change (the head's turn times the two eye offsets).

- Rows 0 to 23 and 37 to 40 follow from them, `PosAdjust`'s xyz moves by the place change, and 28, 29 and the fog (41 to 46)
  are the same in both eyes.
- The previous frame's rows (31 to 34, 36's xyz) are the right eye's own last frame, as NGVR's per-eye camera history gives
  it (`[Stereo] bPerEyeTemporal`): the unjittered rows and `PosAdjust` of the block made last frame for the same upload.
- Rows 24 to 27 are the first-person camera's clip-to-view. At the G-buffer they hold the other eye's: the right eye's row 24 w
  is the left eye's row 20 w of the same frame (`zqj3`, measured; 25 to 27 weren't compared). That NGVR setting the first-person
  camera after the cull is why is inferred. Community Shaders' DFTiledLighting, DFComposite and SSLR prepass read them for
  first-person pixels; whether they're the eye's own by then is unchecked. Not made: the game's are kept.
- Row 30 is the weather's wetness, different in each eye's render (that it moves with the game's clock is inferred); 35's and
  36's w aren't the camera's. The game's are kept.

In `zql3` (compare only) every made row was within 1e-5 of the game's at every upload of every frame, except `PosAdjust` and
the previous one at 0.0078: one float step at 90,000 units, as the left eye's place plus the difference rounds. Each 600-frame
window had 3000 blocks, all with a previous one (measured). With a still camera the previous rows equal this frame's unjittered
ones, so a wrong rule would match too. The harness's head turns are steps: in `zqm3` the camera moved since the last frame in
30 blocks (6 frames), and rows 31 to 34 were within 6e-8 of the game's there, 36 within one float step (measured). A smooth turn
would test more frames. The first window had one frame with different numbers
of uploads in the two eyes, so pairing by order went wrong there; the cause, the load or the frame the buffer was first found,
wasn't checked. A shared pass wouldn't pair: it makes both eyes' blocks at each upload.

The proof is those numbers, and the control showing the written blocks are the ones the right eye draws with. The made pictures
can't differ much from the game's, since the values are the game's to 1e-5. They didn't:

| Run | iRightCameraBlock | Right eye against `zqk0`: mean difference, pixels past 16 | |
|---|---|---|---|
| `zqk0b` | 0, off again | 1.36, 2.0% | measured |
| `zqk3` | 3, compared only (nothing written) | 1.90, 2.1% | measured |
| `zqk1` | 1, the made blocks drawn | 2.24, 2.3% | measured |
| `zql1` | 1, with the previous and unjittered rows made too | 1.61, 2.5% | measured |
| `zqk2` | 2, the control: offset change doubled | 21.98, 36.4% | measured |

The test copies every upload on the CPU, so it's for tests only; its cost wasn't measured.

So each upload of the game's camera block can be doubled for the other eye from NGVR's own numbers, but for the first-person
rows. This is a checked test piece: no frame is faster for it yet. Since the next piece the right eye's blocks are made as the
left eye's are uploaded, not as the right eye's are: the same numbers (`spt1`: within 0.0078 again, rows 35 and 36 only).

## One shader doubled by instance

`[Debug] iSinglePassTest` with `sSinglePassShader` (2026-11-19, batches 716 to 721, Sanctuary, harness eye 1307x1307, borrowing and
foveation off, `iRightCameraBlock=1` so the right eye draws the same made blocks). The comparison is in `SinglePassLogic.h`, with a
unit test.

The shader. The port's DFPrepass vertex stage for technique 1a, with a `SINGLE_PASS` switch (a local script makes it; the HLSL stays
out of the repo, decision 3). The left eye's camera block stays at b12, where the game binds it. The right eye's goes at b11, in
NGVR's own buffer, and each camera name becomes a select between the two by the instance's lowest bit. The game's 1a vertex shader
reads buffer 12's rows 0 to 2, 8 to 11, 35 and 36 only, all of them made. Two ways to put an eye in its half of a target twice as
wide were built:

- the half shift: the position's x becomes x/2 minus w/2 (left) or plus w/2 (right), with a clip distance at the middle, one viewport
  over both halves;
- the viewport index: the position stays the eye's own and `SV_ViewportArrayIndex` picks the eye's viewport, one per half. The device
  takes a viewport index from the vertex stage (D3D11_OPTIONS3, logged).

A first try read both blocks as a two-element struct array indexed by the eye: fxc went to 58 GB and the kernel killed it, with the
terminal it ran in (2026-11-19 08:19). The select compiles in a second. fxc now runs in a scope capped at 6 GB, checked to bind (an
8 MB cap kills it).

The right eye's block for b11 is made as each of the left eye's uploads is unmapped, from it, and written into NGVR's buffer before
the game's next draw. So at every draw of the left eye's G-buffer, b12 and b11 hold the two eyes' blocks for that upload.

The test. On frame 300 and every 600 after, and on up to 5 frames whose camera moved since the last, each G-buffer draw of the
shader is drawn again by NGVR after the game's own, through the context's calls below NGVR's hooks:

- in the left eye's G-buffer, once with two instances by the doubled shader, into side targets twice the eye's width (6 colour
  targets and a depth, made like the game's G-buffer);
- in each eye's G-buffer, as the eye draws it (the game's shader and block), into reference targets of the eye's size.

All are NGVR's, cleared on the frame, with a depth test that writes (the game's G-buffer only tests the z-prepass's). At the right
eye's end they're read back. Depth first: pixels drawn in both, and how close. Then each colour target where both drew within 16
depth steps, component by component (steps, or a half float's value). The side uses the left eye's draw list for both eyes, the
right eye's reference its own.

All measured, 11 or 12 test frames a run, 4 or 5 of them with the camera moving:

| Layout, run | Eye, where | Depth the same to the bit | Depth within 16 steps of 2^24 | Pixels drawn by one side only | Target 1 the same to the bit |
|---|---|---|---|---|---|
| Half shift, `spt5` | left, left half | 78 to 98% | 99.986 to 99.999% | 0 to 3 | 81 to 95% |
| | right, right half | 88 to 94% | 99.970 to 99.993% | 19 to 44 | 49 to 67% |
| Viewport index, `spt6` | left, left half at x 0 | 100% | 100% | 0 | 100% |
| | right, right half at x 1307 | 94 to 96% | 99.969 to 99.993% | 18 to 45 | 58 to 69% |
| Viewport index, halves swapped, `spt7` | left, right half at x 1307 | 95 to 96% | 99.963 to 99.993% | 24 to 49 | 60 to 70% |
| | right, left half at x 0 | 100% | 100% | 0 | 99.988 to 100% |
| Half shift, the eyes' blocks swapped (the control), `spt2` | both | 0.02 to 0.12% | 0.2 to 0.4% | | |

With the viewport index, an eye whose viewport is at the origin gets exactly what its own draw gives. The left eye at x 0 (`spt6`):
depth and all six targets the same to the bit on every frame. The right eye at x 0 (`spt7`): depth the same to the bit, targets 0
to 4 at 99.988% or more, and target 5 within rounding (below). Whichever eye sits 1307 pixels in loses the last bits: 4 to 6% of
depth pixels a few steps off, a few dozen edge pixels drawn by one side only, and target 1 the same to the bit at about 60 to 70%. So
the offset does it, not the right eye's block. The half shift loses bits in both halves. That the viewport offset changes the
rasterizer's or the interpolation's rounding is inferred.

The cull didn't show for this shader at this spot, with the harness's eyes: at the origin no pixel is drawn by one side only, so the
left eye's draw list drew the same pixels as the right eye's own (measured). The edge pixels seen earlier were the offset's. A wider
turn or another spot may differ. At the origin the right eye's targets 0, 1 and 3 still differ in about 0.01% of pixels with depth
the same to the bit. Two surfaces at one depth drawn in a different order by the two lists would do that (inferred, unchecked).

Target 1 is the view-space normal, sphere-map encoded (`o1.xy` in the game's pixel shaders), from the vertex stage's tangent rows. The
encoding magnifies small differences: in `spt5`'s first frame about three quarters of the right eye's off pixels in target 1 are
within 16 steps of 65535, and about 1% of them past 256.

The game's pixel shaders. Seven at these draws, two of them in 93% (dumped and read locally). All read buffer 12's row 30's x (the
wetness) and six take the motion rows (31, 32, 34 previous and 37, 38, 40 unjittered, into target 5). None take the pixel's
position. In one pass they read the left eye's block for both eyes. The right eye's motion (target 5) then stays within rounding of
its own at every frame, moved or still. It's the same to the bit at 99.75 to 99.99% of pixels when the camera moved, and 34 to 72%
when it was still, where the motion is near 0 and only its sign differs. Row 30's x was 0 in both eyes here (no rain). That it can differ
between the eyes' renders in rain is inferred: `cfc1` saw the row's other components differ.

That's what the made rows predict. The right eye's unjittered rows 37 and 38 are the left's plus the offset change times row 2, and
row 40 is row 2, so with the eye's own position (the vertex stage's, from its own row 35) the right eye's x/w is the left eye's
matrix's plus a constant. Rows 31 to 34 are last frame's made the same way, so the constant cancels in current less previous, as long
as the offset change is the same each frame, which a headset's fixed eye tangents give. So the left eye's motion rows give the right
eye's motion exactly but for rounding, for any camera motion. For technique 1a the game's own pixel shaders can draw both eyes; only
row 30's x, the wetness, is the eye's render's own, and it was the same in both here.

What it says for the shared pass. Being the same to the bit as the two-eye render was the test's instrument, not the need: a few
steps of 2^24 in one eye isn't a fault. What a shared pass needs is that everything drawn into one eye's half agrees with everything
else drawn there. With the viewport index each eye keeps its own position, so doubled draws and draws replayed one eye at a time
into that eye's viewport should agree (inferred). The half shift moves every vertex, so a shifted draw and an unshifted one can't
be promised to agree; it stays as the fallback for devices that don't take a viewport index from the vertex stage.

Its draws are extra and stall the test frames, so no timing comes from it. Next: whether a shared G-buffer can feed the game's
per-eye stages after it (what the lights, composite, AO and TAA bind, and how each maps a pixel to a UV), or a half copied into the
game's own targets, timed. Then one cull, the first-person rows, the other shaders.

## Replaying the left eye's draws for the right

The shaders aren't the only way to draw each object once. `[Debug] iSinglePassReplay` (2026-11-19, batch 722) times the lean way
for shaders not rebuilt: right after each of the game's draws in the left eye's G-buffer, NGVR sets the vertex stage's buffer 12 to
the right eye's made block and sets the viewport, makes the same draw again through the context's own call, and puts both back.
No state is read but the viewport, once a frame. Here it draws into the same targets, so the left eye's picture has both eyes'
geometry in it: for timing only. Mode 2 makes the four sets without the second draw.

Sanctuary, the user's INI with borrowing off, the user's eye (2144x2337), `iRightCameraBlock=1`, 8 windows of 600 frames after the
first, two runs of each, interleaved:

| Run | Left eye's prepass, main thread | Right eye's prepass | Harness frame | GPU, world left and right | |
|---|---|---|---|---|---|
| `spr0`, `spr0b`: off | 0.810, 0.835 ms (1323 draws) | 0.782, 0.808 | 10.02, 10.00 | 2.48 and 2.18, 2.46 and 2.16 | measured |
| `spr1`, `spr1b`: each draw replayed | 0.910, 0.901 | 0.790, 0.784 | 10.60, 10.62 | 3.04 and 2.25, 3.06 and 2.25 | measured |
| `spr2`, `spr2b`: the sets alone | 0.932, 0.903 | 0.815, 0.780 | 10.10, 10.11 | 2.50 and 2.28, 2.50 and 2.28 | measured |
| `sprk`: the right eye's prepass skipped (`sSkipStage=prepass:1`) | 0.801 | 0 | 8.91 | 2.45 and 1.14 | measured |

The frame and GPU columns are the last window's. The harness frame is GPU-bound here (frame about GPU plus 0.55).

- Replaying 1324 draws costs the main thread 0.07 to 0.10 ms, about 0.07 microseconds a draw (main-thread time, from the stage
  timer). The sets alone cost the same within
  the noise, so the second draw itself costs the main thread little. That DXVK records it on its own thread is inferred.
- The game's own submit of the right eye's G-buffer costs 0.78 to 0.81 ms of main thread. Skipping it took 0.82 ms off the right
  eye's main thread and 1.04 ms off its GPU (`sprk`). With the stage skipped the right eye's depth stays cleared, and its picture is
  fog and sky.

Those runs are GPU-bound, so their frame times are the GPU's. Batch 723 ran the same at a small eye (1024x1116 before the render
scale), where the main thread is the bound: no wait at present, GPU 6.25 ms against a frame of 8.27. The frame column is the mean of
the last four windows of each run:

| Run | Harness frame | Right eye's world, main thread | GPU | |
|---|---|---|---|---|
| `sprs0`, `sprs0b`: off | 8.30, 8.26 ms | 2.60, 2.58 | 6.25, 6.26 | measured |
| `sprs1`, `sprs1b`: each draw replayed | 8.36, 8.35 | 2.59, 2.57 | 6.39, 6.36 | measured |
| `sprsk`, `sprskb`: the right eye's prepass skipped | 7.06, 7.07 | 1.60, 1.59 | 5.45, 5.44 | measured |

In a main-thread-bound frame, skipping the right eye's G-buffer submit takes 1.2 ms off the frame (15%), more than the stage's own
0.80 ms: the left eye's world falls 0.2 ms too. That the rest is DXVK's own thread, which the main thread waits on when its queue is
full, is inferred. The replay puts 0.08 ms back. So a replay draws the right eye's G-buffer for a small part of what the game's own
submit costs the frame, with no shader rebuilt, if the replayed half can stand in for the skipped stage. Rebuilt shaders would save
the last 0.08 ms; they're a later speed-up, not a precondition. The GPU still draws the right eye's G-buffer either way.

Whether the replay draws the right eye's picture for every shader, not just technique 1a's: `[Debug] iSinglePassTest=5` (batches
724 and 725, Sanctuary, the harness eye 1307x1307, test frames as before). Every draw of the left eye's G-buffer is drawn again by
NGVR with the game's own shaders and states: into the side's left half as the game drew it, into its right half with the viewport
moved an eye's width and the right eye's made block at the vertex stage's buffer 12, and into the left eye's references; the right
eye's draws into its own. 6 is the control, the right half with the left eye's block. All measured:

- The stage, on every test frame: 1181 to 1329 draws (937 to 1017 indexed, 214 to 270 not indexed, 30 to 45 indexed instanced),
  every one into the same six targets and depth, one viewport at the corner, no scissor, no hull, domain or geometry shader. So
  each could be replayed.
- The left half against the left eye's own draws: the same to the bit, depth, stencil and all six targets, on every frame.
- The right half against the right eye's own draws (`spt8`, 12 frames, 5 with the camera moving): depth the same to the bit at 94.3
  to 95.2% of pixels, within 16 steps at 99.88 to 99.94%; 14 to 43 pixels drawn by one side only. The stencil the same wherever
  both drew it, but for 1 to 7 pixels. By target, within rounding: 0 at 99.5 to 99.8%, 1 at 65 to 80% (0.7% past 256 steps), 2 and
  4 all, 3 at 99.96%, 5 (motion) at 87 to 99.998%. That's what technique 1a alone gave with its eye 1307 pixels in (`spt6`), a little
  wider: target 1 past 256 steps 0.7% against 0.09%, motion within rounding 87% against 100% on the worst frame (still frames, where
  near-zero motion has the finest rounding unit).
- The control (`spt9`): depth the same at 0.006 to 0.12%, 18,000 to 40,000 pixels drawn by one side only. So the right half is the
  right eye's.
- The 19 distinct pixel shaders those draws use (`spt10`, dumped and read locally) all read buffer 12's row 30's x and 17 of them the
  motion rows (31, 32, 34, 37, 38, 40), nothing else of it; none takes the pixel's position. Two also read a buffer 0 row added to
  texture coordinates. So the pixel stage needs nothing of the right eye's block but the motion rows, which cancel as above.

So at this spot every G-buffer draw replays for the right eye with nothing but buffer 12 changed, and what differs is the moved
viewport's rounding. That other places hold no shader that reads more (tessellated terrain, say) is unchecked: the census line
says so where it finds one.

The copies alone: `[Debug] iSinglePassCopy` (batch 726, the user's INI and eye 2144x2337, Sanctuary). At the left eye's G-buffer end,
every frame, the game's six targets are copied into the right half of NGVR's double-width set, depth and stencil by full-screen draws
(`SinglePassCopy.cpp`: the depth by `SV_Depth` with the stencil replaced by 0, then bits 0x01 and 0x80 by two draws under write masks,
keeping the pixels whose source has the bit), the game's are cleared, and copied back the same way. Every 600 frames the game's are
read back before and after. All measured:

- `spc1`, `spc1b`: all six targets, depth and stencil the same to the bit after the round trip, at every check. The stencil held only
  bits 0x81, as the copy assumes.
- `spc2`, the control, cleared and not copied back: 0 to 38% of each target the same (100% for target 4, which is mostly cleared to
  0), depth 39%. So the copies are what put it back.
- GPU, left eye: the whole round trip took world left from 2.48 to 3.78 ms (measured). Split, copy out and the clears 0.40 ms and
  copy back 0.42 (0.66 less the 0.24 the control's span holds with nothing copied; inferred, as that span may hold the clears' work).

So one half copied into the game's targets costs about 0.4 ms of GPU at the user's eye, and the side-by-side layout needs one for each
eye: about 0.8 ms a frame, on a GPU the user's frame is bound by. That rules the layout out for the user, and makes it a trade for a
main-thread-bound player (inferred).

The other layout, the right eye's replays into a set of its own the eye's size with the render targets switched to it and back at
each draw (`iSinglePassReplay=3`, batch 727, the user's eye; its later stages could have read that set with no copy). The followed
binding was what's bound at every check (2652 of 2652), and every draw was replayed. But the left eye's world took 26.8 ms of GPU against 2.49 off and 3.05 with the replay into the same targets (`spr3`, `spr3b` against
`spr0c`, `spr0d`, `spr1c`), and the left eye's prepass 1.62 to 1.67 ms of main thread against 0.81 (measured). Why: under DXVK each
switch ends a render pass (inferred, and only shown for DXVK). So per-draw switching is out, and drawing both eyes in one pass means one set of targets holding both: side by side, or a texture array with a vertex
stage that picks the slice, which only rebuilt shaders can do.

### The whole path, timed with what's built (batch 728)

Before building the live version, its pieces together: the left eye's G-buffer replayed for the right into the same targets
(`iSinglePassReplay=1`), the right eye's prepass skipped (`sSkipStage=prepass:1`), and two copies' worth of GPU (`iSinglePassCopy=3`:
out, clear and back, no checks). The picture is wrong; the timing is the path's, but its GPU is a floor, since replays into the same
targets cost less than the right eye's own (0.47 ms against the right prepass's 0.79 at Sanctuary). Runs alternate off and on, and are
paired only where the right eye's lights stage puts both in the same run-to-run mode (0.19 or 0.26 ms at Sanctuary): pairs that
cross modes differ by about 0.37 ms for nothing. The harness frame, mean of the windows after the first two:

| Where, eye | Off | The whole path | Frame | Present wait (off, on) | Measured or inferred |
|---|---|---|---|---|---|
| Sanctuary, 1024x1116 (main-thread bound) | 8.19, 7.85 | 7.51, 7.15 | -0.68, -0.70 (a third pair crosses modes: -0.31) | 0.01, 0.01 | measured |
| Diamond City's upper stands, 1024x1116 | 12.20, 12.68 | 10.96, 11.26 | -1.24, -1.42 | 0.01, 0.01 | measured |
| Sanctuary, the user's eye (GPU bound) | 9.89, 9.82 | 10.18, 10.17 | +0.29, +0.35 (crossed modes both) | 1.9-2.4, 3.0-3.4 | measured |
| Diamond City's upper stands, the user's eye | 12.79, 12.48 | 11.65, 11.66 | -1.14, -0.82 | 0.01, 0.3 | measured |

- The right eye's world on the main thread drops 0.8 ms at Sanctuary and 1.3 to 1.5 at Diamond City (measured). The frame gains less:
  the replays and copies cost the left eye's world some of it.
- At Diamond City's upper stands the user's own eye is main-thread bound off (12.5 to 12.8 ms, no present wait), past a 90 Hz frame.
  With the path it waits on the GPU at present, so the floor GPU is what's left (inferred). The live path's GPU is about 0.3 to 0.5 ms
  dearer than the floor (the right eye's own replays against the same targets'), so it would gain about 0.5 to 0.8 ms there
  (inferred).
- At Sanctuary at the user's eye, bound by the GPU, it costs 0.3 ms at the floor, so about 0.6 to 0.8 live (inferred): off is better
  there.

So the option pays where the main thread binds: busy places and slower CPUs. It costs where the GPU binds. It's a setting for the
player, off by default.

## The live path: `[Stereo] bSinglePass` (`OnePass.cpp`)

Side by side, as batch 728 priced it. Off in the repo and in the user's INI.

- The left eye's G-buffer stage draws into NGVR's targets twice the eye's width. Each of the game's binds of its G-buffer targets
  (`OMSetRenderTargets`) is swapped for NGVR's views, so the left eye draws in the left half by its own viewport.
- After each of its draws the draw is made again for the right eye: the vertex stage's buffer 12 set to NGVR's buffer with the
  right eye's camera block (made at each of the left eye's uploads, `ShaderSwap.cpp`), the viewports and scissor rects moved one eye
  right, then all put back.
- At the stage's end the game's own targets are bound again (the game's state cache believes them bound) and the left half copied
  in: colours by region, depth and stencil by `SinglePassCopy.cpp`'s draws (bits 0x81, `[Debug] iSinglePassStencilBits`).
- At the right eye's G-buffer stage the stage is left out. The right half is copied in, and buffer 12 gets the block the right
  eye's last upload would have left. Its made blocks are kept for the next frame's previous rows, as its own stage end would.
- Anything that doesn't fit sends that frame's right eye through its own stage: a bind mixing the G-buffer's targets with others (the
  left eye's draws so far are put back first and it carries on in the game's), a draw into other targets, a draw with another
  buffer 12, a failed copy. The game's targets made again (a new size) are noticed by a whole set of strangers, and NGVR's remade
  after them; untested. Every 600 frames the log says how many frames went one pass and why the rest didn't.
- It turns `bBorrowRightEye` and `iAoFirstPerson` 1 off (both work inside each eye's G-buffer stage) and leaves the G-buffer
  unfoveated (its targets are two eyes wide). It needs `bZPrePass=0`. The hooks go in at the start, so it takes effect then.
- Its targets cost about 280 MB at the user's eye (six targets and depth, twice 2144x2337).

Two things it took (measured):

- The draw and bind hooks were only installed for the stage trace and a few UI settings. Batch 730's runs without
  `bTraceStages` never found buffer 12 ("no camera blocks yet" every frame); with it (`op1t`) every frame went one pass.
- The G-buffer hook without the stage trace (`HookedGBuffer`) didn't call the camera block's stage start and end. It does now when
  single pass is on.

What it gives, measured at Sanctuary (harness eye 1307x1307, the user's INI, borrowing off and the G-buffer unfoveated throughout):

- Every frame one pass once the camera blocks exist (from the second window: 600 of 600), 1322 to 1326 draws a frame made again;
  Diamond City's upper stands 1848 to 1854 (`opq3`).
- `[Debug] iSinglePassCheck` (every 600 frames the right half read back as put in, then the right eye's own stage drawn from a
  cleared depth, read back and compared). Against the right eye's own drawn with the made blocks (`op4b`, `iRightCameraBlock=1`):
  depth the same to the bit at 95.1%, within 16 steps at 99.92%; targets 0, 2, 3 and 4 within rounding at 99.5% or more, target 1
  (the sphere-mapped normal) at 66 to 81%, motion at 88 to 97%. That's the moved viewport's last bits, as `iSinglePassTest=5` found.
  Against the right eye's own blocks (`op4a`): depth within 16 steps at 95.9 to 99.8%, target 1 within rounding at 13 to 18%: the
  made blocks' 1e-5 differences, which the encoding magnifies.
- Stills with bSinglePass toggled inside one run (`[Debug] sTimedSettings`, the world's time at 0.001 so the scene holds): on, off,
  on, off four seconds apart. At Sanctuary (`opq1`) the right eye's on against off differ at 7.8 to 8.5% of pixels by more than 2
  and 0.35 to 0.41% by more than 8, against 6.6 to 7.7% and 0.23 to 0.32% between two frames both on or both off; past 32,
  0.001 to 0.004% against 0.0002 to 0.0016%. The left eye's on against off sit within its own floor. The differences are an even
  grain over both eyes, the fingers' edges, nothing the right eye has alone. Diamond City (`opq3`): both eyes within the floor.
- The control, buffer 12 not written at the skip (`iSinglePassCheck=2`, `opq2`): the same as with it. The right eye's later stages
  upload their own block before reading it (inferred). The check frames also found the written block within 0.0078 of the right
  eye's own last upload but for row 24 (0.15), and once rows 30, 35 and 36 far off (the frame's last upload of another kind). It's
  kept: it costs one small map.
- Across separate runs the stills' noise is larger than the effect (two off runs differ at 9 to 10% of pixels by more than 8, wind and
  hands), so they're not a test here.

### What it costs and saves (batch 738)

Off is the user's INI as it is (borrowing on, the G-buffer foveated); on adds `bSinglePass=1`. The harness frame, mean of the windows
after the first two; pairs alternate off and on.

| Where, eye | Off | On | Frame | Main thread, both eyes' worlds | GPU | |
|---|---|---|---|---|---|---|
| Sanctuary, 1024x1116 (main-thread bound) | 7.20, 7.25, 7.23 | 6.76, 6.83, 6.74 | -0.42 to -0.49 | 5.96 to 5.50 | | measured |
| Diamond City's upper stands, 1024x1116 | 12.14, 12.26 | 11.03, 11.27 | -1.0, -1.1 | 10.65 to 9.60 | 8.5 to 7.5-7.8 | measured |
| Sanctuary, the user's eye (GPU bound) | 10.29, 10.30 | 11.35, 11.41 | +1.06, +1.11 | 5.57 to 5.30 | 9.95 to 11.04 | measured |
| Diamond City's upper stands, the user's eye | 12.38, 12.28 | 13.61, 13.70 | +1.2, +1.4 | 10.90 to 9.75 | 12.0 to 13.3 | measured |

- The main thread saves 0.45 ms at Sanctuary and about 1.1 at Diamond City. The right eye's world drops 0.7 and 1.4 ms; the left
  eye's grows 0.25 to 0.4, of which the replays are 0.20 ms and the copies 0.01 (its own clock, `one pass: main thread a frame`).
- The GPU pays about 1.1 ms at the user's eye: the two copies (about 0.4 ms each way) and the G-buffer unfoveated in both eyes. At
  Diamond City at the user's eye, main-thread bound off by a hair, it becomes GPU bound and slower.
- So it's for a slower processor with GPU to spare: off by default, and off in the user's INI, whose frame is GPU bound.

Again with SteamVR, its compositor and ALVR shut (batch 740 and 740b, 2026-11-19; batch 738 had them up). Frame, the median of the
last three windows:

| Where, eye | Off | On | Frame | GPU off to on | |
|---|---|---|---|---|---|
| Sanctuary, 1024x1116 | 7.01, 6.85, 7.08, 6.86 | 6.41, 6.37, 6.52, 6.41 | -0.45 to -0.60 | 5.0 to 4.8 | measured |
| Diamond City's upper stands, 1024x1116 | 12.09, 11.87, 11.52 | 10.73, 10.82, 10.60 | -0.9 to -1.4 | 8.3 to 7.6 | measured |
| Sanctuary, the user's eye | 10.06, 10.07 | 11.14, 11.17 | +1.1 | 9.71 to 10.80 | measured |
| Diamond City's upper stands, the user's eye | 11.93, 12.01 | 13.28, 13.19 | +1.2, +1.35 | 11.6 to 12.9 | measured |

The off frames are 0.2 to 0.4 ms quicker with SteamVR shut; what single pass saves and costs is the same. Two more Sanctuary pairs
(c and d, 6.86 against 6.63 and 6.95 against 6.85) ran while files were being read on the same machine and are left out; 740b's two
pairs, run with nothing else, agree with a and b.

With the camera moving (`oxm1`, walking forward and turning by the sticks through the run, `iRightCameraBlock=1`), the check frames compare as with it still: motion (target 5) the
same within rounding at 90 to 98% over 15 checks and never past 256 units, depth bit-exact at 95%. The fallbacks (a bind that mixes
targets, a draw into others, another buffer 12, a failed copy, the targets made again) have not been met in these runs: only the
check frames and the first frames before the camera blocks exist ("no camera blocks yet") have sent the right eye through its own
stage. They're untested.

The first timing (batch 733) had the path slower everywhere: +0.4 to +0.8 ms at Sanctuary's small eye. Its own clock said the
replays cost 0.17 ms, so the rest was elsewhere. `[Debug] iSampleRenderThread` (new: samples the render thread's instruction pointer)
put NGVR.dll at 14 to 19% of the render thread against 1.9% off, nearly all in `std::vector<float>::assign`'s memcpy: the Unmap hook
copying each of the game's buffer 12 uploads out of the mapped memory. That memory is write-combined, under DXVK the card's own where it
can be, and each read crosses the bus. Now the game's discarding maps of buffer 12 are handed NGVR's own memory, copied into the mapped
memory at the unmap, written and never read; NGVR.dll is 3.2 to 3.5% (`oxp1`). The check against the right eye's own (`oxk1`) is as
before: depth the same to the bit at 95%, within 16 steps at 99.9%. `iRightCameraBlock` had the same cost and the same fix.

What could take GPU time back: foveating the two-eye targets (a rate image with a centre per half), which would need NGVR's DXVK patch
to take one; untried.

## What it would buy and cost at the user's settings

Sanctuary, the user's INI of 18 November (foveation on), harness eye 2144x2337. Borrowing on: `nfa1b`, `nfa1c`; off: `nbr0`,
`nbr0b`.

| | Left eye | Right eye, borrowing on | Right eye, borrowing off | |
|---|---|---|---|---|
| Main thread, whole world render | 2.70 ms, 2669 draws | 1.86 ms, 1511 draws | 1.87 ms, 1506 draws | measured |
| of it, cull and lists (`accum`) | 0.65 | 0.57 | | measured (`nfa0`, foveation off) |
| of it, G-buffer submit (`prepass`) | 0.78 | 0.73 | | measured (`nfa0`) |
| GPU, G-buffer | 0.99 | 0.57, plus the borrow mask 0.44 | 0.98 | measured |
| GPU, deferred lights | 0.79 | 0.26 | 0.39 | measured |

The prize is main-thread time: up to about 1.3 to 1.9 ms of the right eye's. The user's frame isn't main-thread bound.
In the headset sessions of 17 and 18 November the main thread waited 6 to 12 ms a frame for the GPU at every spot logged.
So it would make no frame faster there (inferred).

A shared G-buffer pass draws both eyes before either eye's depth exists, so the borrow mask can't apply to it. That loses
nothing at the user's settings: the right eye's G-buffer costs 0.98 ms without the mask and 1.01 with it, the mask
included. Borrowing as a whole now costs GPU time with these settings (foveation on, AO off), at all three spots measured:

| Spot | Borrowing on: GPU ms, harness frame ms | Off | |
|---|---|---|---|
| Boston Common, interleaved on one build (`bcb1`, `bcb1b`; `bcb0`, `bcb0b`) | 9.16, 9.25; 9.48 to 9.58 | 8.95, 8.91; 9.25 to 9.29 | measured |
| Sanctuary (`nfa1b`, `nfa1c`; `nbr0`, `nbr0b`: two batches, two builds) | 9.68, 9.66; 9.93 to 10.04 | 9.48, 9.52; 9.73 to 9.91 | measured |
| Vault 81, one pair (`vcb1`; `vcb0`) | 9.21; 9.78 | 8.78; 9.26 | measured |

That's borrowing with `bBorrowBeforeForward` on, as the user has it. The left eye's forward stage is 0.72 ms with it and
0.38 without at Boston Common (measured); that this is `bBorrowBeforeForward`'s compose is inferred. The right eye's
stills look the same either way. So single-pass costs about nothing on the GPU here once borrowing is off, and gains only
main-thread time (inferred).

It also needs every world shader family rebuilt in two stages. The prepass pixel shader reads the camera too: the
previous and unjittered view-projection for motion vectors, and view-to-world. The forward stage's effect, sky, water
and particle shaders, the distant trees, and the image-space passes (AO, TAA, DLSS stay per eye) all follow. Community
Shaders has no HLSL for BSLightingShader.

## Decisions for the user

1. Borrowing (`[Stereo] bBorrowRightEye`) off in the user's INI: 0.2 to 0.4 ms of GPU a frame at three spots. The user's
   call; the play-test list asks for a headset check.
2. The full shared pass. Answered 2026-11-19: the user asked to keep going on single-pass, since not everyone has a
   5800X3D and more performance is always good. The user's own frame is GPU-bound in every log so far. The nearest in the harness is Diamond City's upper stands (`dcp3`, HANDOFF's busy
   places): about 10.2 ms of main-thread work against 11.6 of GPU, the right eye's world 2.95 ms of it (measured). A CPU about
   15% slower than the user's 5800X3D would be main-thread bound there (inferred).
3. Committing the port's HLSL: it's GPL-3.0-or-later and reconstructs the game's shaders. The repo's rule keeps the
   game's shader bytecode out. Whether HLSL rebuilt from it may go in is the user's call. Until then it stays in refs/,
   with any changes as a patch.
