// Forever.h - statics and globals that hold game things (NiPointer, BSFixedString, hkRefPtr, and structs of them) are made with
// Forever<T>(...), so they're never destroyed. The game's own exit ([Game] bQuickExit=0) frees the world, its models and its strings
// before NGVR.dll is unloaded, and a destructor run at the unload let go of things already freed: the runtime's "R6025 pure virtual
// call" box, and a game that never closed (2026-11-18, batch-656 and 657, a gun drawn at Sanctuary and Diamond City).
// [Game] bFixQuitHang=0 destroys them at the unload as before, the last made first.
#pragma once

#include <utility>

namespace ngvr::forever
{
    void Add(void* a_what, void (*a_destroy)(void*));   // remembered for bFixQuitHang=0
    void AtLoad(bool a_fix);                            // [Game] bFixQuitHang, from plugin load
}

namespace ngvr
{
    template <class T, class... A>
    T& Forever(A&&... a_args)
    {
        T* const made = new T(std::forward<A>(a_args)...);
        forever::Add(made, [](void* a_what) { delete static_cast<T*>(a_what); });
        return *made;
    }
}
