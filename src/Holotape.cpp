#include "Holotape.h"
#include "Forever.h"

#include "Config.h"
#include "MathLogic.h"

#include <algorithm>
#include <cmath>

// The tape is the first-person tree's 'TapREF' (its shape 'TapREF_mesh:0'), a child of the Pip-Boy's 'TapeDeck01': as a holotape on the
// test cell's desk was played, 0.5 s into the animation it was at (-21.9 -22.7 -13.3) from the deck, 34 units (hft1); the stills had it in
// the air below the view (hst1, 13.5 to 14.5 s), nowhere near either hand. Its place in the deck's axes is the whole of its flight, so
// how far that is from the deck says whether it's in.

namespace ngvr::holotape
{
    namespace
    {
        bool  g_hidden = false;   // this hid the tape and hasn't shown it again
        float g_nearest = 0;      // while hidden, the nearest it came to the deck, units, for the log
    }

    void Update()
    {
        const auto& s = GetSettings();
        static const RE::BSFixedString& s_tape = Forever<RE::BSFixedString>("TapREF");
        auto* const player = RE::PlayerCharacter::GetSingleton();
        auto* const fp = player ? player->firstPerson3D.get() : nullptr;
        auto* const tape = fp ? fp->GetObjectByName(s_tape) : nullptr;
        if (!tape) { g_hidden = false; return; }
        const auto& t = tape->local.translate;
        const float off = std::sqrt(t.x * t.x + t.y * t.y + t.z * t.z);
        const float within = s.pipboyTapeShowCm * math::kUnitsPerMetre / 100.0f;
        const bool hide = s.pipboyHideFlyingTape && off > within;
        if (hide) {
            if (!g_hidden) {
                g_hidden = true;
                g_nearest = off;
                REX::INFO("holotape: the tape hidden, {:.1f} units from the Pip-Boy's deck ([Pipboy] bHideFlyingTape, fTapeShowCm {:.1f})", off, s.pipboyTapeShowCm);
            }
            g_nearest = std::min(g_nearest, off);
            tape->SetAppCulled(true);   // each frame: the game's own showing of it at the start isn't kept
        } else if (g_hidden) {
            g_hidden = false;
            tape->SetAppCulled(false);
            REX::INFO("holotape: the tape shown, {:.1f} units from the deck ([Pipboy] bHideFlyingTape)", off);
        }
    }
}
