// the game's exit frees the world, models and strings before NGVR.dll unloads, so unload destructors let go of freed things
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
