# Single-pass stereo: where it stands

Status: 2026-11-18, the first step built. The user asked to start on single-pass shaders, after Skyrim VR's
approach. PLAN.md's Phase B has the background and the Boston ceiling.

## What single-pass means here

Today NGVR runs the game's world render twice a frame, once per eye. Single-pass draws each object once for both eyes:

- The render target holds both eyes side by side.
- Each draw has its instance count doubled. The vertex shader takes the eye from the instance number, places the vertex
  with that eye's camera and moves it into that eye's half. A clip distance cuts it at the middle.
- The per-frame camera constants (the game's constant buffer 12) need a second copy for the other eye.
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
| A second camera block for the other eye, in code | not started | |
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
  drew. The world transform is absolute and the camera's position comes off in the shader (`PosAdjust`). So doubled instances
  can share one draw's per-object constants.
- Per frame (buffer 12, 47 rows): the world-to-view rotation is the same in both eyes. They differ in the projection's x
  offset (row 4: 0.0696 left, -0.0702 right), the matrices made from it (world-to-clip, clip-to-world, clip-to-view, the
  first-person one, previous and unjittered world-to-clip), and the camera's position (`PosAdjust`, about 1.9 units either
  side). Each eye's world-to-clip row is its view-to-clip times the shared world-to-view, to the log's six figures (checked
  by hand for row 8 in both eyes).
- Three w components differ too (rows 30, 35, 36: 10 to 175 left, 0.125 right). None of the port's DFPrepass or DFLight
  code reads them.

So the other eye's block is the left eye's with its own projection offset and position, and what follows from them.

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
2. The full shared pass: worth building only if a place turns up where the main thread, not the GPU, sets the frame time.
   None has in the user's logs so far.
3. Committing the port's HLSL: it's GPL-3.0-or-later and reconstructs the game's shaders. The repo's rule keeps the
   game's shader bytecode out. Whether HLSL rebuilt from it may go in is the user's call. Until then it stays in refs/,
   with any changes as a patch.
