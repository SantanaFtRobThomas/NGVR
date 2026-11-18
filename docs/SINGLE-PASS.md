# Single-pass stereo: where it stands

Status: 2026-11-19. The other eye's camera block is made from the left eye's at each of the game's uploads and checked
against the game's, every row but the first-person camera's (24 to 27) and the weather's wetness (30). The user asked to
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
| Doubled instances, side-by-side targets, one cull, image passes | not started | |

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
rows. This is a checked test piece: no frame is faster for it yet. The next piece is a doubled buffer 12 (both eyes' blocks
at each upload, made at the `Unmap` as here) read by the port's DFPrepass for technique 1a by instance, drawn twice into the two
eyes' halves, proved on that one technique's draws first. After it: the first-person rows from the eye's own first-person camera,
the other world shaders, one cull, and the image passes.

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
