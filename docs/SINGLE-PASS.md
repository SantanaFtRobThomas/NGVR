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
| A second camera block for the other eye | not started | |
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

## What it would buy and cost at the user's settings

Sanctuary, the user's INI of 18 November, harness eye 2144x2337, foveation off (`nfa0`):

| | Left eye | Right eye | |
|---|---|---|---|
| Main thread, whole world render | 2.82 ms, 2649 draws | 1.93 ms, 1510 draws | measured |
| of it, cull and lists (`accum`) | 0.65 | 0.58 | measured |
| of it, G-buffer submit (`prepass`) | 0.78 | 0.73 | measured |
| GPU, G-buffer | 1.15 | 0.66, plus the borrow mask 0.43 | measured |
| GPU, deferred lights | 0.91 | 0.34 | measured |

The prize is main-thread time: up to about 1.3 to 1.9 ms of the right eye's. The user's frame isn't main-thread bound.
In the headset sessions of 17 and 18 November the main thread waited 6 to 12 ms a frame for the GPU at every spot logged.
So it would make no frame faster there (inferred).

The cost is GPU time. The right eye's G-buffer draws only where the borrow mask says the left eye can't supply the
pixel, which saves about 0.5 ms. A shared G-buffer pass draws both eyes before either eye's depth exists, so that mask
can't apply to it. The lights stage could still use a mask made after the shared pass. So single-pass would add about
0.5 ms of GPU work a frame at Sanctuary, where the user is GPU-bound (inferred from the table).

It also needs every world shader family rebuilt in two stages. The prepass pixel shader reads the camera too: the
previous and unjittered view-projection for motion vectors, and view-to-world. The forward stage's effect, sky, water
and particle shaders, the distant trees, and the image-space passes (AO, TAA, DLSS stay per eye) all follow. Community
Shaders has no HLSL for BSLightingShader.

## Decisions for the user

1. Go on to the second camera block (step 7)? It's a contained test: the right eye's G-buffer drawn with the left eye's
   frame constants plus an eye-1 block, which must match today's right eye. It proves the per-eye constants, not a
   speed-up.
2. The full shared pass: worth building only if a place turns up where the main thread, not the GPU, sets the frame time.
   None has in the user's logs so far.
3. Committing the port's HLSL: it's GPL-3.0-or-later and reconstructs the game's shaders. The repo's rule keeps the
   game's shader bytecode out. Whether HLSL rebuilt from it may go in is the user's call. Until then it stays in refs/,
   with any changes as a patch.
