#include "Shake.h"

#include "CallSite.h"
#include "Config.h"

// The game's shake in 1.11.240. ShakeCamera (ID 2214730, 0x140827370) takes a strength (0 to 1), the place it comes from and a time,
// scales the strength by the camera's distance from that place, and sets two globals: the strength (4800904, 0x14326d360) and the
// seconds left (4800905, 0x14326d364). Papyrus's Game.ShakeCamera (2252468) and three of the game's own callers use it, and a save's
// load and a camera reset set the two straight (2214734). The shake itself (2214731, 0x1408274e0) plays the CameraShake.nif
// controller for the frame's time, counts the seconds down, and returns how much of it to use; 2248391 (0x141028c30), which each
// camera state's update calls, turns the camera by the shake's turn times that. With the strength at zero the shake clears both
// globals and returns 0, and 2248391 turns nothing (0x1408279d7).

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
