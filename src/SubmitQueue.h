// code reaching the GPU outside the vtable (Streamline, Submit, Present, DXVK extensions) empties the queue first (Direct) or queues (Run)
#pragma once
#include <cstddef>
#include <new>
#include <type_traits>
#include <utility>

struct ID3D11DeviceContext;

namespace ngvr::submitq
{
    // call before any other hook on the vtable; refuses with a warning if a slot already points outside DXVK's d3d11.dll
    void Install(ID3D11DeviceContext* a_context);
    // call at HookedPresent's start: the presenting thread is the render thread the queue serves
    void OnPresent();

    class Direct
    {
    public:
        explicit Direct(const char* a_why);
        ~Direct();
        Direct(const Direct&) = delete;
        Direct& operator=(const Direct&) = delete;
    private:
        bool m_on;
    };

    void* RunSlot(void (*a_call)(void*), std::size_t a_size);
    void RunCommit();
    template <class F>
    void Run(F&& a_f)
    {
        using T = std::decay_t<F>;
        static_assert(alignof(T) <= 16);
        if (void* p = RunSlot([](void* a_p) { auto* f = static_cast<T*>(a_p); (*f)(); f->~T(); }, sizeof(T))) {
            new (p) T(std::forward<F>(a_f));
            RunCommit();
        } else {
            a_f();
        }
    }
}
