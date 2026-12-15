# Vulkan and NGVR's performance

Written 2026-12-15 for the user's question: "look at if and how Vulkan can be used to further optimise performance". "Measured" means
an NGVR run, "sourced" a link below or DXVK's code, "inferred" neither. The installed DXVK is the one that was there. Two things changed: descriptor
heaps are off in the game's `dxvk.conf`, at the user's yes, and DXVK's shader cache was partly emptied (see DXVK 3.2.1).

## The short answer

- The game already runs on Vulkan: Proton's DXVK turns its Direct3D 11 into it. NGVR's own patched DXVK already takes one thing from
  Vulkan that D3D11 doesn't offer, a shading-rate image. It's worth 0.9 ms a frame at Diamond City and 0.7 at Sanctuary (measured).
- At the user's settings the graphics card limits the frame, so only what saves GPU time makes it shorter. That rules out most of what
  Vulkan is known for (cheap draw calls, recording on many threads).
- A newer DXVK (3.2.1) with NGVR's patches is level: 0.05 to 0.1 ms quicker (measured), about what turning descriptor heaps off gives the
  installed build (0.06). DXVK 3.2.1 turned them off on RTX 50 cards because they hang the GPU in some games. The installed build had
  them on; since 15 December a line in `dxvk.conf` has them off there too.
- An older DXVK, 2.7.1, ran another game at 74% GPU load against 99% with 3.1.1, on an RTX 5060 with the same driver (sourced). Here it's
  0.07 ms slower than the installed build (measured), so there's nothing in it for this game.
- The two real engineering projects are DLSS on a second GPU queue and both eyes recorded at once inside DXVK. Neither is a quick win.

## What was timed

Fake headset paced at 120 Hz, the user's INI and eye (2144x2337), DLSS Performance held still (`[DLSS] bDynamic=0`), three runs each in
rotated order (batches 2296 and 2297; two each in 2298). Frame in ms, the median of each run's windows after the first two.

| DXVK | Foveation | Diamond City, upper stands | Sanctuary | Kind |
|---|---|---|---|---|
| Installed (3.1.1-97, NGVR's patches), batch 2296 | on | 13.72, 13.71, 13.70 | 11.18, 11.26, 11.24 | measured |
| The same, batch 2297 | on | 13.71, 13.68, 13.69 | 11.23, 11.25, 11.25 | measured |
| 3.2.1 with NGVR's patches, pipeline libraries off | on | 13.61, 13.67, 13.64 | 11.12, 11.17, 11.14 | measured |
| 3.2.1 with NGVR's patches, pipeline libraries on | on | 13.78, 13.74, 13.79 | 11.29, 11.31, 11.29 | measured |
| Installed | off | 14.59, 14.59, 14.54 | 11.96, 11.93, 11.94 | measured |
| Installed, descriptor heaps off | off | 14.54, 14.47, 14.50 | 11.89, 11.89, 11.88 | measured |
| Proton's own (3.1.1-240) | off | 14.62, 14.62, 14.60 | 11.95, 11.99, 11.99 | measured |
| Installed, heaps off in `dxvk.conf`, batch 2298 | off | 14.46, 14.46 | 11.88, 11.88 | measured |
| 2.7.1, the official release, batch 2298 | off | 14.54, 14.53 | 11.95, 11.95 | measured |

Where the installed build's frame goes, foveation on, in ms:

| | Diamond City | Sanctuary | Kind |
|---|---|---|---|
| GPU | 12.9 | 10.5 | measured |
| of it, the two DLSS evaluates | 3.59 | 3.58 | measured |
| of it, the two eyes' worlds | 4.9 and 3.5 | 3.4 and 2.5 | measured |
| Render thread, the two eyes' worlds | 5.8 and 2.6 | 2.8 and 2.0 | measured |
| Render thread waiting for the pose and the GPU | 3.9 | 5.2 | measured |

So the render thread has 4 to 5 ms to spare, and DLSS is 28 to 34% of the GPU's time.

## What Vulkan could still give, best first

| Idea | What it would give | Effort | Kind |
|---|---|---|---|
| DXVK 3.2.1 under NGVR's patches | 0.05 to 0.1 ms, heaps off on RTX 50, 190 later changes | Built and timed | measured |
| DLSS on the card's compute queue, the left eye's beside the right eye's world | At most the left eye's 1.8 ms, in practice a part of it. The right eye's has nothing of its own frame to overlap. | High: DXVK has no compute queue, and the left eye's later passes have to wait for the result | inferred |
| Both eyes' G-buffers recorded at once inside DXVK | Render thread 0.45 ms at Sanctuary, 1.1 at Diamond City, as `bSinglePass` measured, without its 1.1 ms of extra GPU. Nothing on the user's frame while the GPU limits it; it's for slower processors. | High, see below | render thread measured with `bSinglePass`; the rest inferred |
| Pipeline libraries on with foveation | Fewer stalls when a shader is first met, but 0.14 ms more GPU every frame | Built | frame measured, stalls only suggested |

## Found on the way: ambient occlusion stays on

Not Vulkan, and larger than any change of DXVK tried here. `[Stereo] bAoForRain=1` keeps ambient occlusion on whenever reflections are off,
since with both off rain turns wet surfaces white. It does so in dry weather too, so the user's `bAmbientOcclusion=0` has no effect. Frame
in ms, the installed DXVK, two runs each (batch 2299):

| | Diamond City | Sanctuary | Kind |
|---|---|---|---|
| As the user has it | 13.61, 13.63 | 11.21, 11.18 | measured |
| `bAoForRain=0` | 12.96, 13.00 | 10.57, 10.60 | measured |

So 0.6 ms a frame, all of it GPU. Built since (`src/WetAo.cpp`, HANDOFF "15 December: AO off in dry weather"): the AO is off in dry weather,
and while anything is wet the game's wet shading gets a blank AO picture, so rain draws right with no AO run. Dry Diamond City 12.93 and 13.00
against 13.64 with AO on, Sanctuary 10.62 against 11.13, Sanctuary in rain 10.83 against 11.24 (batch 2304, measured).

## DLSS on part of the eye

Not a Vulkan idea either: DLSS for the middle of each eye only, with something cheaper outside. DLSS's time follows
its output size, so half the area would save up to about 1.6 ms (inferred). The seam would need hiding.

## DXVK 3.2.1

Built from the v3.2.1 tag with both of NGVR's patches, in a folder of its own. Two places needed moving by hand. The shading-rate state
is now in the pipeline libraries too, so foveation no longer needs them off. `ratecheck.py` on the eyes' stills, the share of pixel pairs
that match inside a 2x2 block against across blocks, in the outer part of the left eye:

| Run | Inside | Across | Foveated | Kind |
|---|---|---|---|---|
| vnpL1, libraries on, foveation on | 51.4% | 27.3% | yes | measured |
| vnpV1, libraries off, foveation on | 47.5% | 23.5% | yes | measured |
| vnpL0, libraries on, foveation off | 29.7% | 29.7% | no | measured |

**Descriptor heaps.** The installed build logged "Binding model: Descriptor heap", and "Descriptor buffer" since the line went in (foveation
still attaches). DXVK 3.2.1 turned them off on RTX 50 cards (6e41ebf3).
The reports are GPU hangs on RTX 5060, 5060 Ti and 5070 cards, on drivers 615.78 to 620.85, in some games and not others; in one, only
with a mod that adds compute passes of its own (sourced). `dxvk.enableDescriptorHeap = False` in `dxvk.conf` does the same for the
installed build and costs nothing: 0.06 ms quicker, with foveation off in both (measured). So it accounts for most of what 3.2.1 gains (inferred).

This machine's kernel log, every boot since 18 November (read 15 December):

| When | What | Kind |
|---|---|---|
| 27 November 23:48:00, 1 December 18:44:46 | Xid 31 from Fallout4.exe, a write fault (HUBCLIENT_FE). Both in the second NGVR ended the game's process on a quit (`[Game] bQuickExit`). The reported hangs are read faults (GPCCLIENT_GCC) in mid-game, so these look like GPU work cut off by the exit. | the faults measured; the cause inferred |
| 7 December 19:05 to 22:16 (four), 8 December 11:59 | Xid 109, a timeout, from a process called "main": not the game, and no test was running. Which program it was isn't known. | measured |

So the game hasn't had the reported hang here, as far as the log shows.

**The shader cache.** DXVK throws its cache away when another version opens it. The runs on Proton's own DXVK emptied the one in the game's
prefix: it held 2,944 shaders before. The 2,368 the game meets in the test scenes were put back by the later runs; up to 576 get
translated again when next met. Tests now give another DXVK a folder of its own (`DXVK_SHADER_CACHE_PATH`).

**Pipeline libraries.** With them off, DXVK compiles a whole pipeline when a draw first needs it. The view was turned 45 degrees every two
seconds from 16 s after the load, and game steps over 24 ms counted:

| Run | First slow step at the load's end | Slow steps while turning | Kind |
|---|---|---|---|
| Off: vncV1, vncV2, vnwV1 | 166, 166, 166 ms | 4 (26 to 59 ms), 0, 2 (25 ms) | measured |
| On: vncL1, vncL2, vnwL1 | 67, 68, 67 ms | 0, 0, 0 | measured |

Three runs each, and the driver's own cache kept almost nothing in the folder it was given, so what was already compiled
isn't known. It's a hint. It costs 0.1 to 0.15 ms of GPU in every frame.

## Both eyes at once inside DXVK

`[Stereo] bSinglePass` (SINGLE-PASS.md) draws both eyes' G-buffers side by side from D3D11. It costs the GPU 1.1 ms at the user's eye: two
copies of about 0.4 ms each, and no foveation. Inside DXVK both could go:

- While the left eye's G-buffer is recorded, DXVK records each draw into a second command buffer too, with the right eye's targets and its
  camera block in place of buffer 12. DXVK can already record a render pass into a secondary command buffer, which it does on tiling GPUs
  (`GpRenderPassSecondaryCmd`).
- At the right eye's stage, the recorded commands run, and the results become the game's targets by swapping their storage. DXVK does
  that without a copy for its swap chain (`invalidateImage`).
- Each eye has its own pass of its own size, so the shading-rate image works as it does now.

What makes it hard: the second set of targets must live and die with the game's, barriers and layouts must be right for both, and NGVR
has to hand over the right eye's camera block at each upload. `bSinglePass` also has an open fault (a white bar by a fluorescent tube in
the right eye) that would come along. Multiview and layered targets would draw both eyes with one command, but every world shader would
then have to pick its eye's camera.

## What won't help

| Idea | Why | Kind |
|---|---|---|
| Handing the eyes to SteamVR as Vulkan images | Proton already does, with no copy | sourced (Proton's `vrclient`) |
| NGVR's own passes written in Vulkan | Sharpening as compute gave nothing | measured earlier |
| A thread of its own for the game's draw calls (`iSubmitThread`) | 0.4 ms slower | measured earlier |
| DXVK's older binding model and relaxed barriers | Nothing | measured earlier |
| Device-generated commands, multi-threaded recording | They save the processor's time, which isn't the limit, and the game still makes every call through D3D11 | inferred |
| DXVK 2.7.1 | 0.07 ms slower | measured |
| DLSS Frame Generation | Made frames add delay, and the headset's runtime already fills late ones | inferred |

## Not tested

- Any of this in the headset.
- The new build with Vulkan's validation layers, or on another driver or card.

## Sources

- DXVK 3.2.1 release news: https://phoronix.com/news/DXVK-3.2.1
- DXVK issue 6067, GPU hangs with descriptor heaps on RTX 50 cards: https://github.com/doitsujin/dxvk/issues/6067
- DXVK issue 5987, the GPU load with 2.7.1 against 3.1.1: https://github.com/doitsujin/dxvk/issues/5987
- The same on NVIDIA's forum: https://forums.developer.nvidia.com/t/rtx-5060-blackwell-25-higher-gpu-load-with-dxvk-3-x-not-reproducible-on-ada-enigma-of-fear-615-78-08/386123
- NVIDIA on compute and graphics queues side by side: https://developer.nvidia.com/blog/advanced-api-performance-async-compute-and-overlap
- Arm on multiview, whose gain is the processor's: https://developer.arm.com/community/arm-community-blogs/b/mobile-graphics-and-gaming-blog/posts/optimizing-virtual-reality-understanding-multiview
- DXVK's code at v3.2.1: https://github.com/doitsujin/dxvk
