# Comments from src/DlssLogic.h

The comments taken out of `src/DlssLogic.h` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <algorithm>`:

The sums behind the temporal jitter, kept free of the game and of D3D so they can be tested.

**Line 10**, before `inline float Halton(std::uint32_t a_index, std::uint32_t a_base)`:

The Halton low-discrepancy sequence, in [0, 1). a_index starts at 1.

**Line 22**, before `struct ModeShares { float own = 1.0f, lo = 1.0f, hi = 1.0f; };`:

The share of the output's width and height each mode renders: NVIDIA's slDLSSGetOptimalSettings at 2144x2337 gives 1429x1558,
1244x1355 and 1072x1169. a_override above 0 wins, kept to what the mode takes, as those settings' least and largest input give
it at 2099x2288 (batch-1208): DLAA its whole size, Quality, Balanced and Performance half to whole, UltraPerformance a third
only. Outside that every evaluate fails (0xbad00005) and the eyes are black (drU0: UltraPerformance at 1).

**Line 41**, before `inline float TargetShare(std::string_view a_mode, float a_fraction, float a_max)`:

[DLSS] fRenderFractionMax: the share of the eye's sides the render targets are made at, for the session. a_max 0 = what the start's
sMode and fRenderFraction draw. Never under what that sMode takes, so it can always run, nor over 1: DLSS's input can't be larger
than its output.

**Line 50**, before `inline float FrameShare(std::string_view a_mode, float a_fraction, float a_target)`:

The share a frame draws at sMode and fRenderFraction, live, on targets made at a_target: what they ask, kept to the targets. 0 when
the mode can't run on them (its least input is larger: DLAA on targets under the eye's size).

**Line 58**, before `inline int WholeRung(std::string_view a_mode, float a_target)`:

The rung a whole-size guard's frame runs (sDynamicWholeMenus, bDynamicWholeWithScope, bBorrowRightEye draw the targets' whole size):
0 when the frame's mode takes that size; 3, Quality's, when it doesn't but Quality does (a live UltraPerformance on larger targets
takes its third only, so DLSS would have been told the top left third of a whole frame); -1 when no mode does (targets under half
the eye, made with UltraPerformance): the corner stays.

**Line 68**, before `inline float CornerRatio(float a_share, std::uint32_t a_eyeW, std::uint32_t a_eyeH, std::uint32_t a_targetW, std::uint32_t a_targetH)`:

The renderer's ratio that draws a_share of each side of an a_eyeW x a_eyeH output as a corner of a_targetW x a_targetH targets: the
corner's pixels at least the share's, rounded up, on both sides, as DLSS's least input is (Performance at 2144x2337: 1072x1169). The
game's viewport drops a part pixel: 0.5 of the eye on 0.67 targets, 0.746 of 1436, drew 1071 (lrf1). One ratio for both sides.

**Line 79**, before `inline float MipBias(float a_fraction, float a_override)`:

The texture LOD bias while DLSS runs, added to the game's own. NVIDIA's DLSS Programming Guide (310.6.0, section 3.5) asks for
log2(render width / output width) - 1: -1 at DLAA, where the jittered frames still add up to more than one sample a pixel, and -2
at Performance. a_override other than 0 wins.

**Line 89**, before `inline float HalfToFloat(std::uint16_t a_half)`:

A 16-bit float as the GPU stores it, for reading a target's pixels back in a trace.

**Line 103**, before `inline Jitter JitterFor(std::uint64_t a_frame, std::uint32_t a_phases, std::uint32_t a_width, std::uint32_t a_height)`:

One view's jitter for its a_frame'th frame, from Halton(2, 3) over a_phases steps.
