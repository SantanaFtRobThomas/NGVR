// EffectClears.h - [Game] bFastEffectClears: BSEffectShader::SetupGeometry clears the unused places in its twelve light arrays with
// plain stores instead of a rep stos each (slow for one to four values), the same values in the same places.
#pragma once

namespace ngvr::effectclears
{
    void Install();   // at load; nothing unless it's on and the game's code is as 1.11.240 has it
}
