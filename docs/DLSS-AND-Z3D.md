# DLSS, Z3D and a Vulkan renderer: does the advice hold up?

Written 2026-11-05, in answer to this advice:

> Use Z3D, then use DXVK and build a Vulkan renderer, feeding in motion vectors to generate the second eye.
> Then DLSS is simple as just building the binaries and feeding in motion vectors, which FO4 comes with by
> default cause of its native TAA.
> I shake both of the eye copies together to create motion vectors, which hides that shimmering.

## Short answer

Three separate ideas are bundled here, and they need separating.

1. **DLSS does not need Vulkan.** NVIDIA's SDK has a D3D11 API and supports VR with one instance per eye (guide
   section 3.17). FO4's motion vectors are real and usable. This part of the advice is right, and wishlist item 1
   stands, on D3D11.
2. **On this GPU DLSS is not the big performance win.** Most of the frame is not tied to pixel count. On a 5060 Ti
   the cost of running DLSS on two eyes is about what the lower resolution saves. Its value here is image quality.
3. **Skipping the second eye is the big performance win, but it is Z3D that delivers it, not DLSS.** The price is
   false depth and holes, and they are worst on hands, guns and the body. Those are must-haves 3, 4 and 8.

So the "massive performance help" is real for Z3D and mostly not real for DLSS.

## What was measured

Boston Common on the real headset, Quest 2 through ALVR, 72 Hz, 13.9 ms budget, eye 2624x2860. GPU figures are
SteamVR's per-frame timing. Runs are logged in `shots/dumps/perf-*/NGVR.log`.

| Config | GPU ms | World L + R CPU ms |
|---|---|---|
| Stereo, 100% | 13.87 (flat, looks saturated) | 4.27 + 5.19 |
| Stereo, 67% per axis | 10.05 | 4.17 + 3.43 |
| Stereo, 50% per axis | 9.30 | 4.17 + 3.45 |
| One eye, 100%, TAA on | 10.20 | not applicable |
| One eye, 67%, TAA on | 7.04 | not applicable |

A straight line through the stereo runs gives about 8.4 ms fixed plus 3.8 ms times the pixel fraction. That is
about 12.1 ms at full size, which matches an earlier unpaced run at 12.2 ms. It is a fit to three points in one
scene, so treat it as a guide. The one-eye runs had TAA on, so they overstate the cost of one eye.

The result that matters: **dropping resolution saves about 2.1 ms at 67% and about 2.8 ms at 50%.** Most of the
frame does not shrink with pixel count.

## What DLSS would cost

From NVIDIA's DLSS Programming Guide (31 March 2026), Performance mode at 4K output, ms per evaluation. The table
has no 5060 rows, so the 5060 Ti has to be read off its neighbours.

| GPU | Preset E/F | Preset J/K | Preset L | Preset M |
|---|---|---|---|---|
| RTX 3070 | 1.40 | 3.17 | 8.30 | 6.56 |
| RTX 4070 Ti | 1.02 | 1.97 | 3.18 | 2.74 |
| RTX 5070 | 0.93 | 2.11 | 3.87 | 2.98 |
| RTX 5080 | 0.62 | 1.31 | 2.24 | 1.74 |

An eye is 7.5 MP, about 0.9 of 4K. My estimate for two eyes on a 5060 Ti is at least 1.7 ms on E/F and about
3.8 ms on J/K, and more on L or M.

| | Saves | Costs | Net |
|---|---|---|---|
| 67% render with DLSS (E/F) | 2.1 ms | about 1.7 ms | about +0.4 ms |
| 50% render with DLSS (E/F) | 2.8 ms | about 1.7 ms | about +1.1 ms |
| 50% render with DLSS (J/K) | 2.8 ms | about 3.8 ms | about -1.0 ms |

Those nets are estimates from one scene, and the costs are read from a table at a different output size. The
conclusion they support is narrow: **in this scene on this GPU DLSS is about a wash on frame time.** A scene with
heavier pixel work, or a mod stack with expensive shaders, would shift it in DLSS's favour.

DLSS still earns its place. TAA is off in stereo today, so the picture has no anti-aliasing at all, and DLAA or
DLSS fixes that. It also gives a sharper image than running at low resolution without it.

## Where the advice is right

- FO4 has motion vectors. Render target 32 (`kGBufferMotionVectors`), and TAA uses them.
- DLSS takes those vectors plus depth and jitter, and NVIDIA supports a VR instance per eye. The real work is the
  per-frame constants, not the build, so "simple" is optimistic. The CSAH-VR Streamline backend alone is about
  1,150 lines.
- Skipping the second eye would save a lot. Up to about half of the 12.1 ms GPU cost, so around 6 ms less warp and
  hole-fill, and 3.4 to 5.2 ms of main-thread time. Those are estimates until the second eye is measured with TAA
  off in both runs.

## Where it goes wrong

**Motion vectors are the wrong data for the second eye.** They describe how a pixel moved between two frames. The
offset between the eyes comes from depth and eye separation. Those are different things. Z3D has to be built from
depth, and the motion vectors only help later, in the temporal step.

**A depth warp has nothing to draw behind near objects.** The second eye sees around things the first eye could
not, and those pixels were never rendered. The gap is proportional to disparity, which is about 1220 pixels per
tangent unit times 0.063 m divided by depth:

| Depth | Disparity |
|---|---|
| 0.5 m | about 154 px |
| 2 m | about 38 px |
| 10 m | about 8 px |

The worst case is exactly what this mod is about: hands, guns held up close, your own body, and melee at arm's
length. Far scenery is the easy part.

**One depth per pixel is not enough for everything.** Glass, particles, fog, water and reflections have no single
correct depth in the depth buffer, so they end up at the wrong distance or stuck to what is behind them. Shiny
highlights are a view-dependent colour, so the second eye gets the wrong one.

**Everything is the same flat picture, reprojected.** That is the "shimmering": edges re-derived from depth, and
the holes refilled, change a little every frame.

**"Shaking both eye copies" hides the problem but cannot fill it.** I do not know exactly what the advice giver
means, so this needs confirming with them. As I read it, the two eyes' views are jittered and blended over time,
and motion vectors are built from that. Temporal blending turns shimmer into softness. It cannot recover pixels
that were never rendered. If the real meaning is alternating which eye is rendered each frame, that does supply
real data for both eyes, but each eye then updates at half the rate. In motion that is an artefact of its own.

**DLSS on top inherits the mess.** DLSS needs the motion vectors to be true and the history to be valid. A warped
eye gives it holes and invented pixels as input, and it will try to stabilise them. DLSS is not designed for this
input, so the result is unknown without trying it.

**The Vulkan step adds a large cost for no needed gain.** Neither DLSS nor Z3D requires Vulkan. Running a D3D11
game through DXVK on Windows puts a translation layer under every other mod. I would expect it to conflict with
D3D11 mods that hook the device (ENB, for example), though I have not tested that. Must-have 5 is compatibility
with mods, and the brief's reason for working from the base game is that popular mods work.

## What I recommend

1. **Build DLAA/DLSS on D3D11, as wishlist item 1 already says**, for image quality first. Expect little frame-time
   gain on the 5060 Ti and more on larger GPUs.
2. **Chase the fixed cost, not the pixels.** About 8.4 ms of the frame does not shrink with resolution, and the
   main-thread cost of the second eye is 3.4 to 5.2 ms. Single-pass stereo (`PLAN.md` section 4.2, Phase B) attacks
   that directly and keeps real stereo.
3. **Keep Z3D as a configurable option for later, off by default, if anyone wants it.** The configuration worth
   trying is a hybrid: render the near field for real in both eyes, and share the far field past the depth where
   disparity falls to a pixel or two. That spends real rendering on hands and guns and takes the shortcut where
   nobody can see it. By the same arithmetic that depth is roughly 40 to 80 m at this resolution. Everything nearer is
   still drawn twice, so the saving depends on how much of the cost lies past it, which has not been measured.

## Still to measure

- One eye with TAA off at Boston Common, to fix the second eye's true cost.
- An offline warp test: dump one eye's raw depth, synthesise the other eye in a script, compare with the real
  other eye, and count the disoccluded pixels, including a scene with something close to the camera.

## Sources

- [NVIDIA DLSS Programming Guide](https://raw.githubusercontent.com/NVIDIA/DLSS/main/doc/DLSS_Programming_Guide_Release.pdf):
  cost table, section 3.6.1 (motion vectors), section 3.17 (VR), D3D11 API.
- [Meta forum thread on stereo from depth maps](https://communityforums.atmeta.com/discussions/dev-pcvr/thought-experiment-on-stereo-3d-and-depthmaps/292171/replies/292175):
  occlusion problem.
- USPTO patents on depth-based stereo [12586254](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/12586254),
  [9241146](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/9241146),
  [11069128](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/11069128). Note these if Z3D is ever
  built; I have not assessed whether they read on any design here.
- Disparity and the DLSS estimates are my own arithmetic from the eye tangents and the tables above.
