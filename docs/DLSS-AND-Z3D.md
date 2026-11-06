# DLSS, Z3D and a Vulkan renderer: does the advice hold up?

Written 2026-11-05, in answer to this advice:

> Use Z3D, then use DXVK and build a Vulkan renderer, feeding in motion vectors to generate the second eye.
> Then DLSS is simple as just building the binaries and feeding in motion vectors, which FO4 comes with by
> default cause of its native TAA.
> I shake both of the eye copies together to create motion vectors, which hides that shimmering.

## Update, after building it

DLSS and DLAA now run per eye on D3D11 (`[DLSS]`, "DLSS" in `HANDOFF.md`). That settles the first point below: no Vulkan renderer was needed, and NGX starts for a D3D11 plugin under Proton with NVAPI on. It also replaces the estimates below, which predate the culling and z-prepass fixes and were made at a larger eye.

Measured at Boston Common, 2144x2337, on the fake headset with a still head, so there's no compositor or encoder in these figures. The main thread is the limit in this setup, at 10.3 ms against a GPU span of 8.7.

| Config | Frame ms | GPU span ms | DLSS per eye ms | Right eye GPU, world + image + DLSS, ms |
|---|---|---|---|---|
| Off | 10.3 | 8.7 | | 3.6 |
| DLAA, K | 11.5 | 11.2 | 1.80 | 5.3 |
| Quality, K | 11.3 | 10.4 | 1.74 | 3.9 |
| Performance, M | 10.9 | 10.4 | 2.37 | 4.0 |
| Performance, F | 10.9 | 8.8 | 0.82 | 3.3 |

What that says:

- **The per-eye cost matched the estimate.** F 0.82 ms per eye and K 1.74, against estimates of 0.85 and 1.9. M, the default for Performance, is 2.37.
- **At this eye size on this GPU, K and M buy anti-aliasing, not headroom.** F costs about nothing at Performance, and NVIDIA calls it deprecated.
- **The "about 3 ms of margin" below is not supported by these numbers.** It came from the real headset at 2624x2860, where the GPU was at its limit. That case hasn't been measured since the fixes: only the user's headset can do it, and the answer may be better there, because the eye was larger and the GPU had no room.
- **DLAA costs about 2.5 ms of GPU span** and gives the picture the anti-aliasing it has lacked since TAA went off in stereo.

**Render fraction on its own.** The table above changes the model along with the fraction, so it doesn't show what the fraction buys. An earlier series, one model (K), with the z-prepass fix but before the sun shadow fix, same cell and eye size:

| Mode | Fraction | Rendered per eye | Frame ms | GPU span ms | DLSS per eye ms |
|---|---|---|---|---|---|
| DLAA | 1 | 2144x2337 | 11.4 | 11.0 | 1.82 |
| Quality | 2/3 | 1429x1558 | 11.5 | 10.6 | 1.76 |
| Balanced | 0.58 | 1244x1355 | 12.3 | 10.7 | 1.75 |
| Performance | 1/2 | 1072x1169 | 11.4 | 9.9 | 1.74 |

DLSS's own cost follows the model, not the fraction. The frame doesn't move, because the main thread is the limit. So "K and M buy anti-aliasing, not headroom" only holds for that case, and says nothing about a GPU-limited one. The GPU timers aren't clean here either: at the same render size, the right eye's world stage reads 1.54 ms with M, 1.61 with K and 2.37 with F, which pixels can't explain. The GPU waiting on the main thread inside the stage would fit, but that's untested. Balanced read slower than Quality in both series that ran it, unexplained.

Not run: `UltraPerformance`, any non-zero `fRenderFraction`, and DLSS at 2624x2860, the only size where the GPU has been the limit.

The main thread improved more than the GPU did, from things that needed neither DLSS nor Z3D. The right eye no longer redraws the left eye's z-prepass, and it uses the left eye's sun shadow maps. Together that took the frame from 12.0 to about 10.4 ms.

## Short answer, from before the build

Three separate ideas are bundled here, and they need separating.

1. **DLSS does not need a Vulkan renderer.** NVIDIA's SDK has a D3D11 API and supports VR with one instance per eye
   (guide section 3.17). FO4's motion vectors are real and usable. This part of the advice is right, and wishlist
   item 1 stands, on D3D11.
2. **DLSS is a real but moderate gain on this GPU.** At Boston Common the GPU sits at the 13.9 ms limit. A 50% render
   with the cheapest DLSS presets would bring it to about 11 ms, which is about 3 ms of margin. The newer presets cost
   more and give back little or none of that on a 5060 Ti.
3. **Skipping the second eye is a gain of about the same size, and it is Z3D that delivers it, not DLSS.** The measured
   second eye costs about 4.5 ms of GPU and 3.5 to 5 ms of main thread. It is not half the frame. The price is false
   depth and holes, worst on hands, guns and the body, which are must-haves 3, 4 and 8.

Both are worth having as options. Neither is the massive win the advice suggests, and of the two only DLSS keeps real
stereo.

## What was measured

Boston Common on the real headset, Quest 2 through ALVR, 72 Hz, 13.89 ms budget, eye 2624x2860, with a still head.
Runs are logged in `shots/dumps/perf-*/` and `shots/dumps/perf2-*/`. "GPU" is SteamVR's per-frame figure.

| Config | Pixels | GPU ms | Main thread busy ms |
|---|---|---|---|
| Stereo, 100% | 1.00 | 13.87 (flat, the limit) | 8.4 to 10.2 |
| Stereo, 85% per axis | 0.72 | 12.75 | 9.4 |
| Stereo, 67% per axis | 0.45 | 10.05 | 8.3 |
| Stereo, 50% per axis | 0.25 | 9.30 | 8.4 |
| One eye, 100%, TAA off | 1.00 | 9.39 | 4.9 |
| One eye, 67%, TAA off | 0.45 | 6.65 | 4.9 |
| One eye, 100%, TAA on | 1.00 | 10.20 | not recorded |
| One eye, 67%, TAA on | 0.45 | 7.04 | not recorded |

How I read it:

- **The GPU figure is a time span, not pure work.** It cannot fall below the time the main thread takes to feed the
  frame. That is why 50% barely beats 67%: both sit just above 8.4 ms of main thread.
- **At 100% the GPU is at its limit.** The 13.87 repeated exactly across runs and the frame rate held, so real GPU work
  is at or very near the budget. There is no margin at all in this scene.
- **An earlier version of this note was wrong.** It fitted a line through the 100%, 67% and 50% rows, and got 8.4 ms
  fixed plus 3.8 ms times pixels. The line predicts 11.1 ms at 85%, and the run measured 12.75 ms. So that "8.4 ms
  fixed" was largely the main thread's floor, and the conclusion I drew from it, that DLSS was a wash, was too
  pessimistic.
- **One eye's pixel work is about 5 ms at full size,** from the two TAA-off rows: 2.74 ms saved for 0.55 of the pixels.
- **TAA costs 0.8 ms per pass at full size,** from the difference between the one-eye rows.
- **The second eye costs at least 4.5 ms of GPU at full size** (13.87 less 9.39) and 3.4 ms at 67%. On the main thread
  it costs 3.5 to 5 ms: stereo is 8.4 to 10.2 busy against 4.9 for one eye.

One scene and a still head, so these are a guide rather than a law. A heavier mod stack would shift them.

## What DLSS would cost

From NVIDIA's DLSS Programming Guide (31 March 2026), Performance mode at 4K output, ms per evaluation. The table
has no 5060 rows, so the 5060 Ti has to be read off its neighbours.

| GPU | Preset E/F | Preset J/K | Preset L | Preset M |
|---|---|---|---|---|
| RTX 3070 | 1.40 | 3.17 | 8.30 | 6.56 |
| RTX 4070 Ti | 1.02 | 1.97 | 3.18 | 2.74 |
| RTX 5070 | 0.93 | 2.11 | 3.87 | 2.98 |
| RTX 5080 | 0.62 | 1.31 | 2.24 | 1.74 |

An eye is 7.5 MP, about 0.9 of 4K. My estimate for two eyes on a 5060 Ti is at least 1.7 ms on E/F and about 3.8 ms on
J/K, and more on L or M.

| Render size | GPU without DLSS | Plus E/F (1.7 ms) | Plus J/K (3.8 ms) |
|---|---|---|---|
| 67% per axis | 10.05 | about 11.8 | about 13.9 |
| 50% per axis | 9.30 | about 11.0 | about 13.1 |

These are estimates: measured GPU figures plus costs read from a table at a different output size. Against 13.87 they
give about 3 ms of margin at best, and none at 67% with J/K. For comparison, 90 Hz needs 11.1 ms, so 50% with E/F only
just reaches it in this scene.

DLSS earns its place for another reason too. TAA is off in stereo today, so the picture has no anti-aliasing at all,
and DLAA or DLSS fixes that. It also looks sharper than running at low resolution without it.

## Where the advice is right

- FO4 has motion vectors. Render target 32 (`kGBufferMotionVectors`), and TAA uses them.
- DLSS takes those vectors plus depth and jitter, and NVIDIA supports a VR instance per eye. The real work is the
  per-frame constants, not the build, so "simple" is optimistic. The CSAH-VR Streamline backend alone is about
  1,150 lines.
- Skipping the second eye saves real time: about 4.5 ms of GPU, less the warp and hole-fill, and 3.5 to 5 ms of main
  thread. The main-thread part is probably the more useful half, because DLSS can't touch it.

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

**The Vulkan step adds a large cost for no needed gain.** Neither DLSS nor Z3D requires Vulkan. This machine already
runs the game through DXVK, because that is how Proton does D3D11, and it changes nothing about the renderer. On
Windows, shipping DXVK would put a translation layer under every other mod. I would expect it to conflict with D3D11
mods that hook the device (ENB, for example), though I have not tested that. Must-have 5 is compatibility with mods,
and the brief's reason for working from the base game is that popular mods work.

## What I recommend

1. **Build DLAA/DLSS on D3D11, as wishlist item 1 already says.** Expect about 3 ms of margin with the cheap presets
   on the 5060 Ti, plus anti-aliasing, which the picture has none of today. The early check is whether NGX starts for
   a D3D11 plugin under Proton. The parts are all here (Proton's `nvapi64.dll`, the driver's `nvngx.dll` in the prefix),
   but I have not tried it, and this is the test platform.
2. **Then go after the main thread.** Two world passes hold it for 8.4 ms or more against 4.9 for one. No upscaler
   helps with that. Single-pass stereo (`PLAN.md` section 4.2, Phase B) does, and it keeps real stereo.
3. **Keep Z3D as a configurable option for later, off by default, if anyone wants it.** The configuration worth
   trying is a hybrid: render the near field for real in both eyes, and share the far field past the depth where
   disparity falls to a pixel or two. That spends real rendering on hands and guns and takes the shortcut where
   nobody can see it. By the same arithmetic that depth is roughly 40 to 80 m at this resolution. Everything nearer is
   still drawn twice, so the saving depends on how much of the cost lies past it, which has not been measured.

## Measured: the warp, 2026-11-06

`[Debug] bDumpDepth=1` dumps each eye's colour before the HUD, the main depth and the camera; `tools/warpeye.py` takes
each right-eye pixel's surface from the right eye's own depth, finds it in the left eye, and sorts it. That is the
best case for a warp, which would only have the left eye's depth. Run `warpB`: Sanctuary, fake headset with the Quest
2's frustum, 3149x3432 per eye, DLSS off, a hand in view and no gun drawn.

| Right-eye pixels | Share |
|---|---|
| Sky | 38.0% |
| Outside the left eye's picture: a strip down the right eye's outer edge | 5.75% |
| Hidden from the left eye, the holes | 1.56% |
| Seen by the left eye | 54.6% |

Where seen, the warped colour is off by 5.7 of 255 on average; 3.5% of those pixels by more than 32. The warp lines
up to about half a pixel: on stones and the kerb the error is 1.8 to 2.3, falling to 1.0 to 1.5 with a shift of
half a pixel, unexplained. Holes by distance: 2.3% of what is 1 to 3 m away, 4.2% at 3 to 10 m, about 1.3% beyond.

What it shows:

- **The hands and gun have no usable depth.** The game draws first-person geometry squashed just past the near
  plane, about 0.0095, which reads as 4 cm. A warp can't place them, and the left eye never drew the world behind
  them, so the band beside a raised gun is a hole in full. First person would have to be drawn per eye.
- **The outer strip is the frustums not overlapping.** The Quest 2's eyes look outward, so 5.75% of the right eye
  is nowhere in the left. It has to be drawn: a wider left eye or a strip of its own.
- **Grass disagrees between the eyes beyond the warp's error:** 10 of 255 at 3 m against 2 on stone. Whether that is
  thin blades aliasing differently in each eye or blades hiding each other isn't settled.
- **The world past the hands warps well.** In this scene the true holes are under 2%.

The gross saving at 3149x3432 with DLSS Quality is the right eye's world, image and DLSS stages, 7.3 ms of a 15.7 ms
frame (gpu12). Less a wider left eye, first person per eye, the warp pass and hole filling, an estimate of 5 to 6 ms
net, not measured. That is still more than foveation could take from the 7 ms of world stages.

Not measured: a gun raised, an interior, motion.

## Measured: borrowing, 2026-11-06

Built as `[Stereo] bBorrowRightEye` (HANDOFF.md has the method and the runs). It doesn't warp a finished picture. The left eye's depth marks which of the right eye's pixels the left eye saw, those are set to the near plane before the right eye's world, and the depth bounds test makes its full-screen passes skip them too. After the right eye's world they're filled from the left eye's lit colour and motion vectors, before image-space and DLSS. First person is drawn per eye in a zone the left eye's hands could move into.

| Fake headset, Sanctuary, 3149x3432, DLSS Quality | Off | Borrowing |
|---|---|---|
| Right eye borrowed | | 86.4% |
| Frame, ms (SteamVR running) | 20.05 | 18.30 |
| Right eye's world, ms | 4.05 | 2.40 |

Where the scene was still, borrowed pixels other than sky differ from the right eye's own by 2.13 of 255 on average, and 0.55% of them by more than 16. That is a one-pixel softness at small edges. No halo where drawn meets borrowed, and no trails while turning at 60°/s. The saving is less than the 5 to 6 ms estimated above: image-space and DLSS still run per eye. And the right eye still draws its G-buffer's vertices, its local lights' shadow maps and its ambient occlusion.

## The stream decides how big is worth it, 2026-11-06

ALVR streams 2144x2337 an eye here, so whatever DLSS outputs is shrunk to that before it's encoded. At DLSS Quality at a 3149x3432 eye, the game renders 2099x2288, under the stream's size. DLSS's upscale is then thrown away, and what's left is its anti-aliasing, at 3.64 ms an eye. DLAA at the stream's size renders 4% more pixels and outputs exactly what's sent, at about 1.74 ms an eye. That would put the frame near 12 ms on the fake headset, or 10.5 with borrowing, inferred and not yet measured. HANDOFF.md has the arithmetic.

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

## What "shake" probably means

A guess from one sentence, not from their code. It needs confirming with them.

**Version A, the camera shakes (the likelier one).** The game camera moves by half the eye separation, left on one frame and right on the next, with one render per display frame. FO4's motion vector pass compares this frame's camera with the last, so it writes the stereo offset as camera motion with no new code. Each frame is real for one eye, the other eye is a depth warp, and they swap. TAA or DLSS reprojects last frame's other eye into this one. That is alternate-eye rendering with Z3D filling the eye not rendered.

It would hide shimmer because the area that is a hole in this frame's warp was rendered for real last frame, from that eye's position, and the errors flip between eyes at display rate, so blending turns them into softness.

**Version B, only the warp shakes.** The camera stays centred and each eye's warp offset moves by a fraction of a pixel per frame. The offset from centre is `IPD * f / (2 * z)`, and the vectors are the game's plus the change in that offset. This evens out stair-stepped edges but adds no new pixels, so holes stay.

**Why near objects are the weak point.** Shift between the eyes, for an eye 2624 pixels wide, about 100 degrees across, 63 mm IPD:

| Distance | Shift |
|---|---|
| 0.3 m | 231 px |
| 1 m | 69 px |
| 10 m | 7 px |
| 100 m | 0.7 px |

Far away that is ordinary sub-pixel jitter. At hand distance the history is likely to be rejected, so hands, guns and the body get the least help. Each eye also gets a real picture only 36 times a second at 72 Hz, and highlights differ between the two camera positions, which could flicker.

**Questions that settle it:** does the game camera move or only the warp, how big is the shake, is it one render per display frame or per pair of eyes, is it one DLSS instance or one per eye, and what happens to hands and weapons up close?

If it's version A it's cheap to try here, since NGVR already renders each eye separately. The world could shake while the first-person pass keeps true stereo. The body is drawn with the world, so it wouldn't benefit.
