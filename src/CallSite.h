#pragma once
// every call-site hook checks this first so a game update that moves a call is refused, not hooked wrongly

#include <cstdint>
#include <cstring>

namespace ngvr::callsite
{
    inline std::uintptr_t Target(std::uintptr_t a_at)
    {
        std::int32_t rel = 0;
        std::memcpy(&rel, reinterpret_cast<const void*>(a_at + 1), sizeof(rel));
        return a_at + 5 + rel;
    }

    inline bool Is(std::uintptr_t a_at, std::uintptr_t a_to, std::uint8_t a_op = 0xE8)
    {
        return *reinterpret_cast<const std::uint8_t*>(a_at) == a_op && Target(a_at) == a_to;
    }

    // both a_id and a_to are Address Library IDs
    inline bool CallsTo(std::uint64_t a_id, std::ptrdiff_t a_offset, std::uint64_t a_to, std::uint8_t a_op = 0xE8)
    {
        return Is(REL::ID{ a_id }.address() + a_offset, REL::ID{ a_to }.address(), a_op);
    }
}
