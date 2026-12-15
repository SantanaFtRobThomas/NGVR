# Comments from src/OnePass.cpp

Every comment taken out of `src/OnePass.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "OnePass.h"`:

OnePass.cpp - see OnePass.h.

**Line 27**, before `enum Why { kNoBlocks, kNotMade, kOtherBind, kOtherDraw, kOtherBlock, kCopy, kNotReached, kCheck, kWhyCount };`:

Why a frame's right eye drew its own G-buffer.

**Line 40**, after `std::array<ID3D11Texture2D*, 8> tex{};`: NGVR's, twice as wide

**Line 44**, after `ID3D11DepthStencilView* gameDsv = nullptr;`: NGVR's own view of the game's depth, written by the copies

**Line 45**, after `std::vector<std::pair<void*, void*>> views;`: each of the game's views met in a bind (held), and NGVR's for it (null: not one of the set)

**Line 49**, before `ID3D11RenderTargetView* g_seenRtv[8]{};`:

Before the targets are made: the game's last full G-buffer bind in the left eye's stage, to make them after. Not owned.

**Line 54**, after `bool g_hooked = false;`: the draw and bind hooks were installed at the start (Stereo.cpp)

**Line 55**, after `bool g_inLeft = false;`: the left eye's G-buffer stage is running

**Line 56**, after `bool g_active = false;`: and drawing into NGVR's targets

**Line 57**, after `bool g_bound = false;`: NGVR's are bound now, in place of the game's

**Line 58**, after `bool g_rightOk = false;`: every draw so far was drawn again into the right half

**Line 59**, after `bool g_waiting = false;`: the left half is in the game's targets, the right half waits for the right eye

**Line 60**, after `bool g_ours = false;`: NGVR's own binds pass the hook as they are

**Line 61**, after `bool g_drewOurs = false;`: this frame's left eye drew into NGVR's targets

**Line 62**, after `bool g_strangers = false;`: this frame's left eye bound a whole G-buffer set NGVR's weren't made after: the game's were remade

**Line 68**, before `bool g_checking = false;`:

[Debug] iSinglePassCheck

**Line 71**, after `std::vector<std::vector<std::uint8_t>> g_putIn;`: the game's targets as the right half was put in, then the depth

**Line 75**, before `int g_frames = 0, g_onePass = 0, g_whyCount[kWhyCount]{};`:

over 600 frames

**Line 78**, before `std::uint64_t g_tscStage = 0, g_tscReplay = 0, g_tscBack = 0, g_tscSkip = 0, g_tscStageStart = 0;`:

main-thread time by the processor's clock (__rdtsc, a few cycles: QueryPerformanceCounter may be a system call under Wine),
scaled to milliseconds by QueryPerformanceCounter over the window: the left eye's G-buffer stage from its start to the copy
back's end, of it the replays and the copy back, and the right eye's skipped stage

**Line 102**, after `const double perMs = static_cast<double>(tsc - g_windowTsc) / ms;`: processor clock ticks a millisecond

**Line 200**, before `void* ViewFor(void* a_view, bool a_depth)`:

NGVR's view for one of the game's, or null when it isn't a view of one of the G-buffer's targets as they were made after.

**Line 222**, before `bool CopyHalf(ID3D11DeviceContext* a_ctx, UINT a_fromX)`:

One half of NGVR's targets (from x a_fromX) into the game's: the colours by region, depth and stencil by draws.

**Line 231**, before `bool ReadGame(ID3D11DeviceContext* a_ctx, std::vector<std::vector<std::uint8_t>>& a_out, std::size_t& a_pitch)`:

The game's G-buffer targets and depth read back, in its order (the depth last). Slow: check frames only.

**Line 250**, before `void LogCheck(const std::vector<std::vector<std::uint8_t>>& a_own, std::size_t a_depthPitch)`:

[Debug] iSinglePassCheck: the right eye's G-buffer as one pass put it in, against its own drawn right after; and the block
written into buffer 12 against what the right eye's own last upload left.

**Line 328**, before `g_seenCount = a_count;`:

a whole G-buffer set: what NGVR's targets are made (or remade) after

**Line 348**, before `g_strangers = true;`:

a whole set none of which NGVR's were made after: the game's targets were made again (a new size). Noted, for NGVR's to
be made again after it at the stage's end.

**Line 356**, before `g_ours = true;`:

Some of the G-buffer's targets with others: from here the left eye's stage goes on in the game's own, its draws so far put in
first; the right eye draws its own.

**Line 451**, before `g_checking = ReadGame(a_ctx, g_putIn, g_putInPitch);`:

read back as put in; then the right eye's own G-buffer drawn from a cleared depth, as the game would, and read back at its end
