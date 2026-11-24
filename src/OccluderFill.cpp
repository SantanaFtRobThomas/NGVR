// OccluderFill.cpp - see OccluderFill.h.
//
// The game's function (ID 2319582, 0x142263990 in 1.11.240), its one caller the occluder loop in ID 2319587 (+0x10b1):
//   bool Fill(Buffer* this, const float* a_min, const float* a_max)
// projects a box's screen rectangle onto the 128x128 grid of 16-bit depths at this+0x30 and raises each cell under it to the box's
// depth. Its constants, read from the game below: 1.0 (ID 4585305), 128.0 (2335379), 0.5 (4585301), -0.5 (4585484), -65534.0 (2396134).
//   x0 = trunc((min.x + 1) * 0.5 * 128), 0 if negative;  y0 the same from min.y
//   x1 = 1 - trunc((max.x + 1) * -0.5 * 128), at most 128;  y1 the same from max.y
//   none if x0 >= x1 or y0 >= y1 or 0 > max.z (a NaN goes on, as the game's comiss does)
//   d = 1 - trunc(max.z * -65534), at most 0xffff (signed, wrapping as the game's 32-bit sub), kept as its low 16 bits
//   each cell in rows y0..y1-1, columns x0..x1-1 becomes the larger of it and d (unsigned)
// The game raises one cell a step, four to a loop (cmp, cmovae, store), and that loop was 4.7% of the render thread's samples at the
// user's settings in Diamond City (prh1, the blocks at 0x142263b00 and 0x142263b40). Here eight cells a step with SSE2. Raising a
// cell is the same however often it's done, so a row's last eight overlap the eight before.
#include "OccluderFill.h"
#include "CallSite.h"
#include "Config.h"

#include <emmintrin.h>
#include <atomic>
#include <cstring>

namespace ngvr::occluderfill
{
    namespace
    {
        using Fill_t = bool(char*, const float*, const float*);
        REL::THook<Fill_t>* g_hook = nullptr;

        constexpr int kSide = 128;
        constexpr std::size_t kBufferOffset = 0x30;
        float g_one = 1.0f, g_side = 128.0f, g_half = 0.5f, g_negHalf = -0.5f, g_depthScale = -65534.0f;

        // One single-precision step each, as the game's addss, mulss and cvttss2si: no contraction into a fused multiply-add.
        inline float Add(float a, float b) { return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a), _mm_set_ss(b))); }
        inline float Mul(float a, float b) { return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a), _mm_set_ss(b))); }
        inline std::int32_t Trunc(float a) { return _mm_cvttss_si32(_mm_set_ss(a)); }
        inline std::int32_t OneMinus(std::int32_t a) { return static_cast<std::int32_t>(1u - static_cast<std::uint32_t>(a)); }

        struct Rect { int x0, y0, x1, y1; std::uint16_t depth; };

        bool Measure(const float* a_min, const float* a_max, Rect& a_out)
        {
            std::int32_t x0 = Trunc(Mul(Mul(Add(a_min[0], g_one), g_half), g_side));
            if (x0 < 0) x0 = 0;
            std::int32_t y0 = Trunc(Mul(Mul(Add(a_min[1], g_one), g_half), g_side));
            if (y0 < 0) y0 = 0;
            std::int32_t x1 = OneMinus(Trunc(Mul(Mul(Add(a_max[0], g_one), g_negHalf), g_side)));
            if (x1 > kSide) x1 = kSide;
            std::int32_t y1 = OneMinus(Trunc(Mul(Mul(Add(a_max[1], g_one), g_negHalf), g_side)));
            if (y1 > kSide) y1 = kSide;
            if (x0 >= x1 || y0 >= y1) return false;
            const float z = a_max[2];
            if (_mm_comigt_ss(_mm_setzero_ps(), _mm_set_ss(z))) return false;
            std::int32_t d = OneMinus(Trunc(Mul(z, g_depthScale)));
            if (d > 0xffff) d = 0xffff;
            a_out = { x0, y0, x1, y1, static_cast<std::uint16_t>(d) };
            return true;
        }

        inline void Raise8(std::uint16_t* a_at, __m128i a_depth)
        {
            const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(a_at));
            // max(v, d) for unsigned 16-bit lanes in SSE2: (v - d, floored at 0) + d
            _mm_storeu_si128(reinterpret_cast<__m128i*>(a_at), _mm_adds_epu16(_mm_subs_epu16(v, a_depth), a_depth));
        }

        void Raise(std::uint16_t* a_grid, const Rect& a_r)
        {
            const int n = a_r.x1 - a_r.x0;
            const __m128i d = _mm_set1_epi16(static_cast<short>(a_r.depth));
            for (int y = a_r.y0; y < a_r.y1; ++y) {
                std::uint16_t* const row = a_grid + y * kSide;
                if (n >= 8) {
                    int x = a_r.x0;
                    for (; x + 8 <= a_r.x1; x += 8) Raise8(row + x, d);
                    if (x < a_r.x1) Raise8(row + a_r.x1 - 8, d);
                } else {
                    for (int x = a_r.x0; x < a_r.x1; ++x)
                        if (row[x] < a_r.depth) row[x] = a_r.depth;
                }
            }
        }

        bool FillInto(std::uint16_t* a_grid, const float* a_min, const float* a_max)
        {
            Rect r;
            if (!Measure(a_min, a_max, r)) return false;
            Raise(a_grid, r);
            return true;
        }

        // [Debug] bOccluderFillCheck: each call also made into a copy of the grid as it was, and the game's own result compared with it.
        std::atomic<std::uint64_t> g_checked{ 0 }, g_differed{ 0 }, g_cells{ 0 };
        std::atomic<bool> g_saidThread{ false };
        bool g_check = false;

        bool Hooked(char* a_this, const float* a_min, const float* a_max)
        {
            auto* const grid = reinterpret_cast<std::uint16_t*>(a_this + kBufferOffset);
            if (!g_check) return FillInto(grid, a_min, a_max);

            thread_local std::uint16_t mine[kSide * kSide];
            std::memcpy(mine, grid, sizeof mine);
            const bool ours = FillInto(mine, a_min, a_max);
            const bool theirs = (*g_hook)(a_this, a_min, a_max);
            const bool same = ours == theirs && std::memcmp(mine, grid, sizeof mine) == 0;
            Rect r{};
            const bool any = Measure(a_min, a_max, r);
            if (any) g_cells += static_cast<std::uint64_t>(r.x1 - r.x0) * static_cast<std::uint64_t>(r.y1 - r.y0);
            if (!g_saidThread.exchange(true)) REX::INFO("occluder fill: first call on thread {}", static_cast<std::uint32_t>(REX::W32::GetCurrentThreadId()));
            const auto n = ++g_checked;
            if (!same) {
                const auto k = ++g_differed;
                if (k <= 5) {
                    int first = -1;
                    for (int i = 0; i < kSide * kSide && first < 0; ++i) if (mine[i] != grid[i]) first = i;
                    REX::WARN("occluder fill: call {} differs from the game's: returns {} against {}, first cell {} ({}, {}) {} against {}; min {} {} max {} {} {}",
                        n, ours, theirs, first, first < 0 ? -1 : first % kSide, first < 0 ? -1 : first / kSide, first < 0 ? 0 : mine[first], first < 0 ? 0 : grid[first],
                        a_min[0], a_min[1], a_max[0], a_max[1], a_max[2]);
                }
            }
            if (n % 20000 == 0)
                REX::INFO("occluder fill: {} calls checked against the game's, {} differed; {:.0f} cells a call", n, g_differed.load(),
                    static_cast<double>(g_cells.load()) / static_cast<double>(n));
            return theirs;
        }

        float ReadFloat(std::uint64_t a_id) { return *reinterpret_cast<const float*>(REL::ID{ a_id }.address()); }
    }

    void Install()
    {
        const auto& s = GetSettings();
        g_check = s.occluderFillCheck;
        if (!s.fastOccluderFill && !g_check) return;
        // The whole function as 1.11.240 has it (0x250 bytes from 0x142263990 less its rip-relative constants' displacements, which are
        // checked by reading the constants they point at): any other code and the hook stays out.
        static constexpr std::uint8_t kHead[]{ 0x48, 0x89, 0x4C, 0x24, 0x08, 0x53, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x18, 0xF3, 0x0F, 0x10, 0x02, 0x4D, 0x8B, 0xD0 };
        static constexpr std::uint8_t kLoop[]{ 0x66, 0x45, 0x39, 0x53, 0xFC, 0x41, 0x0F, 0xB7, 0xC2, 0x66, 0x41, 0x0F, 0x43, 0x43, 0xFC };   // cmp [r11-4],r10w; movzx; cmovae
        const auto fn = REL::ID{ 2319582 }.address();
        const bool head = std::memcmp(reinterpret_cast<const void*>(fn), kHead, sizeof kHead) == 0;
        const bool loop = std::memcmp(reinterpret_cast<const void*>(fn + 0x180), kLoop, sizeof kLoop) == 0;
        g_one = ReadFloat(4585305); g_side = ReadFloat(2335379); g_half = ReadFloat(4585301); g_negHalf = ReadFloat(4585484); g_depthScale = ReadFloat(2396134);
        const bool constants = g_one == 1.0f && g_side == 128.0f && g_half == 0.5f && g_negHalf == -0.5f && g_depthScale == -65534.0f;
        const bool site = callsite::CallsTo(2319587, 0x10b1, 2319582);
        if (!head || !loop || !constants || !site) {
            REX::WARN("occluder fill: the game's occluder fill isn't as expected (code {}, loop {}, constants {}, its call {}); [Game] bFastOccluderFill does nothing",
                head, loop, constants, site);
            return;
        }
        static REL::THook<Fill_t> hook{ "the occluder fill", REL::ID{ 2319587 }, 0x10b1, &Hooked };
        g_hook = &hook;
        const bool ok = hook.Init() && hook.Enable();
        REX::INFO("occluder fill: {}", !ok ? "not hooked" : g_check ? "the game's fill checked against NGVR's at every call ([Debug] bOccluderFillCheck)"
            : "eight cells a step ([Game] bFastOccluderFill)");
    }
}
