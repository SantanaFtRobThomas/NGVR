// EffectClears.cpp - see EffectClears.h.
//
// BSEffectShader::SetupGeometry (ID 2318786, 0x1422261b0 in 1.11.240) fills twelve arrays of four 4-byte values for the lights that
// touch a draw. With fewer than four lights (ecx, 0 to 3) it clears what's left of each array, from 0x142226b89:
//   mov edx,ecx; mov r8d,4; sub r8d,ecx; shl r8,2
//   twelve times: mov rax,[the array's pointer on the stack]; mov rcx,r8; shr rcx,2; lea rdi,[rax+rdx*4]; xor eax,eax; rep stos dword
//   (the eleventh stores 0x3a83126f, 0.001, not 0; r8 is shifted back before it), then jmp 0x142226c8c
// A rep stos of one to four values pays its microcode's start each time: the four 64-byte blocks of those clears were 2.4% of the
// render thread's samples at the user's settings in Diamond City (prh1). Here the same values go in with plain stores: one branch
// on the count, then each array's last 4 - count values. The registers are left as the game's code leaves them (rdx the count,
// r8 4 - count, rcx and eax 0, rdi 16 past the last array), and rbx and the flags aren't touched or are dead (set again at 0x142226c9f).
// The block is entered at 0x142226b89 from two places (the fall-through and 0x1422267d2), so the jump goes there.
#include "EffectClears.h"
#include "Config.h"

#include <cstring>
#include <vector>

namespace ngvr::effectclears
{
    namespace
    {
        constexpr std::ptrdiff_t kAt = 0x9d9, kBack = 0xadc;      // 0x142226b89 and 0x142226c8c from the function's start
        constexpr std::uint64_t kBlockHash = 0xc22b544ddcd7c487;  // FNV-1a of the 0x103 bytes from kAt to kBack as 1.11.240 has them

        struct Array { bool rbp; std::int8_t disp; std::uint32_t fill; };
        constexpr Array kArrays_[12]{
            { false, 0x60, 0 }, { true, -0x48, 0 }, { false, 0x68, 0 }, { false, 0x70, 0 }, { false, 0x78, 0 }, { true, -0x80, 0 },
            { true, -0x40, 0 }, { true, -0x78, 0 }, { true, -0x70, 0 }, { true, -0x38, 0 }, { true, -0x30, 0x3a83126f }, { true, -0x28, 0 },
        };

        std::uint64_t Fnv(const std::uint8_t* a_p, std::size_t a_n)
        {
            std::uint64_t h = 0xcbf29ce484222325;
            for (std::size_t i = 0; i < a_n; ++i) h = (h ^ a_p[i]) * 0x100000001b3;
            return h;
        }

        struct Code
        {
            std::vector<std::uint8_t> b;
            void Put(std::initializer_list<std::uint8_t> a_bytes) { b.insert(b.end(), a_bytes); }
            void Put32(std::uint32_t a_v) { for (int i = 0; i < 4; ++i) b.push_back(static_cast<std::uint8_t>(a_v >> (8 * i))); }
            std::size_t Here() const { return b.size(); }
            void Patch32(std::size_t a_at, std::int32_t a_v) { std::memcpy(b.data() + a_at, &a_v, 4); }
        };

        // The array's pointer into rax: mov rax,[rsp+d8] or mov rax,[rbp+d8].
        void LoadPointer(Code& c, const Array& a)
        {
            if (a.rbp) c.Put({ 0x48, 0x8B, 0x45, static_cast<std::uint8_t>(a.disp) });
            else c.Put({ 0x48, 0x8B, 0x44, 0x24, static_cast<std::uint8_t>(a.disp) });
        }

        // The cave, laid out to run at a_base and go back to a_back.
        std::vector<std::uint8_t> Make(std::uintptr_t a_base, std::uintptr_t a_back)
        {
            Code c;
            c.Put({ 0x8B, 0xD1 });                 // mov edx,ecx
            c.Put({ 0x83, 0xF9, 0x01 });           // cmp ecx,1
            c.Put({ 0x0F, 0x82 }); const auto toV0 = c.Here(); c.Put32(0);   // jb  count 0
            c.Put({ 0x0F, 0x84 }); const auto toV1 = c.Here(); c.Put32(0);   // je  count 1
            c.Put({ 0x83, 0xF9, 0x02 });           // cmp ecx,2
            c.Put({ 0x0F, 0x84 }); const auto toV2 = c.Here(); c.Put32(0);   // je  count 2
            // count 3 falls through
            std::size_t variant[4]{};
            std::vector<std::size_t> toEnd;
            for (int k = 3; k >= 0; --k) {
                variant[k] = c.Here();
                for (const auto& a : kArrays_) {
                    LoadPointer(c, a);
                    for (int j = k; j < 4; ++j) { c.Put({ 0xC7, 0x40, static_cast<std::uint8_t>(4 * j) }); c.Put32(a.fill); }   // mov dword [rax+4j],fill
                }
                if (k > 0) { c.Put({ 0xE9 }); toEnd.push_back(c.Here()); c.Put32(0); }   // jmp the end (count 0 falls into it)
            }
            const auto end = c.Here();
            c.Put({ 0x41, 0xB8, 0x04, 0x00, 0x00, 0x00 });   // mov r8d,4
            c.Put({ 0x44, 0x2B, 0xC1 });                     // sub r8d,ecx
            c.Put({ 0x48, 0x8B, 0x45, static_cast<std::uint8_t>(kArrays_[11].disp) });   // mov rax,[rbp-0x28]
            c.Put({ 0x48, 0x8D, 0x78, 0x10 });               // lea rdi,[rax+16]
            c.Put({ 0x31, 0xC9 });                           // xor ecx,ecx
            c.Put({ 0x31, 0xC0 });                           // xor eax,eax
            c.Put({ 0xE9 }); const auto toBack = c.Here(); c.Put32(0);   // jmp back
            const auto rel = [&](std::size_t a_field, std::size_t a_to) { c.Patch32(a_field, static_cast<std::int32_t>(a_to - (a_field + 4))); };
            rel(toV0, variant[0]);
            rel(toV1, variant[1]);
            rel(toV2, variant[2]);
            for (const auto f : toEnd) rel(f, end);
            c.Patch32(toBack, static_cast<std::int32_t>(static_cast<std::intptr_t>(a_back) - static_cast<std::intptr_t>(a_base + toBack + 4)));
            return c.b;
        }

        // Before the patch goes in, the game's own block (copied from its code as it is in memory, from kAt up to its closing jump) and
        // the cave run side by side on the same arrays and counts, outside the game's draw: a thunk points rbp and rsp at a buffer that
        // stands in for the function's frame, puts the count in ecx, jumps to the code under test, and records rdx, r8, rcx, rax and
        // rdi where it comes back. The whole buffer, arrays and frame, must come out the same, and the five registers too.
        constexpr std::size_t kOriginalLength = 0xfa;   // to the jmp at 0x142226c83 (eb 07), which the copy replaces with its own
        constexpr std::size_t kBuffer = 0x10000, kFakeRsp = 0x8000, kFakeRbp = 0x9000, kArrays = 0xA000, kSaved = 0xC000, kCount = 0xC008, kRegs = 0xC010;

        std::vector<std::uint8_t> Thunk()
        {
            return {
                0x53, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57,   // push rbx, rbp, rsi, rdi, r12 to r15
                0x49, 0x89, 0xD4,                                                         // mov r12,rdx (the buffer)
                0x49, 0x89, 0xCD,                                                         // mov r13,rcx (the code)
                0x49, 0x89, 0xA4, 0x24, 0x00, 0xC0, 0x00, 0x00,                           // mov [r12+kSaved],rsp
                0x49, 0x8D, 0xAC, 0x24, 0x00, 0x90, 0x00, 0x00,                           // lea rbp,[r12+kFakeRbp]
                0x49, 0x8D, 0xA4, 0x24, 0x00, 0x80, 0x00, 0x00,                           // lea rsp,[r12+kFakeRsp]
                0x41, 0x8B, 0x8C, 0x24, 0x08, 0xC0, 0x00, 0x00,                           // mov ecx,[r12+kCount]
                0x41, 0xFF, 0xE5,                                                         // jmp r13
                // the landing, kLanding bytes in
                0x49, 0x89, 0x94, 0x24, 0x10, 0xC0, 0x00, 0x00,                           // mov [r12+kRegs],rdx
                0x4D, 0x89, 0x84, 0x24, 0x18, 0xC0, 0x00, 0x00,                           // mov [r12+kRegs+8],r8
                0x49, 0x89, 0x8C, 0x24, 0x20, 0xC0, 0x00, 0x00,                           // mov [r12+kRegs+16],rcx
                0x49, 0x89, 0x84, 0x24, 0x28, 0xC0, 0x00, 0x00,                           // mov [r12+kRegs+24],rax
                0x49, 0x89, 0xBC, 0x24, 0x30, 0xC0, 0x00, 0x00,                           // mov [r12+kRegs+32],rdi
                0x49, 0x8B, 0xA4, 0x24, 0x00, 0xC0, 0x00, 0x00,                           // mov rsp,[r12+kSaved]
                0x41, 0x5F, 0x41, 0x5E, 0x41, 0x5D, 0x41, 0x5C, 0x5F, 0x5E, 0x5D, 0x5B,   // pop r15 to r12, rdi, rsi, rbp, rbx
                0xC3,                                                                     // ret
            };
        }
        constexpr std::size_t kLanding = 53;

        bool SelfTest(std::uintptr_t a_at, int& a_runs)
        {
            constexpr std::size_t kOriginalAt = 0x100, kCaveAt = 0x400, kCode = 0x1000;
            auto* code = static_cast<std::uint8_t*>(REX::W32::VirtualAlloc(nullptr, kCode, REX::W32::MEM_COMMIT | REX::W32::MEM_RESERVE, REX::W32::PAGE_EXECUTE_READWRITE));
            auto* buf = static_cast<std::uint8_t*>(REX::W32::VirtualAlloc(nullptr, kBuffer, REX::W32::MEM_COMMIT | REX::W32::MEM_RESERVE, REX::W32::PAGE_READWRITE));
            if (!code || !buf) return false;
            const auto base = reinterpret_cast<std::uintptr_t>(code);
            const auto thunk = Thunk();
            std::memcpy(code, thunk.data(), thunk.size());
            const auto landing = base + kLanding;
            std::memcpy(code + kOriginalAt, reinterpret_cast<const void*>(a_at), kOriginalLength);
            code[kOriginalAt + kOriginalLength] = 0xE9;
            const auto toLanding = static_cast<std::int32_t>(static_cast<std::intptr_t>(landing) - static_cast<std::intptr_t>(base + kOriginalAt + kOriginalLength + 5));
            std::memcpy(code + kOriginalAt + kOriginalLength + 1, &toLanding, 4);
            const auto cave = Make(base + kCaveAt, landing);
            const bool fits = kCaveAt + cave.size() <= kCode && thunk.size() < kOriginalAt && thunk[kLanding - 3] == 0x41 && thunk[kLanding - 2] == 0xFF && thunk[kLanding - 1] == 0xE5;
            if (fits) std::memcpy(code + kCaveAt, cave.data(), cave.size());
            REX::W32::FlushInstructionCache(REX::W32::GetCurrentProcess(), code, kCode);
            using Run_t = void(void*, void*);
            const auto run = reinterpret_cast<Run_t*>(code);

            std::uint64_t seed = 0x9e3779b97f4a7c15;
            const auto next = [&] { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return seed; };
            std::vector<std::uint8_t> pattern(kBuffer), theirs(kBuffer);
            bool same = fits;
            for (int trial = 0; same && trial < 32; ++trial) {
                const std::uint32_t count = static_cast<std::uint32_t>(trial % 4);
                for (std::size_t i = 0; i < kBuffer; i += 8) { const auto v = next(); std::memcpy(pattern.data() + i, &v, 8); }
                // the twelve pointers where the function's frame keeps them, each to a 16-byte array in the buffer
                for (int k = 0; k < 12; ++k) {
                    const auto p = reinterpret_cast<std::uint64_t>(buf + kArrays + 16 * k);
                    const std::size_t slot = static_cast<std::size_t>(static_cast<std::ptrdiff_t>(kArrays_[k].rbp ? kFakeRbp : kFakeRsp) + kArrays_[k].disp);
                    std::memcpy(pattern.data() + slot, &p, 8);
                }
                std::memcpy(pattern.data() + kCount, &count, 4);
                std::memcpy(buf, pattern.data(), kBuffer);
                run(code + kOriginalAt, buf);
                std::memcpy(theirs.data(), buf, kBuffer);
                std::memcpy(buf, pattern.data(), kBuffer);
                run(code + kCaveAt, buf);
                same = std::memcmp(theirs.data(), buf, kBuffer) == 0;
                if (!same) {
                    std::size_t first = 0;
                    while (first < kBuffer && theirs[first] == buf[first]) ++first;
                    REX::WARN("effect clears: the self-test's count {} differs from the game's block at byte {:#x} ({:#04x} against {:#04x})", count, first,
                        buf[first], theirs[first]);
                }
                ++a_runs;
            }
            REX::W32::VirtualFree(code, 0, REX::W32::MEM_RELEASE);
            REX::W32::VirtualFree(buf, 0, REX::W32::MEM_RELEASE);
            return same;
        }
    }

    void Install()
    {
        if (!GetSettings().fastEffectClears) return;
        const std::uintptr_t fn = REL::ID{ 2318786 }.address();
        const std::uintptr_t at = fn + kAt, back = fn + kBack;
        if (Fnv(reinterpret_cast<const std::uint8_t*>(at), kBack - kAt) != kBlockHash) {
            REX::WARN("effect clears: BSEffectShader::SetupGeometry isn't as 1.11.240 has it, so [Game] bFastEffectClears does nothing");
            return;
        }
        int runs = 0;
        if (!SelfTest(at, runs)) {
            REX::WARN("effect clears: the cave and the game's own block didn't agree ({} runs), so [Game] bFastEffectClears does nothing", runs);
            return;
        }
        const auto size = Make(0, back).size();
        // Its own space near the game's code, never freed (the game may still draw while NGVR unloads): the cave is about 1 KB, an
        // eighth of the shared trampoline the call-site hooks use.
        auto* own = new REL::Trampoline("NGVR effect clears");
        own->create(size);
        auto* mem = static_cast<std::uint8_t*>(own->allocate(size));
        const auto base = reinterpret_cast<std::uintptr_t>(mem);
        const auto cave = Make(base, back);
        std::memcpy(mem, cave.data(), cave.size());

        std::uint8_t jump[8];
        std::memset(jump, 0xCC, sizeof jump);
        jump[0] = 0xE9;
        const auto r = static_cast<std::int32_t>(static_cast<std::intptr_t>(base) - static_cast<std::intptr_t>(at + 5));
        std::memcpy(jump + 1, &r, sizeof r);
        if (!REL::WriteSafe(at, jump, sizeof jump)) { REX::WARN("effect clears: couldn't write BSEffectShader::SetupGeometry"); return; }
        REX::INFO("effect clears: BSEffectShader::SetupGeometry clears its light arrays with plain stores ({} bytes of code, the same as the game's block in {} runs of its self-test; [Game] bFastEffectClears)", cave.size(), runs);
    }
}
