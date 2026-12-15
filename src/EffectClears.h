// rep stos is slow for one to four values, so plain stores clear the same places with the same values
#pragma once

namespace ngvr::effectclears
{
    void Install();   // at load; nothing unless it's on and the game's code is as 1.11.240 has it
}
