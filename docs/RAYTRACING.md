# Optional ray tracing in NGVR: what it would take

Written 2026-12-15 for the user's question: "start looking at the possibility of including optional ray-tracing. What would it take, and
can we learn anything from community shaders?". It began as a study. Its first step, an in-game probe (`[RayTracing] iProbe`, off by
default), was built on 16 December: see "The in-game probe" below. "Measured" means a run on this machine, "sourced" code read in `refs/`
or a link below, "inferred" neither.

## The short answer

- It's possible, and it would be a large project. Direct3D 11 has no ray tracing (sourced), so NGVR would need one of two routes:
  Vulkan ray queries inside its own DXVK, or a Direct3D 12 device beside the game's Direct3D 11 one.
- The card can do it. The RTX 5060 Ti reports Vulkan ray queries and D3D12 ray tracing tier 1.2 with shader model 6.6 through
  vkd3d-proton (measured).
- Sharing between the two devices works under DXVK and vkd3d-proton, in the game too: NGVR's probe shares each eye's depth with a D3D12
  device beside DLSS and traces boxes into it (measured, 16 December). The fence order Community Shaders uses costs about 10 ms an eye
  under Proton; with the wait at the end of the eye instead, the copy and the round trips cost about 0.4 ms a frame (measured, below).
- One ray a pixel is cheap next to the frame, but the frame has little room. In a synthetic scene a sun-shadow ray costs 0.26 to
  0.39 ms an eye at 1430x1559 (measured; an AO ray reached 1.2 ms in a denser layout), so about 0.5 to 0.8 ms for both eyes before
  copies and denoising (inferred). Diamond City's frame was 13.7 ms against 13.9 at 72 Hz with the game's AO on, Sanctuary's 11.2
  (measured, batch-2296). Since 36d8754 the user's INI has the AO off in dry weather: 12.9 and 10.6 ms (measured, one run each,
  16 December), so about 1 ms to spare at Diamond City. A ray pass the size of the probe's (1.5 ms) still costs 72 Hz there unless it
  replaces something the game draws now, or dynamic DLSS lowers the render size (inferred).
- The hard part is the scene, not the rays: getting Fallout 4's precombined meshes, skinned actors, alpha-tested foliage and NGVR's
  own hands and gun into acceleration structures, and keeping them current (sourced and inferred, below).
- Community Shaders teaches a lot. Skyrim's has a working ray-tracing branch (PR 1658): a D3D12 side device, not built for VR. The
  Fallout 4 port (cs4) has no ray tracing, but it has the D3D12 bridge, the places where each lighting term lives, and a GPU reader of
  the game's own vertex buffers.
- The best first effects are ray-traced ambient occlusion or sun shadows, one ray a pixel each. Global illumination and reflections
  cost far more than the 1 ms Diamond City has to spare (inferred).

## Two routes from a Direct3D 11 game to rays

| | Route A: Vulkan ray queries in NGVR's DXVK | Route B: a D3D12 device beside D3D11 | Kind |
|---|---|---|---|
| How | A new call on NGVR's DXVK extension, like the shading-rate image it already adds, builds acceleration structures and runs a compute pass with ray queries | NGVR makes its own D3D12 device on the same adapter; game targets cross as shared textures, the order as a shared fence | inferred |
| Who does it this way | No one found | Skyrim CS PR 1658 for ray tracing; cs4 for its D3D12 upscaling and frame generation | sourced |
| Windows | Only if the game runs through DXVK there too (DXVK runs on Windows, but the whole game then goes through Vulkan) | Natively | inferred |
| Linux | Proton with NGVR's DXVK | DXVK and vkd3d-proton: works in the game, beside Streamline's DLSS | measured |
| Game geometry | DXVK holds the game's vertex and index buffers as Vulkan buffers with device addresses, but without the usage bit Vulkan requires of acceleration-structure build input; the patch would add it, then no copies (sourced, DXVK's `d3d11_buffer.cpp` at a78a467c; enough inferred) | DXVK shares only 2D textures, not buffers (its `CreateSharedHandle` takes the texture path and returns `E_INVALIDARG` otherwise), so vertices come from the CPU copies the game keeps, or a D3D11 compute copy into a shared texture | sourced (DXVK 3.1.1-97 code); the copy inferred |
| Upkeep | A large patch on DXVK to carry across its updates; DXVK upstream takes no machine-written changes | Plain D3D12 code; two devices and Streamline on both untested together | inferred |

One more point for route B: Skyrim CS's ray tracing turns off CS's own D3D12 upscaler, because "Upscaling also creates a DirectX12
device which results in a crash" (sourced, `Raytracing.cpp:102-106`). NGVR's DLSS runs through Streamline on D3D11, so that exact clash
may not apply (inferred). Under Proton it doesn't: the probe's D3D12 device and NGVR's DLSS ran together in every run (measured).
On Windows it's untested.

A variant of route B is D3D11On12: the game's D3D11 device made on top of a D3D12 one, so both see the same resources. DXVK has
supported it with vkd3d-proton since 2.2 (sourced). It wasn't tried here.

## What was measured

A standalone probe, `tools/rtprobe` (run with `run.sh OUTDIR`), outside the game, on an idle GPU. System Wine 11.20 staging, NGVR's
DXVK 3.1.1-97, Proton Experimental's vkd3d-proton 3.2.0, NVIDIA driver 615.78.08. Raw outputs are in `shots/work/s1112/rtprobe/`.
Proton's own Wine was not run.

| What | Result | Kind |
|---|---|---|
| Adapter | NVIDIA GeForce RTX 5060 Ti, 16 GB | measured |
| D3D12 ray tracing tier, shader model | 1.2, 6.6 | measured |
| Vulkan | `VK_KHR_ray_query`, `acceleration_structure`, `ray_tracing_pipeline`, `ray_tracing_position_fetch` | measured |
| A D3D11 texture read in D3D12, after a fence | 64 127 191 255, as D3D11 cleared it | measured |
| A D3D12 copy read back in D3D11, after a fence | 10 20 30 40, as D3D12 wrote it | measured |
| Bottom-level build, 64 meshes of 32,768 triangles (2.1 million) | 36.6 ms, about 57 million triangles a second | measured |
| Their memory | 123.9 MB, about 59 bytes a triangle | measured |

Per eye, ms, the median of 30 compute dispatches, one ray a pixel:

| Instances (top-level size) | Top-level rebuild | Pixel size | Primary ray | AO ray (1.4 m) | Sun ray | Kind |
|---|---|---|---|---|---|---|
| 2,048 (0.6 MB) | 0.104 | 1430x1559 | 0.582 | 0.279 | 0.260 | measured |
| 2,048 | | 2144x2337 | 0.978 | 0.587 | 0.555 | measured |
| 8,192 (2.4 MB) | 0.166 | 1430x1559 | 0.662 | 0.389 | 0.386 | measured |
| 8,192 | | 2144x2337 | 1.470 | 0.844 | 0.840 | measured |
| 32,768 (9.4 MB) | 0.359 | 1430x1559 | 1.822 | 0.611 | 0.568 | measured, camera buried in clutter |

1430x1559 is two thirds of the user's eye on each side, 2144x2337 the whole eye. At 2,048 instances 59% of pixels hit something and 16% of
sun rays were blocked; at 8,192, 68% and 41%. A denser first layout of the same 8,192 took the AO ray to 1.205 ms, so these move two to
four times with the scene (measured).

What the numbers don't include:

1. Alpha-tested surfaces: every ray here is opaque, while foliage needs an any-hit shader that samples its texture.
2. Denoising, and the copies of depth and normals into the second device.
3. The fence waits under a loaded GPU.
4. A real scene: the meshes are displaced grids, not Fallout 4's.
5. Streamline, the game and the headset in the same process.

## The in-game probe (16 December)

`[RayTracing] iProbe` (`src/RayProbe.cpp`, `RayProbeLogic.h`, `src/shaders/RayProbe.hlsl`) makes a D3D12 device on the game's own
adapter, loading `d3d12.dll` by hand, and runs at the game's AO pass for each eye. Each level adds one step, so a fault or a cost
names its step:

1. The device, and a fence made in D3D12 and opened in D3D11.
2. Each eye's depth copied (the drawn corner, by a D3D11 compute pass) into an R32 texture shared with D3D12.
3. A round trip through the fence each eye, with no D3D12 work.
4. 48 test boxes around where the left eye first stood, in one bottom-level and one top-level structure, rebuilt each frame. Two
   inline rays a pixel (DXC's `cs_6_5`, built by CMake): from the eye to the boxes, and from the surface toward a fixed light.
5. The result multiplied over the eye's picture before DLSS (with DLSS off, level 5 draws nothing; the dumps still show the result).

batch-2314 and 2316 ran the user's INI at Sanctuary under Proton, NGVR's DXVK, at the harness eye (1307x1307 drawn at DLSS
Performance):

| What | Result | Kind |
|---|---|---|
| The device | NVIDIA GeForce RTX 5060 Ti, `C:\windows\system32\d3d12.dll` (vkd3d-proton), tier 1.2, shader model 6.6 | measured |
| DLSS through Streamline beside it | ran in every run; no crash | measured |
| Depth copy, D3D11 GPU | 0.021 ms an eye | measured |
| Top-level rebuild, 48 instances | 0.050 ms a frame | measured |
| Two rays a pixel, 1307x1307 | 0.18 ms an eye | measured, 48 boxes only |
| The same at the user's eye, 2144x2337 (batch-2317) | 0.48 to 0.52 ms an eye: 2.9 times the pixels | measured |
| Render thread | 0.04 to 0.06 ms an eye | measured |
| The pictures | boxes behind nearer grass, shadows on the ground, both eyes agreeing; after a 29 degree turn and a step they stay over the same ground; at Diamond City (batch-2317) the stair railings stand in front of the boxes' shadows | measured |
| The repo INI (DLSS off, the game's AO on in dry weather; batch-2318) | traced every frame, the same pictures, no warning the probe-off run lacks; about 0.2 ms of frame in the unpaced harness | measured |

### The fence

Community Shaders' order on Windows is: D3D11 signals, D3D12 waits for it, does its work and signals, D3D11 waits for that before going
on. Under Proton that left D3D11's queue waiting about 10.3 ms an eye (median, levels 3 to 5 alike, so not the work's cost); the frame
went from 7.4 ms to 15.7 and 22.9 (measured, rpw0).

`tools/rtprobe` with `fence` in place of the instance count times each leg outside the game in seconds (Proton Experimental's Wine,
a new prefix; outputs in `shots/work/s1112/rtprobe/fence-1216/`):

| Leg, 60 runs each, medians | NGVR's DXVK (3 runs) | Proton's DXVK (2 runs) | Kind |
|---|---|---|---|
| A D3D11 signal seen by D3D12 | 0.055 ms | 0.052, 0.058 | measured |
| A D3D12 signal seen by D3D11 | 0.072 to 0.074 | 0.068, 0.086 | measured |
| D3D12 waits on a value already reached | 0.136 to 0.156 | 0.149, 0.158 | measured |
| D3D11 waits on a value already reached | 0.104 to 0.124 | 0.101, 0.104 | measured |
| D3D12 waits, then D3D11 signals | 10.31 in the first run; 0.26 in the others, with 5 and 7 of 60 at 10.3 | 0.23, 0.24, with 1 of 60 at 10.3 in the second | measured |
| D3D11 busy 16.6 ms, signals, D3D12 waits and signals | +0.18 in one run, +10.2 in the other | not run | measured |
| D3D11 busy, then Community Shaders' whole round trip | +10.2 in both | not run | measured |
| D3D11 busy, the hand-over, 0.7 ms more D3D11 work, then D3D11 waits | +0.1 (the copies alone interpolated) | not run | measured |
| The same with 3 ms more | +0.2 | not run | measured |

So the legs themselves are cheap; the 10 ms comes when a queue is left waiting on the other API's signal with nothing else to do.
vkd3d-proton resolves a D3D12 queue's wait on a shared fence on the processor ("Resolve the wait on the CPU rather than submitting it
to the Vulkan queue", `libs/vkd3d/command.c`, `d3d12_command_queue_wait_shared`; sourced), and DXVK's D3D11 wait is a semaphore wait in
its next submission (`dxvk_cmdlist.cpp`; sourced). Where the 10 ms itself comes from wasn't found: the waits involved take no timeout,
though DXVK's and vkd3d-proton's own fence-event threads both poll at 10 ms (sourced), and the driver and Proton's Wine weren't read.

`[RayTracing] iProbeWait` places D3D11's wait: 0 right after the hand-over (Community Shaders' order), 1 at the eye's end before DLSS
(the default), 2 a frame later before the eye's next copy. In the game (batch-2316, level 4):

| iProbeWait | Frame | GPU a frame | D3D11 span, copy to its wait | Kind |
|---|---|---|---|---|
| (level 2, no fence) | 7.33 to 7.37 ms | 5.58 to 5.63 | | measured |
| 0 | 15.66, 22.88 | 12.54, 21.36 | 10.55 (0.45 to 10.81) | measured |
| 1 | 7.48 to 7.55 | 6.17, 6.18 | 1.40 (1.33 to 2.27): the game's own work up to DLSS | measured |
| 2 | 7.46 to 7.55 | 5.97, 6.04 | a frame, by design | measured |

These are the harness's frames, not paced; the timing runs below are.

Paced at 120 Hz with the user's INI and eye (`iEyeWidth` 2624 by `iEyeHeight` 2860; its `sMode=Performance` with `bDynamic` held off
drew the game's whole 2144x2337 targets each eye, the size the probe traced; the game's AO forced on, as the probe runs at its pass and
the user's INI has it off), Diamond City's upper stands and the user's Sanctuary spot, three rounds rotated (batch-2317, runs `rr*`). Each cell is the mean of three runs' windows after the load's; the runs agreed within about 0.1 ms:

| Frame / GPU, ms | Diamond City | Sanctuary | Kind |
|---|---|---|---|
| NGVR's DXVK, probe off | 13.68 / 12.89 | 11.17 / 10.43 | measured |
| the fence round trip each eye (level 3) | +0.41 / +0.40 | +0.41 / +0.42 | measured |
| and the rays (level 4) | +1.47 / +1.54 | +1.46 / +1.46 | measured |
| Proton's own DXVK, probe off | 14.56 / 13.74 | 11.92 / 11.15 | measured |
| the fence round trip each eye | +0.39 / +0.45 | +0.48 / +0.46 | measured |
| and the rays | +1.49 / +1.56 | +1.47 / +1.49 | measured |
| D3D12's timestamps for the rays, each eye, 2144x2337 | 0.52 | 0.48 | measured |
| The game's AO itself (off against on, NGVR's DXVK, one run) | 0.74 / 0.70 | 0.58 / 0.58 | measured |

No window after the load held a stall: the longest span from the copy to the eye's end was 7.5 ms, the game's own work in it. The probe
ran in every run under both DXVKs and never turned itself off.

So under Proton the D3D12 route costs about 0.4 ms a frame before any rays: four extra DXVK submissions (a signal and a wait each eye)
and the hand-over. That is most of what replacing the game's AO (0.6 to 0.7 ms here) would free. One hand-over a frame for both eyes,
after the right eye's AO pass, would halve the submissions (inferred). The rays, two a pixel against 48 boxes at 2144x2337, cost about
1 ms of frame for both eyes; per pixel the same as at the harness's 1307x1307 (measured).

The user's INI has the game's AO off (`[Stereo] bAmbientOcclusion=0`); its pass runs only while wet (`[Stereo] bAoForRain`). For them
ray-traced AO would be an added cost, not a replacement, and needs a hook of its own when the game's AO is off (inferred).

For ray-traced AO this means the result can't be awaited right after the AO pass under Proton: either the game's work between the AO
pass and the composite that reads it covers the rays, or the AO is a frame late and reprojected, which a denoiser's history does anyway
(inferred). On Windows the fences are the operating system's own and Community Shaders' order may be fine; untested.

## The scene and ray-traced AO (16 December, later)

### The scene (`src/RayScene.cpp`, `[RayTracing] iProbe` 6)

The scene is taken from what the game draws: a hook on `BSLightingShaderProperty`'s `GetRenderPasses` (vtable slot 0x2B) notes each
shape the lighting shader draws, for each eye. Every call's shape held the hooked property as its own shader property
(`properties[1]`), which proves the slot at run time (2198 of 2198 shapes at Diamond City, measured).

| One frame's lit shapes (batch-2320) | Diamond City | Sanctuary | Kind |
|---|---|---|---|
| Shapes (two calls each, one an eye) | 2198 | 2288 | measured |
| Plain / mesh LOD / precombined / other | 1116 / 468 / 248 / 366 | 758 / 1103 / 366 / 61 | measured |
| Their triangles, thousands | 530 / 454 / 516 / 896 | 600 / 674 / 576 / 230 | measured |
| With the vertices' CPU copy, buffers settled | all | all | measured |
| Decoded copies inside the shape's own bound | 80 of 86 | 91 of 91 | measured |
| World bound's centre from the model bound's: rotation as columns, as rows | 1480, 1214 of 1586 | 1831, 1594 of 1861 | measured |

"Other" is `BSDynamicTriShape` and `BSSubIndexTriShape`, mostly skinned people.

So the scene is built on the processor from the game's own copies, which DXVK's sharing (2D textures only) would not allow from the GPU:
positions decoded (half or full floats) into a bottom level per mesh, cached by its buffers, at most 96 new meshes or 40,000 triangles a
frame; each eye's top level placed from the shapes' world transforms, the rotation applied as columns (CommonLibF4's `NiTransform`
`operator*` reads it as rows; the bounds say columns). Each mesh LOD shape goes in whole: `GetRenderableTris` gave 0, the first band,
the first two, then all for modes 0 to 3, and cs4 draws mode 3 (measured, examples in the census line).

Precombined (merged-instanced) shapes: each slot of `trianglesPerSlot` triangles is a copy of one mesh, placed by an 80-byte record
(three rotation rows, then position and scale, as cs4's occluder reads them). The records come back from the card through a staging
copy. A shape is built only if every placed vertex lands inside its bound. A sphere can't always tell the two orders apart, so both
are counted: at Diamond City 17 shapes fit only as cs4's order, 1 only the other way, 88 both, 5 neither; at Sanctuary 4, 1, 38, 0
(batch-2325, measured). Level 6 bears the order out too: adding precombined shapes raised the agreement by 8 and 12 points with
"nearer" flat (below).

Left out: skinned shapes, blended ones, tree leaves (`kTreeAnim`) and decals. Alpha-tested shapes go in whole, so fences and grates are
solid to the rays.

Level 6 checks each eye's ray against the game's depth, left eye's surface pixels:

| Diamond City / Sanctuary | Met the game's surface | Something nearer | Nothing there | Kind |
|---|---|---|---|---|
| Rotation as rows, opaque only (rt6) | 38.2 / 54.3% | 2.0 / 16.3% | 59.8 / 29.4% | measured |
| As columns, alpha-tested in (rt6b) | 62.8 / 74.8% | 12.1 / 2.2% | 25.1 / 23.0% | measured |
| And precombined (rt6c) | 71.1 / 86.6% | 12.6 / 2.3% | 16.3 / 11.1% | measured |

The rest is people, leaves, grass (not lit shapes) and the holes in alpha-tested shapes ("nearer" at Diamond City: its stair grates
and fences). The scene held 1271 to 1390 meshes, 0.92 to 1.31 million triangles, 57 to 81 MB of bottom levels (measured).

Since 19 December level 6's picture is the signed error: mid grey on the game's surface, a tenth darker for each 2% nearer, white
where nothing was met. Where the rays meet the picture's surface they agree to 0.04% of the distance (median, the Diamond City porch,
x19x3, measured), so the table's 2% of slack is wide: it can hide an error of a pixel's direction. `[RayTracing] sAskHits` (NGVR-dev.ini)
names the shapes and triangles that 64 AO rays from a pixel meet, as the card and as the CPU have them.

### Ray-traced AO (`[RayTracing] bAmbientOcclusion`, off by default)

1. At the game's AO pass, each eye: the probe's depth copy and hand-over, the eye's top level (shapes wholly past `fAoDistance` plus
   `fAoRadius` left out), then rays at half size: one pixel of each 2x2, its normal from the depth's nearer neighbours, `iAoRays`
   cosine-weighted rays of `fAoRadius` (100 units), each ending at its first hit. The game's own AO doesn't run for that eye.
2. At the composite's hook, D3D11 waits for D3D12; a compute pass smooths the rays over the 3x3 neighbours at a like distance, blends
   in the eye's last result where it reprojects to the same distance (`fAoHistory` 0.9), and writes the game's AO target.
3. The game's target is R8G8B8A8 at half size with the same value in all four channels (measured, the game's own AO dumped); NGVR
   writes it the same way.
4. The effect's switches are forced on each eye while it runs. Where it can't run (no tier 1.1, no composite hook, not 1.11.240) it
   turns itself off and puts the switches back: a scratch build forcing that took the GPU back to the no-AO figure, 12.27 ms against
   12.24 (batch-2324, measured).
5. `[RayTracing] bAoLate`, on by default: the left eye's AO pass only copies its depth. At the right eye's, both eyes' rays go to D3D12
   in one hand-over over one top level around the left eye, and D3D11 doesn't wait for them that frame. The next frame's left pass
   waits for them (long finished by then), and each eye's composite reads them through the history: last frame's rays where this
   point was, smoothed among neighbours that were at a like distance. Two raw textures an eye let the rays write one while the
   composites read the other. A point newly in view has no rays until the next frame and reads open for that frame.
   `[Debug] bAoLeftEyeOnly` turns it off. The steps above describe `bAoLate=0`.
6. The drawn size is the frame's own (`DrawnNow` in `src/Stereo.cpp`): the bound viewport, which isn't whole (1823.02x1987.13 at 0.85),
   else the ratio's share (not needed in any run so far). Until 19 December it read 0, the whole target, so with `[DLSS] bDynamic` on every ray started from the wrong pixel:
   black patches on surfaces facing the player, coming and going with the ratio (the user's Diamond City F10s; x19w6, x19x2). The
   history is read at last frame's size, so a change of ratio keeps it (by the unit test; no still shows the very frame of a change).
7. The history is read between its four texels, not at the nearest: below half a texel a frame the nearest one stuck to the screen,
   and the shade slid over the walls ("swimming"). The rays' directions follow the R2 sequence from a place of each pixel's own.
8. `[RayTracing] fKeepShapesSeconds` (10): a shape that stood still and turned out of view stays in the scene that long, so what's in
   view keeps its shade. One wholly in view and not drawn goes at once.
9. `[RayTracing] bAoLend` (on, NGVR-dev.ini): a pixel whose own past shade isn't found takes its neighbours' past shade, a 5x5 two pixels
   apart, weighted by distance from the eye (a quarter of `fAoRadius`). A blade in the wind was somewhere else last frame, so before it
   had one ray, all dark or all light, and the AO picture was salt and pepper on every plant, another way each frame (measured). That
   this is the "shimmer and swim" the user saw on 20 December, gone with the AO off, is inferred. How much more the finished picture
   changed without it, over 1 and 8 frames, one eye each in the same wind, both ways round (measured):

   | Part | Diamond City (x20c6, c7) | Sanctuary (x20c8, c9) |
   |---|---|---|
   | Bushes | +31%, +39% (shaded shrubs) | +49%, +36% |
   | Grass | +5%, +5%, within the noise | +15%, +18% |
   | Tufts | +11%, +5%, within the noise | not measured |
   | Boards, wall; road, house | 0% | 0% |

   Against no AO at all the shrubs changed 34% more before (x20c2) and 7% more with it (x20c3), the eyes' own difference taken out.
   With the head swaying a degree and the wind stopped, each tile of the picture lined up with itself 1 and 4 frames on, both ways round
   (x20r4, r5, measured): shrubs +30% and +37% without it, tufts +22% and +30%, grass +8% and +9%, the wall +1% and +2%. What's left over
   no AO at all with it: shrubs about +10% and +7% (x20r1, r3), tufts and grass too noisy to say. A 23 degrees a second sway left no trails to see (x20c5). Cost: none measurable, 11.56 and 11.62 ms of GPU a frame with
   it, 11.59 and 11.67 without (x20n1, n2, k1, k2).

10. `[RayTracing] iAoFilterPasses` (2): after the resolve, passes over the AO picture, each a 5x5 twice as wide as the last (1, 2,
    then 4 half pixels apart), weighing a neighbour by its distance from this point's plane (the plane from the nearer depth
    neighbour each way). The history keeps the unfiltered shade, so the filter doesn't feed on itself. The user's F10s of
    21 December (20:42, the prewar house, dark) showed grain on the closet's doors and walls: the 3x3 by distance from the eye
    hardly smoothed a wall seen at a slant, whose neighbours are at unlike distances. In the same place, 6 frames in a row
    (aob0, 2, 3, the head swaying half a degree, measured):

    | Passes | AO grain, wall / door / closet | AO change a frame, whole picture |
    |---|---|---|
    | 0 | 4.6 / 5.1 / 18.0 | 3.7 |
    | 2 | 2.2 / 0.9 / 17.1 | 1.4 |
    | 3 | 1.8 / 0.6 / 16.9 | 0.8 |

    (grain: the RMS of the picture less a 7x7 box blur, in 8-bit steps.) The shade under the closet's shelves and round its boxes
    stays with 2; 3 starts a light halo along the doors' edges. The finished eye can't be compared across these runs: each caught the
    sway at another point. With the head still (aoz0 against aos2, the same view: frame 0 differs by 0.66 of 255), the finished left
    eye's change a frame halved with 2 passes: wall 0.19 to 0.09, door 0.16 to 0.08, closet 0.17 to 0.08; the AO's mean in each place
    the same to 0.4 (measured).

    Cost, the whole frame's GPU time in the test cell (aot, 600 frames a window, runs in turn, measured): the first filter, which
    rebuilt each point from depth in every pass, 10.7 to 11.9 ms (tf0a, tf0b against tf2a, tf2b). It now reads the points the
    resolve writes beside the history (R16G16B16A16, the point less the eye over 64 and the shade): 10.88 (tf0c) against 11.30
    and 11.35 (tf2c, tf2d), about 0.45 ms for 2 passes and both eyes. The same view with the head still (aos3 against aos2):
    grain 2.0 / 0.9 / 16.8 against 2.0 / 1.0 / 16.9, the finished eye's change a frame 0.09 / 0.08 / 0.08 in both.
11. `[RayTracing] bAoSkipsFirstPerson` (on): with `[Stereo] iAoFirstPerson=1`, the depth copy reads the first person as sky, as
    that setting makes it for the game's AO: no rays start from the arms and weapon, and they read open. Without it, a moving arm
    reads last frame's rays where the wall behind it was, and its edges show dark streaks (the 20:42 F10s). `iAoFirstPerson`
    needs `bZPrePass=0`; with the z-prepass (the default, and the user's) there's no depth of the first person alone, so the
    arms stay in, and the log says "the first person in the AO's rays".

The pictures (`eye0-aotarget.bmp` in a dump) show more than the game's AO: contact shading under benches, inside the dome, along the
stair treads (measured). On average darker: the target's mean 0.91 against the game's 0.96 at Diamond City (measured). One bug found on
the way: the drawn height 2337 is odd, so the history was read up to a row off and smeared downward; fixed. A 10-unit radius met
something with 4.7% of rays, along creases and gaps, so the rays rarely shade their own surface (measured, rhr10dc).

The history in motion: `tests/RayProbeTests.cpp`'s `History` carries points seen by an eye turned 12 degrees and stepped against a
direct projection from last frame's eye, and fails with the move's sign flipped or the old row mapping (both tried). In the game, one
run with the fake head turning 10 degrees a second and stepping (batch-2326, rpmvdc): the screen's middle moved a median 3 pixels a
frame, the eye up to 1.1 units; the AO dumped mid-turn shows no trails at full size (measured, one run). A few single frames moved the
middle up to 194 pixels, about 12 degrees, while the player's heading followed the head; their cause isn't found.

With `bAoLate=0` (every figure from here to the next heading; `bAoLate` below), paced at 120 Hz at the user's eye (the game's targets
and the traced size 2144x2337), two rounds rotated (batch-2325; the rounds agreed
within 0.13 ms):

| Frame / GPU a frame, ms | Diamond City | Sanctuary | Kind |
|---|---|---|---|
| The user's INI, no AO | 12.99 / 12.25 | 10.63 / 9.86 | measured |
| The game's AO | +0.72 / +0.66 | +0.56 / +0.59 | measured |
| Traced, 1 ray a pixel (the default) | +1.84 / +1.83 | +1.54 / +1.51 | measured |
| The repo INI (DLSS off), the game's AO on | 12.12 / 9.15 | 8.96 / 6.92 | measured |
| Traced in its place | +1.06 / +1.06 | +1.00 / +0.97 | measured |
| qasmoke, an interior, the user's INI: traced against none, GPU only (the frame sat at the 120 Hz pace) | +1.09 | | measured |
| D3D12's stamps an eye: the top level, the rays | 0.15, 0.40 | 0.13, 0.33 | measured |

One run each (batch-2322), the user's INI against no AO: 2 rays +2.56 / +2.15 ms of GPU; 1 ray with no reach +2.03 / +1.83
(measured). Past the first 1200 AO calls the longest span from the depth copy to D3D11's wait before the composite was 7.4 ms (one
frame), mostly 1.0 to 2.4 ms with the game's own work in it (measured, every traced run of batch-2325). Inside the first 1200, which
hold the cell's first frames, single frames waited 45 to 89 ms; whether the game's first frames there take as long without the AO
isn't checked.

With the repo INI 35% of the rays met something at Diamond City against 20% with the user's (18% against 9% at Sanctuary): its camera
sits lower (`[Camera] fHeightOffset` 0 against 0.85), so the stair and its rails fill more of the view (measured: the extra hits sit
in the picture's lower half).

So at 72 Hz (13.89 ms) the user's INI with traced AO and `bAoLate=0` fits at Sanctuary (12.17 ms) but not at Diamond City (14.83 ms)
(measured, the harness). Traced in place of the game's AO it costs about 1 ms more with `bAoLate=0`.

Each ray a pixel costs about 0.6 to 0.7 ms of GPU a frame, and about 1.0 to 1.1 ms is there before any ray (extrapolated from one and two
rays, inferred); the interior, with 0.16 ms of rays, still cost 1.09. The reach cut 0.2 to 0.3 ms (measured). The fixed part is the
fence's round trips (about 0.4 ms, the probe's level 3), a top-level build each eye, the smoothing pass, and whatever of the game's
AO runs outside the pass NGVR replaces, such as the composite's own reading of it (inferred).

Where the fixed part goes (batch-2327, scratch builds, GPU a frame in ms; Diamond City two rounds rotated, Sanctuary one, as the user
needed the GPU before the second):

| What runs | Diamond City | Sanctuary | Kind |
|---|---|---|---|
| No AO | 12.23 | 9.85 | measured |
| The effect's switches forced, the target cleared, nothing traced | +0.04 | +0.06 | measured |
| As that, with the depth copies, hand-overs and smoothing, no scene or rays | +0.67 | +0.69 | measured |
| The whole AO | +1.81 | +1.57 | measured |

So the forced switches cost almost nothing, and the hand-overs with their copies and smoothing were the largest fixed part.

### One hand-over a frame (`[RayTracing] bAoLate`)

Paced at 120 Hz at the user's eye, the user's INI, two rounds rotated (batch-2329, NGVR-rp13; the rounds agreed within 0.11 ms):

| Frame / GPU a frame, ms | Diamond City | Sanctuary | Kind |
|---|---|---|---|
| No AO | 12.94 / 12.21 | 10.60 / 9.84 | measured |
| Traced, each eye in its own pass (`bAoLate=0`) | +1.88 / +1.86 | +1.59 / +1.57 | measured |
| Traced, one hand-over a frame (`bAoLate=1`) | +1.05 / +0.62 | +0.95 / +0.70 | measured |

1. It saves 0.83 ms of frame at Diamond City and 0.64 at Sanctuary (measured). Diamond City now sits at 13.99 ms, 0.10 over 72 Hz's
   13.89; Sanctuary at 11.55 fits.
2. Judge it by the frame, not the GPU figure: with `bAoLate` the D3D12 work runs beside D3D11's rather than inside its wait, and NGVR's
   GPU figure times D3D11 only, so it leaves part of the rays out (inferred from the frame saving 0.83 where the GPU figure fell 1.24).
3. What changed in the log: one top-level build a frame (0.155 ms) in place of two; the rays 0.40 ms an eye as before; D3D11's span
   from the depth copy 0.08 and 0.14 ms an eye against 2.3 and 1.7 (measured, Diamond City, lrltdc1 and lraldc1).
4. Pictures: the late target differs from the same-frame one by as much as two same-frame runs differ from each other, both eyes, both
   places (mean difference 0.032 to 0.035 against 0.031 to 0.034 at Diamond City, 0.017 to 0.018 against 0.017 at Sanctuary; measured).
   In the turn and step of batch-2326 dumped mid-turn (lrmvlt), no trails; the screen's middle moved a median 3.1 pixels a frame, the
   same as before (measured, one run).
5. Motion: a band at the leading edge reads fully open while turning with `bAoLate=1`, none with `bAoLate=0` (measured): 10 to 15
   pixels wide at half size at 10 degrees a second with a step (lrmvlt, lumvlt439), 86 and 99 at 90 degrees a second (lsftlt,
   batch-2330). Dumped 2 frames after the 10 degree turn stopped (lumvlt4403, batch-2332), and 6, 15 and 44 frames after, there is no
   band (measured), so a point newly in view reads open for at most about 2 frames, as the frame-late design implies. The band is
   wider than the screen's middle moves (3 pixels a frame at full size) because a turn moves the edges several times faster and the
   step adds parallax (inferred). The harness's turn also jumps now and then (up to 206 full-size pixels in one frame).
6. The repo INI (DLSS off) at Diamond City, two rounds rotated (batch-2330): the game's AO 12.11 ms of frame; traced in its place
   +1.07 with `bAoLate=0`, +1.09 with `bAoLate=1` (measured; the `bAoLate=1` rounds differ by 0.11). There the frame isn't bound by
   the card (9.2 ms of GPU against 12.1 of frame), and `bAoLate` moves the left eye's rays to the end of the frame, so the saving
   doesn't show: the left eye's render took 0.20 ms less, the right's 0.10 more and the wait for the pose 0.23 more (measured, one
   round each).
7. Bug found on the way: the AO rays started at the eye, not at the eye's offset from the scene's origin. That offset was always 0
   before; with the scene around the left eye, the right eye's near railings read black (batch-2328, lqltdc1). Fixed. batch-2328's
   timings, taken with the bug, agree with batch-2329's within 0.06 ms.

Levers not built yet (inferred):

1. Rays at a quarter of the half-size pixels, the history filling in.
2. Alpha-tested holes and people, which the scene doesn't have yet.

## Against the frame

| Item, both eyes unless said | GPU ms | Kind |
|---|---|---|
| Frame, Diamond City upper stands and Sanctuary (render thread plus the GPU's tail; DLSS Performance, foveation on, docs/VULKAN.md), with the game's AO on | 13.7 and 11.2 | measured |
| The same as the user's INI runs now, AO off in dry weather (since 36d8754; rqN0dc1, rqN0sa1) | 12.9 and 10.6 | measured, one run each |
| Of it, the GPU's | 12.9 and 10.5 | measured |
| The 72 Hz frame | 13.9 | arithmetic |
| The sun's three 2048x2048 cascades | 1.33; mostly render-thread time: two cascades took the left eye's lights from 1.27 to 0.80 ms of it | measured |
| The game's AO pass with the six keys | 1.18; turning it off saves 0.74 and 0.58 ms of frame (16 December, above) | measured |
| The two DLSS evaluates | 1.79 each | measured |
| A sun ray a pixel at 1430x1559, from the probe | 0.52 to 0.77 | inferred for the game |
| An AO ray a pixel at 1430x1559, from the probe, before denoising | 0.56 to 0.78; 2.4 in the denser layout | inferred for the game |
| Top-level rebuild, once a frame for both eyes | 0.1 to 0.36 | measured, synthetic |
| The depth copy and a fence round trip each eye, waiting at the eye's end | about 0.4 of frame | measured in the game, above |
| The denoiser | not measured | |

So with 0.2 ms spare at Diamond City with the AO on, or about 1 ms with it off as the user now plays, a ray pass has to pay for itself.
The probe's hand-over and rays alone, two a pixel against 48 boxes at 2144x2337, cost about 1.5 ms of frame (measured): twice what the
game's AO frees (0.74 ms at Diamond City), and more than the 1 ms spare with it off. Ray-traced AO at that size would cost more still
against real geometry, before a denoiser, so at 72 Hz it fits at Diamond City only at a smaller size, such as half each side, a
quarter of the rays (inferred). Ray-traced sun shadows would cost about what the cascades cost on the GPU, but the cascades can only go once
every shadow caster is in the acceleration structures; until then the rays are extra. They would end the cascade steps and free
render-thread time, which shows only on a slower processor, since the user's frame waits for the GPU (inferred). Global illumination
(two bounces and a shadow ray each, as Skyrim CS does) would be several times that.

## The scene: what Fallout 4 makes hard

1. **Precombined meshes.** Most of a settlement or city block is merged meshes. FO4-Remix's notes list their transforms as wrong and
   open (2026-07-03) (sourced). cs4's `OccluderBatch` already finds and draws them, including the merged-instanced path, reading the
   game's own vertex buffers on the GPU through raw views (sourced, `OccluderBatch.cpp` ~108 and 453-465).
2. **Skinned actors.** Skyrim CS reads the game's bone matrices on the CPU, skins in a D3D12 compute pass and refits the
   bottom-level structure (sourced). CommonLibF4's `BSSkin::Instance` shows no bone-matrix field (one source, the header), so that needs
   finding. cs4 skips skinned meshes (sourced, `OccluderPasses.cpp:35-37`).
3. **CPU copies of vertices.** Skyrim CS builds from the copies the game keeps; CommonLibF4's vertex data carries an `invalidCpuData`
   flag (one source), so in Fallout 4 the copy may be gone, which leaves cs4's GPU read (inferred). In the game every lit shape at
   Diamond City and Sanctuary had its copy, and the decoded copies sat inside their bounds (measured, above).
4. **Foliage and fences.** An any-hit shader per alpha-tested surface needs the game's textures. Skyrim CS gets them by adding the
   shared flag to every texture the game loads, in a hook on `CreateTexture2D` (sourced).
5. **NGVR's own hands, gun and body.** NGVR places them itself, so they'd be instances NGVR adds every frame (inferred).
6. **Left out by Skyrim CS:** terrain (code there, hooks commented out), grass, particles, water, distant LOD (sourced).
7. **Build budget.** At the probe's 57 million triangles a second, a scene of 5 million triangles takes about 90 ms once, so bottom
   levels must be built when cells load, spread over frames and cached by mesh; only the top level each frame (inferred). At about
   59 bytes a triangle, 5 million triangles is about 300 MB of the card's 16 GB (inferred).

## Two eyes

- One top-level structure serves both eyes, since it's world space; each eye needs its own rays, denoiser history and, with DLSS-RR,
  its own viewport. NGVR already keeps per-eye DLSS viewports (sourced, NGVR).
- Culling has to cover both eyes' views, not one camera.
- Ray-VR studied ray tracing for a stereo headset in NVIDIA's Falcor (sourced, not read in depth here).
- Skyrim CS assumes one camera throughout: one camera block, one output set, one history, and `SupportsVR` returns false (sourced,
  `Raytracing.h:170`). cs4's once-a-frame latches would hand the right eye the left eye's results (sourced; the consequence inferred).
- Skyrim CS's render thread waits on the D3D12 fence twice a frame (sourced, `Raytracing.cpp:3462-3463` and `3723-3724`). cs4
  orders the two devices on the GPU only, with no CPU wait (sourced, `DX12SwapChain.cpp:1474-1476` and `1551-1554`); NGVR should do
  the same (inferred).

## What Community Shaders teaches

### Skyrim Community Shaders, PR 1658 (branch head 4fba262a, 2026-02-19)

- Its own D3D12 device, made in CS's D3D11 device hook. Game textures cross by legacy shared handles, albedo by an NT handle; depth,
  normals, motion and colour are copied into shared textures first.
- Ray-tracing pipelines with a shader table, compiled at run time by DXC.
- Scene capture: a detour on the game's attach-model call plus a scene-graph walk; skinning on the GPU; alpha test in any-hit; the
  top level rebuilt every frame.
- Lights: the sun, and point lights chosen by RIS; missed rays sample the game's cubemap.
- Modes: global illumination (one sample, two bounces, SHaRC cache), path tracing, and ray-traced sun shadows that replace the
  shadow mask.
- Denoisers: DLSS-RR and SVGF are wired; NRD is a stub.
- 11,941 lines of C++ and 9,969 of HLSL. Licence GPL-3.0 with a modding exception, but seven shader files carry NVIDIA's proprietary
  header and can't be taken: `SharcResolveCS.hlsl`, `Fresnel.hlsli`, `SubsurfaceShading.hlsli`, `TexLODHelpers.hlsli`,
  `SHaRC/SharcTypes.h`, `SharcCommon.h`, `HashGridCommon.h` (sourced). The D3D12 plumbing that names no game type (the allocator,
  buffers, heap manager, pipeline builder, shader table, DXC wrapper) could be ported with its notices (sourced, inferred fit).

### Community Shaders for Fallout 4 (cs4, read at 60f59c9; upstream at cc31b08b on 2026-12-12 still has no ray tracing)

- **The bridge.** A D3D12 fence made shared and opened in D3D11; D3D11 signals, D3D12 waits, runs, signals, D3D11 waits, all on the
  GPU (sourced). It exists only for its swap-chain replacement.
- **Where each term lives** in its replacement deferred shaders: the sun's `shadow` value in `DFLight.hlsl` (~2406-2416), AO as the
  composite's texture t9 (`DFComposite.hlsl:890-905`), its screen-space GI's inputs t26-29 and t38, reflections at
  `DFComposite.hlsl:452` and `883` (sourced).
- **Skylighting.** Reuses the game's rain-occlusion render (512x512, orthographic) to fill a 256x256x128 probe volume of sky
  visibility (about 112 MiB). It doesn't depend on the view, so once a frame serves both eyes (sourced; cost not measured, estimated
  0.4 to 0.8 ms). Not ray tracing, but most of the sky-occlusion look for a fraction of the price.
- **Licence.** GPL-3.0-or-later with exceptions, except 17 shaders that are GPL-3.0-only, among them `DFLight.hlsl`,
  `DFComposite.hlsl` and `OccluderBatchVS.hlsl` (sourced). Porting those would make NGVR's builds GPL-3.0-only.

### FO4-Remix (Kim2091, 5ecad6a, no licence: ideas only)

An F4SE plugin that pulls the loaded scene's geometry, textures and lights out of the game and hands them to RTX Remix's C API, which
path-traces them in a separate window (sourced). RTX Remix's own capture needs a Direct3D 8 or 9 fixed-function game, which Fallout 4
isn't (sourced). Its notes are a useful list of what breaks in Fallout 4: precombined transforms, skinning, face morphs.

## Where NGVR would put the result

- **AO** can go into the AO target the game's composite already reads, with no shader changes (inferred from cs4's t9 reading).
- **Sun shadows** need the light shader's shadow term. Without cs4's GPL-3.0-only shaders, NGVR's own shader patching (the
  bytecode patch behind `[Stereo] fNormalAwayLimit`, 469 shaders) could make the game's directional-light shaders read a ray-traced
  shadow texture (inferred).
- **GI and reflections** need the composite's ambient and reflection inputs, the same way.

## A first step, if wanted

1. An in-game probe: NGVR makes the D3D12 device, shares the depth target, traces a handful of boxes, and times the copy and the
   fence with Streamline running, under Proton's DXVK and NGVR's. **Built 16 December** (below).
2. Static and precombined geometry into bottom-level structures at cell load, with a debug view. **Built 16 December** from what the
   game draws each frame, not at cell load: `iProbe` 6 (above).
3. Ray-traced AO in place of the game's, into its AO target; sun shadows through the shader patch only once casters are complete.
   **AO built 16 December**: `[RayTracing] bAmbientOcclusion` (above).
4. A denoiser: SVGF (portable, any vendor) or DLSS-RR (NVIDIA only; whether Streamline offers it on D3D11 isn't checked). For AO, a
   small filter of NGVR's own with a history per eye, **built with step 3**.

## The user's calls (answered 16 December)

1. Route A (Vulkan in NGVR's DXVK) or route B (D3D12 beside D3D11)? **Route B.**
2. Is an NVIDIA-only denoiser acceptable? **Start with NVIDIA, but keep the option open.**
3. Which effect first? **Asked for a recommendation: ray-traced AO, in place of the game's (below).**
4. Are GPL-3.0 ports acceptable? **Yes, with attribution.** Builds that take any of cs4's 17 GPL-3.0-only shaders become
   GPL-3.0-only. Skyrim CS's seven files under NVIDIA's proprietary header stay out.

### Why AO first

Three things from this study decide it: Diamond City has 0.2 ms to spare, so the effect must replace a cost; the captured scene will be
incomplete for a long time; and the result should land without changing the game's shaders.

Changed 16 December, after this was written: the user's INI runs with the game's AO off in dry weather (36d8754), so for them
ray-traced AO replaces nothing and adds its whole cost; Diamond City then has about 1 ms to spare, not 0.2 (measured, one run). The
first point no longer favours AO for this INI; the other two still do. And the probe's hand-over and rays alone, 1.5 ms of frame at
the full eye, are twice what the game's AO frees where it is on (measured). Which effect comes first is the user's call again.

| | Replaces a cost now | Right with an incomplete scene | No game-shader change | Kind |
|---|---|---|---|---|
| Ray-traced AO | Only where the game's AO is on (0.6 to 0.7 ms of frame); the user's INI has it off in dry weather | Mostly: its rays are short, so only nearby geometry counts; actors could keep the game's screen-space term until they're captured | Yes, it writes the AO target the composite reads | inferred |
| Ray-traced sun shadows | Only once every caster out to the shadow distance, actors included, is captured | No: a missing caster is a missing shadow | No, it needs the shader patch | inferred |
| cs4's Skylighting | No, it adds 0.4 to 0.8 ms (estimated) | Yes, it draws the game's own geometry | No, the ambient term in the light shaders changes | inferred |

AO also suits two eyes: screen-space AO only knows what each eye sees, so the eyes can disagree near the edges, and NGVR's AO reads the
other eye's last AO (sourced, NGVR). Ray-traced AO comes from the same world for both (inferred).

On the denoiser: DLSS Ray Reconstruction is an upscaler that denoises, taking the place of NGVR's DLSS upscale; it denoises the lit
image, not an AO texture on its own (sourced: Streamline's `sl_dlss_d.h` options give the final output size and sharpening, as the
upscaler's do). So AO needs a small filter of its own, with a history per eye, and the NVIDIA denoiser comes in with GI or
reflections (inferred). Whether Streamline offers Ray Reconstruction on D3D11 is still unchecked.

## Not tested

- Windows (neither the probe, the fence order nor the traced AO), DLSS-RR on D3D11, alpha-tested rays (any-hit with the game's
  textures), people in the scene, the headset since the size fix of 19 December, a weapon drawn, and for the traced AO: its cost with `[DLSS] bDynamic` on (every timing run had it
  off), menus, the Pip-Boy and VATS (an
  eye that ends without the composite turns the AO off for the session), wet weather, the scope's render, `bAoLeftEyeOnly`, and
  motion past the turning runs. For `bAoLate`: turning it on or off mid-session, the AO target resized mid-session, and a frame with a
  left AO pass but no right one.
- Where Proton's 10 ms comes from: neither DXVK's nor vkd3d-proton's source read so far explains it.
- Whether the camera's +0xD0 matrix is exactly the one the depth was drawn with: the boxes sit right in the pictures, behind nearer
  grass, but no pixel was checked against the game's own projection.

## Sources

- Microsoft's DirectX Raytracing spec, "raytracing support in D3D12": https://microsoft.github.io/DirectX-Specs/d3d/Raytracing.html
- Skyrim Community Shaders, the ray-tracing issue: https://github.com/community-shaders/skyrim-community-shaders/issues/1657
- The PR 1658 test build: https://newreleases.io/project/github/community-shaders/skyrim-community-shaders/release/v1.4.6-pr1658
- FO4-Remix: https://github.com/Kim2091/FO4-Remix
- RTX Remix's compatibility rules: https://docs.omniverse.nvidia.com/kit/docs/rtx_remix/latest/docs/introduction/intro-compatibility.html
- DXVK 2.2 adds D3D11On12: https://Phoronix.com/news/DXVK-2.2-Released
- Ray-VR, ray tracing for VR in Falcor (2020): https://ar5iv.labs.arxiv.org/html/2006.11348
- NVIDIA Streamline: https://developer.nvidia.com/rtx/streamline
- DLSS Ray Reconstruction: https://deepwiki.com/NVIDIA/DLSS/3-dlss-ray-reconstruction
- Integrating DLSS 4 through Streamline: https://developer.nvidia.com/blog/how-to-integrate-nvidia-dlss-4-into-your-game-with-nvidia-streamline
- vkd3d-proton, read at 91320c7 (2026-12-07) for its shared-fence wait: https://github.com/HansKristian-Work/vkd3d-proton
- Local checkouts (not in the repo): `refs/scs` (pr1658), `refs/cs4`, `refs/fo4remix`; DXVK at `~/dxvk-ngvr/src` (a78a467c)
