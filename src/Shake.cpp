#include "Shake.h"

#include "CallSite.h"
#include "Config.h"

// at zero strength (4800904, 0x14326d360; seconds 4800905, 0x14326d364) the shake 2214731 returns 0 and 2248391 turns nothing

namespace ngvr::shake
{
    namespace
    {
        using Shake_t = float(float, void*);
        REL::THook<Shake_t>* g_hook = nullptr;

        float Shake(float a_seconds, void* a_turn)
        {
            static REL::Relocation<float*> strength{ REL::ID{ 4800904 } }, left{ REL::ID{ 4800905 } };
            const auto& s = GetSettings();
            static float s_saidLeft = 0;
            if (*strength != 0 && *left > s_saidLeft) {
                if (s.logCameraShake)
                    REX::INFO("camera: a shake of strength {:.3f} for {:.2f} s{}", *strength, *left, s.noCameraShake ? ", taken out ([Camera] bNoCameraShake)" : "");
            }
            s_saidLeft = *strength != 0 ? *left : 0;
            if (s.noCameraShake) *strength = 0;
            return (*g_hook)(a_seconds, a_turn);
        }
    }

    void Install()
    {
        static REL::THook<Shake_t> hook{ "the camera's shake", REL::ID{ 2248391 }, 0x4D, &Shake };
        g_hook = &hook;
        const bool where = callsite::CallsTo(2248391, 0x4D, 2214731);
        REX::INFO("camera: the shake's call {} ([Camera] bNoCameraShake={})", !where ? "isn't where expected; bNoCameraShake does nothing" :
            hook.Init() && hook.Enable() ? "hooked" : "not hooked; bNoCameraShake does nothing", GetSettings().noCameraShake ? 1 : 0);
    }
}
