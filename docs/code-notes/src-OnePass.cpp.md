# Comments from src/OnePass.cpp

The comments taken out of `src/OnePass.cpp` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "OnePass.h"`:

OnePass.cpp - see OnePass.h.

**Line 27**, before `enum Why { kNoBlocks, kNotMade, kOtherBind, kOtherDraw, kOtherBlock, kCopy, kNotReached, kCheck, kWhyCount };`:

Why a frame's right eye drew its own G-buffer.

**Line 40**, after `std::array<ID3D11Texture2D*, 8> tex{};`: NGVR's, twice as wide

**Line 44**, after `ID3D11DepthStencilView* gameDsv = nullptr;`: NGVR's own view of the game's depth, written by the copies

**Line 49**, before `ID3D11RenderTargetView* g_seenRtv[8]{};`:

Before the targets are made: the game's last full G-buffer bind in the left eye's stage, to make them after. Not owned.

**Line 57**, after `bool g_bound = false;`: NGVR's are bound now, in place of the game's

**Line 60**, after `bool g_ours = false;`: NGVR's own binds pass the hook as they are

**Line 78**, before `std::uint64_t g_tscStage = 0, g_tscReplay = 0, g_tscBack = 0, g_tscSkip = 0, g_tscStageStart = 0;`:

main-thread time by the processor's clock (__rdtsc, a few cycles: QueryPerformanceCounter may be a system call under Wine),
scaled to milliseconds by QueryPerformanceCounter over the window: the left eye's G-buffer stage from its start to the copy
back's end, of it the replays and the copy back, and the right eye's skipped stage

**Line 200**, before `void* ViewFor(void* a_view, bool a_depth)`:

NGVR's view for one of the game's, or null when it isn't a view of one of the G-buffer's targets as they were made after.

**Line 222**, before `bool CopyHalf(ID3D11DeviceContext* a_ctx, UINT a_fromX)`:

One half of NGVR's targets (from x a_fromX) into the game's: the colours by region, depth and stencil by draws.

**Line 254**, before `bool ReadGame(ID3D11DeviceContext* a_ctx, std::vector<std::vector<std::uint8_t>>& a_out, std::size_t& a_pitch)`:

The game's G-buffer targets and depth read back, in its order (the depth last). Slow: check frames only.

**Line 273**, before `void LogCheck(const std::vector<std::vector<std::uint8_t>>& a_own, std::size_t a_depthPitch)`:

[Debug] iSinglePassCheck: the right eye's G-buffer as one pass put it in, against its own drawn right after; and the block
written into buffer 12 against what the right eye's own last upload left.

**Line 371**, before `g_strangers = true;`:

a whole set none of which NGVR's were made after: the game's targets were made again (a new size). Noted, for NGVR's to
be made again after it at the stage's end.

**Line 379**, before `g_ours = true;`:

Some of the G-buffer's targets with others: from here the left eye's stage goes on in the game's own, its draws so far put in
first; the right eye draws its own.

**Line 474**, before `g_checking = ReadGame(a_ctx, g_putIn, g_putInPitch);`:

read back as put in; then the right eye's own G-buffer drawn from a cleared depth, as the game would, and read back at its end
