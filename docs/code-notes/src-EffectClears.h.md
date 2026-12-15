# Comments from src/EffectClears.h

Every comment taken out of `src/EffectClears.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

EffectClears.h - [Game] bFastEffectClears: BSEffectShader::SetupGeometry clears the unused places in its twelve light arrays with
plain stores instead of a rep stos each (slow for one to four values), the same values in the same places.
