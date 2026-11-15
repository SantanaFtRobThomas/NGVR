#pragma once
// CallSite.h - the one check that a call site in the game's code is what a hook expects: a rel32 call (E8, or a jmp's E9) at an
// address, and where it goes. Every call-site hook checks this before it goes in, so a game update that moves either is refused,
// not hooked with the wrong signature.

#include <cstdint>
#include <cstring>

namespace ngvr::callsite
{
    // Where the 5-byte rel32 call or jump at a_at goes.
    inline std::uintptr_t Target(std::uintptr_t a_at)
    {
        std::int32_t rel = 0;
        std::memcpy(&rel, reinterpret_cast<const void*>(a_at + 1), sizeof(rel));
        return a_at + 5 + rel;
    }

    // a_at is an a_op (E8: call) to a_to.
    inline bool Is(std::uintptr_t a_at, std::uintptr_t a_to, std::uint8_t a_op = 0xE8)
    {
        return *reinterpret_cast<const std::uint8_t*>(a_at) == a_op && Target(a_at) == a_to;
    }

    // The function a_id, a_offset bytes in, calls the function a_to (Address Library IDs both).
    inline bool CallsTo(std::uint64_t a_id, std::ptrdiff_t a_offset, std::uint64_t a_to, std::uint8_t a_op = 0xE8)
    {
        return Is(REL::ID{ a_id }.address() + a_offset, REL::ID{ a_to }.address(), a_op);
    }
}
