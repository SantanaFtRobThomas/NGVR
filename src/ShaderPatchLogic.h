// edited shaders are re-signed: native D3D11 refuses a DXBC container whose checksum is wrong
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace ngvr::shaderpatch
{
    namespace detail
    {
        inline std::uint32_t Read32(const std::uint8_t* a_at)
        {
            std::uint32_t value = 0;
            std::memcpy(&value, a_at, 4);
            return value;
        }
        inline void Md5Block(std::uint32_t* a_state, const std::uint8_t* a_block)
        {
            static constexpr std::uint8_t kShift[64]{
                7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20,
                4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21 };
            static constexpr std::uint32_t kSine[64]{
                0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501, 0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
                0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8, 0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
                0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70, 0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
                0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1, 0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391 };
            std::uint32_t a = a_state[0], b = a_state[1], c = a_state[2], d = a_state[3];
            for (int i = 0; i < 64; ++i) {
                std::uint32_t f = 0;
                int word = 0;
                if (i < 16) { f = (b & c) | (~b & d); word = i; }
                else if (i < 32) { f = (d & b) | (~d & c); word = (5 * i + 1) % 16; }
                else if (i < 48) { f = b ^ c ^ d; word = (3 * i + 5) % 16; }
                else { f = c ^ (b | ~d); word = (7 * i) % 16; }
                f += a + kSine[i] + Read32(a_block + word * 4);
                a = d;
                d = c;
                c = b;
                b += (f << kShift[i]) | (f >> (32 - kShift[i]));
            }
            a_state[0] += a;
            a_state[1] += b;
            a_state[2] += c;
            a_state[3] += d;
        }
    }

    // the checksum is MD5's rounds over everything after the stored checksum, with its own padding
    inline std::array<std::uint8_t, 16> Checksum(const std::uint8_t* a_blob, std::size_t a_size)
    {
        std::uint32_t state[4]{ 0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476 };
        std::array<std::uint8_t, 16> out{};
        if (a_size < 20) return out;
        const std::uint8_t* message = a_blob + 20;
        const std::size_t length = a_size - 20;
        const auto bits = static_cast<std::uint32_t>(length * 8);
        const std::uint32_t tail = (bits >> 2) | 1;
        const std::size_t whole = length / 64;
        for (std::size_t i = 0; i < whole; ++i) detail::Md5Block(state, message + i * 64);
        const std::uint8_t* rest = message + whole * 64;
        const std::size_t left = length - whole * 64;
        std::uint8_t block[64]{};
        if (left >= 56) {
            std::memcpy(block, rest, left);
            block[left] = 0x80;
            detail::Md5Block(state, block);
            std::memset(block, 0, sizeof(block));
            std::memcpy(block, &bits, 4);
            std::memcpy(block + 60, &tail, 4);
        } else {
            std::memcpy(block, &bits, 4);
            std::memcpy(block + 4, rest, left);
            block[4 + left] = 0x80;
            std::memcpy(block + 60, &tail, 4);
        }
        detail::Md5Block(state, block);
        std::memcpy(out.data(), state, 16);
        return out;
    }

    // such a pixel shader cuts its shape out of a texture (grass, leaves, hair, fences)
    inline bool Discards(const std::uint8_t* a_blob, std::size_t a_size)
    {
        constexpr std::uint32_t kTagShex = 0x58454853, kTagShdr = 0x52444853;
        constexpr std::uint32_t kOpDiscard = 13, kOpCustomData = 53;
        if (!a_blob || a_size < 32 || std::memcmp(a_blob, "DXBC", 4) != 0) return false;
        const std::uint32_t chunks = detail::Read32(a_blob + 28);
        if (chunks > (a_size - 32) / 4) return false;
        for (std::uint32_t i = 0; i < chunks; ++i) {
            const std::size_t chunk = detail::Read32(a_blob + 32 + i * 4);
            if (chunk > a_size || a_size - chunk < 16) return false;
            const std::uint32_t tag = detail::Read32(a_blob + chunk);
            if (tag != kTagShex && tag != kTagShdr) continue;
            const std::uint8_t* program = a_blob + chunk + 8;
            const std::size_t tokens = detail::Read32(program + 4);
            if (tokens > (a_size - chunk - 8) / 4) return false;
            for (std::size_t at = 2; at < tokens;) {
                const std::uint32_t token = detail::Read32(program + at * 4);
                const std::uint32_t op = token & 0x7ff;
                if (op == kOpDiscard) return true;
                std::size_t length = (token >> 24) & 0x7f;
                if (op == kOpCustomData) {
                    if (at + 1 >= tokens) return false;
                    length = detail::Read32(program + at * 4 + 4);
                }
                if (length == 0) return false;
                at += length;
            }
            return false;
        }
        return false;
    }

    // forced early depth writes before a discard; [Stereo] bZPrePass=0 needs these to write depth, so the flag comes off
    inline bool ClearForcedEarlyDepth(std::uint8_t* a_blob, std::size_t a_size)
    {
        constexpr std::uint32_t kTagShex = 0x58454853, kTagShdr = 0x52444853;
        constexpr std::uint32_t kForceEarlyDepth = 1u << 13;
        constexpr std::uint32_t kOpDiscard = 13, kOpCustomData = 53, kOpGlobalFlags = 106;
        if (!a_blob || a_size < 32 || std::memcmp(a_blob, "DXBC", 4) != 0) return false;
        const std::uint32_t chunks = detail::Read32(a_blob + 28);
        if (chunks > (a_size - 32) / 4) return false;
        for (std::uint32_t i = 0; i < chunks; ++i) {
            const std::size_t chunk = detail::Read32(a_blob + 32 + i * 4);
            if (chunk > a_size || a_size - chunk < 16) return false;
            const std::uint32_t tag = detail::Read32(a_blob + chunk);
            if (tag != kTagShex && tag != kTagShdr) continue;
            const std::size_t program = chunk + 8;
            if (detail::Read32(a_blob + program) >> 16 != 0) return false;   // not a pixel shader
            const std::size_t tokens = detail::Read32(a_blob + program + 4);
            if (tokens > (a_size - program) / 4) return false;
            std::uint8_t* flags = nullptr;
            bool discards = false;
            for (std::size_t at = 2; at < tokens;) {
                std::uint8_t* where = a_blob + program + at * 4;
                const std::uint32_t token = detail::Read32(where);
                const std::uint32_t op = token & 0x7ff;
                std::size_t length = (token >> 24) & 0x7f;
                if (op == kOpCustomData) {
                    if (at + 1 >= tokens) return false;
                    length = detail::Read32(where + 4);
                }
                if (length == 0) return false;
                if (op == kOpGlobalFlags && (token & kForceEarlyDepth) != 0) flags = where;
                if (op == kOpDiscard) discards = true;
                at += length;
            }
            if (!flags || !discards) return false;
            const std::uint32_t cleared = detail::Read32(flags) & ~kForceEarlyDepth;
            std::memcpy(flags, &cleared, 4);
            const auto sum = Checksum(a_blob, a_size);
            std::memcpy(a_blob + 4, sum.data(), 16);
            return true;
        }
        return false;
    }

    // the encode's 8 becomes 8.001: a normal at n.z 1 made 8 - 8n.z zero and texels NaN
    inline int LoosenNormalClamp(std::uint8_t* a_blob, std::size_t a_size, float a_limit)
    {
        constexpr std::uint32_t kTagShex = 0x58454853, kTagShdr = 0x52444853;
        constexpr std::uint32_t kOpMad = 50, kOpMin = 51, kOpCustomData = 53;
        constexpr std::uint32_t kDestTempZ = 0x00100042, kDestTemp = 0x00100002, kDestTempMask = 0xffffff0f;
        constexpr std::uint32_t kSrcTempOne = 0x0010000a, kSrcTempOneMask = 0xffffffcf, kImmediateScalar = 0x00004001;
        constexpr std::uint32_t kZero = 0x00000000, kMinusEight = 0xc1000000, kEight = 0x41000000;
        constexpr std::size_t kEncodeWithin = 160;
        if (!a_blob || a_size < 32 || std::memcmp(a_blob, "DXBC", 4) != 0 || !(a_limit > 0.0f && a_limit < 1.0f)) return 0;
        const std::uint32_t chunks = detail::Read32(a_blob + 28);
        if (chunks > (a_size - 32) / 4) return 0;
        for (std::uint32_t i = 0; i < chunks; ++i) {
            const std::size_t chunk = detail::Read32(a_blob + 32 + i * 4);
            if (chunk > a_size || a_size - chunk < 16) return 0;
            const std::uint32_t tag = detail::Read32(a_blob + chunk);
            if (tag != kTagShex && tag != kTagShdr) continue;
            const std::size_t program = chunk + 8;
            if (detail::Read32(a_blob + program) >> 16 != 0) return 0;   // not a pixel shader
            const std::size_t tokens = detail::Read32(a_blob + program + 4);
            if (tokens > (a_size - program) / 4) return 0;
            const auto word = [&](std::size_t a_at) { return detail::Read32(a_blob + program + a_at * 4); };
            std::size_t clamps[8]{}, encodes[8]{};
            int found = 0;
            std::size_t pending = 0;
            for (std::size_t at = 2; at < tokens;) {
                const std::uint32_t token = word(at);
                const std::uint32_t op = token & 0x7ff;
                std::size_t length = (token >> 24) & 0x7f;
                if (op == kOpCustomData) {
                    if (at + 1 >= tokens) return 0;
                    length = word(at + 1);
                }
                if (length == 0 || length > tokens - at) return 0;
                if (pending && at - pending > kEncodeWithin) pending = 0;
                if (op == kOpMin && length == 7 && word(at + 1) == kDestTempZ && (word(at + 3) & kSrcTempOneMask) == kSrcTempOne &&
                    word(at + 5) == kImmediateScalar && word(at + 6) == kZero) {
                    pending = at;
                } else if (pending && op == kOpMad && length == 9 && (word(at + 1) & kDestTempMask) == kDestTemp &&
                           (word(at + 3) & kSrcTempOneMask) == kSrcTempOne &&
                           word(at + 5) == kImmediateScalar &&
                           word(at + 6) == kMinusEight && word(at + 7) == kImmediateScalar && word(at + 8) == kEight) {
                    if (found < 8) { clamps[found] = pending; encodes[found] = at; ++found; }
                    pending = 0;
                }
                at += length;
            }
            if (found == 0) return 0;
            std::uint32_t limit = 0;
            std::memcpy(&limit, &a_limit, 4);
            constexpr float kGuarded = 8.001f;
            std::uint32_t guarded = 0;
            std::memcpy(&guarded, &kGuarded, 4);
            for (int k = 0; k < found; ++k) {
                std::memcpy(a_blob + program + (clamps[k] + 6) * 4, &limit, 4);
                std::memcpy(a_blob + program + (encodes[k] + 8) * 4, &guarded, 4);
            }
            const auto sum = Checksum(a_blob, a_size);
            std::memcpy(a_blob + 4, sum.data(), 16);
            return found;
        }
        return 0;
    }

    namespace detail
    {
        struct Operand
        {
            std::uint32_t token = 0;
            std::uint32_t type = 0;
            std::uint32_t index[2]{};
            int           dims = 0;
            bool          plainIndex = true;
        };
        inline constexpr std::uint32_t kTypeTemp = 0, kTypeImmediate32 = 4, kTypeImmediate64 = 5, kTypeConstantBuffer = 8;
        // a register index can itself be a register, so those come back in a_nested
        inline bool WalkOperand(const std::vector<std::uint32_t>& a_words, std::size_t& a_at, std::size_t a_end, Operand& a_out, std::vector<Operand>& a_nested, int a_depth = 0)
        {
            if (a_at >= a_end || a_depth > 4) return false;
            a_out = {};
            a_out.token = a_words[a_at++];
            const std::uint32_t comps = a_out.token & 3;
            a_out.type = (a_out.token >> 12) & 0xff;
            a_out.dims = static_cast<int>((a_out.token >> 20) & 3);
            for (bool more = (a_out.token >> 31) != 0; more;) {
                if (a_at >= a_end) return false;
                more = (a_words[a_at++] >> 31) != 0;
            }
            if (a_out.type == kTypeImmediate32 || a_out.type == kTypeImmediate64) {
                const std::size_t values = (comps == 1 ? 1u : comps == 2 ? 4u : 0u) * (a_out.type == kTypeImmediate64 ? 2u : 1u);
                if (a_end - a_at < values) return false;
                a_at += values;
                return true;
            }
            for (int d = 0; d < a_out.dims; ++d) {
                const std::uint32_t rep = (a_out.token >> (22 + 3 * d)) & 7;
                if (rep > 4) return false;
                const std::size_t words = rep == 0 || rep == 3 ? 1 : rep == 1 || rep == 4 ? 2 : 0;
                if (a_end - a_at < words) return false;
                if (words && d < 2) a_out.index[d] = a_words[a_at];
                a_at += words;
                if (rep >= 2) {
                    a_out.plainIndex = false;
                    Operand inner;
                    if (!WalkOperand(a_words, a_at, a_end, inner, a_nested, a_depth + 1)) return false;
                    a_nested.push_back(inner);
                }
            }
            return true;
        }
        inline bool IsTemp(const Operand& a_op, std::uint32_t a_register)
        {
            return a_op.type == kTypeTemp && a_op.dims == 1 && a_op.plainIndex && a_op.index[0] == a_register;
        }
        inline std::uint32_t WriteMask(const Operand& a_op)
        {
            return (a_op.token & 3) == 2 && ((a_op.token >> 2) & 3) == 0 ? (a_op.token >> 4) & 0xf : 0;
        }
        // a swizzle's unused places can name any component, so only the places the destination keeps count
        inline std::uint32_t ReadMask(const Operand& a_op, std::uint32_t a_places)
        {
            if ((a_op.token & 3) != 2) return 0xf;
            const std::uint32_t mode = (a_op.token >> 2) & 3;
            if (mode == 2) return 1u << ((a_op.token >> 4) & 3);
            if (mode != 1) return (a_op.token >> 4) & 0xf;
            std::uint32_t mask = 0;
            for (int k = 0; k < 4; ++k)
                if (a_places & (1u << k)) mask |= 1u << ((a_op.token >> (4 + 2 * k)) & 3);
            return mask;
        }
        inline bool ComponentWise(std::uint32_t a_op)
        {
            static constexpr std::uint8_t kOps[]{ 0, 1, 11, 12, 14, 24, 25, 26, 27, 28, 29, 30, 32, 33, 34, 35, 36, 37, 39, 40, 41, 42, 43, 47, 49, 50, 51, 52, 54, 55, 56, 57,
                59, 60, 64, 65, 66, 67, 68, 75, 79, 80, 82, 83, 84, 85, 86, 87, 122, 123, 124, 125, 129 };
            for (const auto op : kOps)
                if (op == a_op) return true;
            return false;
        }
        // breakc, callc, case, continuec, discard, if, retc and switch only read
        inline int Destinations(std::uint32_t a_op, std::size_t a_operands)
        {
            if (a_op == 3 || a_op == 5 || a_op == 6 || a_op == 8 || a_op == 13 || a_op == 31 || a_op == 63 || a_op == 76) return 0;
            if (a_op == 38 || a_op == 77 || a_op == 78 || a_op == 81 || a_op == 132 || a_op == 133 || a_op == 142) return a_operands >= 2 ? 2 : 0;
            return a_operands ? 1 : 0;
        }
    }

    // by depth along the view, a turn moved the cascades' boundary; 1 changed, 0 no pick, -1 left
    inline int PickCascadeByDistance(std::vector<std::uint8_t>& a_blob)
    {
        using namespace detail;
        constexpr std::uint32_t kTagShex = 0x58454853, kTagShdr = 0x52444853;
        constexpr std::uint32_t kOpAdd = 0, kOpDiv = 14, kOpDp3 = 16, kOpDp4 = 17, kOpMad = 50, kOpMovc = 55, kOpMul = 56, kOpNe = 57, kOpRsq = 68, kOpCustomData = 53, kOpTemps = 104;
        constexpr std::uint32_t kImmediateScalar = 0x00004001, kDepthScale = 0x3f8147ae, kDepthShift = 0xbc23d70a;   // 1.01 and -0.01
        constexpr std::uint32_t kSunConstants = 2, kSplitEnd = 9, kSplitFades = 10;
        const std::size_t size = a_blob.size();
        if (size < 32 || std::memcmp(a_blob.data(), "DXBC", 4) != 0) return 0;
        const std::uint32_t chunks = Read32(a_blob.data() + 28);
        if (chunks > (size - 32) / 4) return 0;
        std::size_t chunk = 0;
        for (std::uint32_t i = 0; i < chunks && !chunk; ++i) {
            const std::size_t at = Read32(a_blob.data() + 32 + i * 4);
            if (at > size || size - at < 16) return 0;
            const std::uint32_t tag = Read32(a_blob.data() + at);
            if (tag == kTagShex || tag == kTagShdr) chunk = at;
        }
        if (!chunk) return 0;
        const std::size_t program = chunk + 8;
        if (Read32(a_blob.data() + program) >> 16 != 0) return 0;   // not a pixel shader
        const std::size_t count = Read32(a_blob.data() + program + 4);
        if (count < 2 || count > (size - program) / 4) return 0;
        std::vector<std::uint32_t> w(count);
        std::memcpy(w.data(), a_blob.data() + program, count * 4);

        struct Instruction { std::size_t at = 0, length = 0; std::uint32_t op = 0; };
        std::vector<Instruction> list;
        for (std::size_t at = 2; at < count;) {
            const std::uint32_t op = w[at] & 0x7ff;
            std::size_t length = (w[at] >> 24) & 0x7f;
            if (op == kOpCustomData) {
                if (at + 1 >= count) return 0;
                length = w[at + 1];
            }
            if (length == 0 || length > count - at) return 0;
            list.push_back({ at, length, op });
            at += length;
        }
        std::vector<Operand> ops, nested;
        const auto operands = [&](const Instruction& a_in) {
            ops.clear();
            nested.clear();
            const std::size_t end = a_in.at + a_in.length;
            std::size_t at = a_in.at;
            for (bool more = true; more;) {
                if (at >= end) return false;
                more = (w[at++] >> 31) != 0;
            }
            while (at < end) {
                Operand op;
                if (!WalkOperand(w, at, end, op, nested)) return false;
                ops.push_back(op);
            }
            return at == end;
        };

        // the light's depth, remapped from the buffer's world range: the splits are tested against it
        std::size_t def = list.size();
        std::uint32_t depthReg = 0, depthComp = 0;
        for (std::size_t k = 0; k < list.size() && def == list.size(); ++k) {
            const auto& in = list[k];
            if (in.op != kOpMad || in.length != 9) continue;
            const std::uint32_t dest = w[in.at + 1], mask = (dest >> 4) & 0xf;
            if ((dest & ~0xf0u) != 0x00100002 || !mask || (mask & (mask - 1))) continue;
            if (w[in.at + 5] != kImmediateScalar || w[in.at + 6] != kDepthScale || w[in.at + 7] != kImmediateScalar || w[in.at + 8] != kDepthShift) continue;
            def = k;
            depthReg = w[in.at + 2];
            depthComp = mask == 1 ? 0 : mask == 2 ? 1 : mask == 4 ? 2 : 3;
        }
        if (def == list.size()) return 0;

        // the view position, rebuilt from the depth by the inverse projection's rows and divided by its w
        std::size_t divAt = list.size();
        std::uint32_t viewReg = 0, wReg = 0, wComp = 0;
        for (std::size_t k = def + 1; k < list.size() && divAt == list.size(); ++k) {
            if (list[k].op != kOpDiv) continue;
            if (!operands(list[k]) || ops.size() != 3 || !nested.empty()) continue;
            if (ops[0].type != kTypeTemp || WriteMask(ops[0]) != 0x7 || !IsTemp(ops[1], ops[0].index[0]) || ops[2].type != kTypeTemp) continue;
            const std::uint32_t by = ReadMask(ops[2], 0x7);
            if (!by || (by & (by - 1))) continue;
            divAt = k;
            viewReg = ops[0].index[0];
            wReg = ops[2].index[0];
            wComp = by == 1 ? 0 : by == 2 ? 1 : by == 4 ? 2 : 3;
        }

        // every read of the depth before it's written again must test a split, or it means something else too
        int reads = 0;
        bool foreign = false;
        for (std::size_t k = (divAt == list.size() ? def : divAt) + 1; k < list.size(); ++k) {
            const auto& in = list[k];
            if (in.op == kOpCustomData) continue;
            if (!operands(in)) return -1;
            const int dests = Destinations(in.op, ops.size());
            const std::uint32_t places = ComponentWise(in.op) && dests == 1 ? WriteMask(ops[0]) : 0xf;
            bool readsDepth = false, tests = false;
            for (std::size_t i = static_cast<std::size_t>(dests); i < ops.size(); ++i) {
                if (IsTemp(ops[i], depthReg) && (ReadMask(ops[i], places ? places : 0xf) & (1u << depthComp))) readsDepth = true;
                if (ops[i].type == kTypeConstantBuffer && ops[i].dims == 2 && ops[i].plainIndex && ops[i].index[0] == kSunConstants &&
                    (ops[i].index[1] == kSplitEnd || ops[i].index[1] == kSplitFades)) tests = true;
            }
            for (const auto& o : nested)
                if (IsTemp(o, depthReg)) readsDepth = true;
            if (readsDepth && tests) ++reads;
            else if (readsDepth) foreign = true;
            bool written = false;
            for (int d = 0; d < dests; ++d)
                if (IsTemp(ops[static_cast<std::size_t>(d)], depthReg) && (WriteMask(ops[static_cast<std::size_t>(d)]) & (1u << depthComp))) written = true;
            if (written) break;
        }
        if (reads == 0) return 0;
        if (foreign || divAt == list.size()) return -1;

        // the row giving the view position's w: its z and w are the projection's depth terms
        std::size_t rowAt = list.size();
        std::uint32_t rowReg = 0;
        for (std::size_t k = divAt; k-- > def + 1 && rowAt == list.size();) {
            if (list[k].op != kOpDp4) continue;
            if (!operands(list[k]) || ops.size() != 3 || !nested.empty()) return -1;
            if (!IsTemp(ops[0], wReg) || WriteMask(ops[0]) != (1u << wComp)) continue;
            const bool firstIsPoint = IsTemp(ops[1], depthReg), secondIsPoint = IsTemp(ops[2], depthReg);
            if (firstIsPoint == secondIsPoint) return -1;
            const Operand& row = firstIsPoint ? ops[2] : ops[1];
            if (row.type != kTypeTemp || row.dims != 1 || !row.plainIndex) return -1;
            rowAt = k;
            rowReg = row.index[0];
        }
        if (rowAt == list.size()) return -1;
        for (std::size_t k = rowAt + 1; k <= divAt; ++k) {
            if (!operands(list[k])) return -1;
            const int dests = Destinations(list[k].op, ops.size());
            for (int d = 0; d < dests; ++d)
                if (IsTemp(ops[static_cast<std::size_t>(d)], rowReg) && (WriteMask(ops[static_cast<std::size_t>(d)]) & 0xc)) return -1;
        }
        std::size_t tempsAt = 0;
        for (const auto& in : list)
            if (in.op == kOpTemps && in.length == 2) { tempsAt = in.at; break; }
        if (!tempsAt || w[tempsAt + 1] >= 4095) return -1;
        const std::uint32_t n = w[tempsAt + 1]++;

        // projected depth goes as 1/z, so a point r away keeps (depth - A) scaled by z/r
        const std::uint32_t c = depthComp;
        const std::uint32_t inserted[]{
            0x07000000 | kOpDp3, 0x00100012, n, 0x00100246, viewReg, 0x00100246, viewReg,
            0x05000000 | kOpRsq, 0x00100012, n, 0x0010000a, n,
            0x08000000 | kOpMul, 0x00100012, n, 0x0010000a, n, 0x8010002a, 0x81, viewReg,
            0x08000000 | kOpDiv, 0x00100022, n, 0x8010003a, 0x41, rowReg, 0x0010002a, rowReg,
            0x08000000 | kOpAdd, 0x00100042, n, 0x0010001a, n, 0x8010000a | (c << 4), 0x41, depthReg,
            0x0a000000 | kOpMad, 0x00100042, n, 0x8010002a, 0x41, n, 0x0010000a, n, 0x0010001a, n,
            // an orthographic inverse has row.z 0: its depth isn't 1/z, so it keeps the game's
            0x07000000 | kOpNe, 0x00100082, n, 0x0010002a, rowReg, 0x00004001, 0,
            0x09000000 | kOpMovc, 0x00100002 | (0x10u << c), depthReg, 0x0010003a, n, 0x0010002a, n, 0x0010000a | (c << 4), depthReg,
        };
        const std::uint32_t added = static_cast<std::uint32_t>(std::size(inserted));
        const std::size_t after = list[divAt].at + list[divAt].length;
        w.insert(w.begin() + static_cast<std::ptrdiff_t>(after), std::begin(inserted), std::end(inserted));
        w[1] = static_cast<std::uint32_t>(w.size());

        std::vector<std::uint8_t> out(a_blob.begin(), a_blob.begin() + static_cast<std::ptrdiff_t>(program));
        out.resize(program + w.size() * 4);
        std::memcpy(out.data() + program, w.data(), w.size() * 4);
        out.insert(out.end(), a_blob.begin() + static_cast<std::ptrdiff_t>(program + count * 4), a_blob.end());
        const auto put = [&](std::size_t a_at, std::uint32_t a_value) { std::memcpy(out.data() + a_at, &a_value, 4); };
        put(chunk + 4, Read32(a_blob.data() + chunk + 4) + added * 4);
        put(24, Read32(a_blob.data() + 24) + added * 4);
        for (std::uint32_t i = 0; i < chunks; ++i) {
            const std::uint32_t at = Read32(a_blob.data() + 32 + i * 4);
            if (at > chunk) put(32 + i * 4, at + added * 4);
        }
        const auto sum = Checksum(out.data(), out.size());
        std::memcpy(out.data() + 4, sum.data(), 16);
        a_blob.swap(out);
        return 1;
    }
}
