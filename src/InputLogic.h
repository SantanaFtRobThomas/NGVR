#pragma once
// InputLogic.h - the two stick clicks. Alone, each is the game's (sprint and sneak on the pad); both together are NGVR's hold (recentre,
// the menu, grip adjust mode). Hands can't press both on the same frame, so the first one down waits a moment before the game sees it.

namespace ngvr::input
{
    struct Sticks
    {
        float down[2]{};      // seconds each has been down, while the other hasn't joined
        float pulse[2]{};     // seconds left of a tap that ended before the wait, still being shown to the game
        bool  passing[2]{};   // reached the game this press
        bool  together = false;   // both went down: neither reaches the game until both are up
    };

    struct SticksOut
    {
        bool pass[2]{};
    };

    // One poll. a_wait: how long a click alone waits before the game sees it; 0 = at once. A click let go before the wait is shown to the
    // game for a_wait after, so a quick tap still sprints or sneaks. The other click joining within the wait makes them the hold, and
    // nothing of either reaches the game until both are up.
    inline SticksOut StepSticks(Sticks& a_s, bool a_left, bool a_right, float a_dt, float a_wait)
    {
        const bool now[2]{ a_left, a_right };
        SticksOut out;
        if (now[0] && now[1]) {
            a_s.together = true;
            for (int h = 0; h < 2; ++h) { a_s.down[h] = 0; a_s.pulse[h] = 0; a_s.passing[h] = false; }
        }
        if (!now[0] && !now[1]) a_s.together = false;
        for (int h = 0; h < 2; ++h) {
            if (now[h]) {
                if (a_s.together) continue;
                a_s.pulse[h] = 0;
                a_s.down[h] += a_dt;
                if (a_s.down[h] >= a_wait) a_s.passing[h] = true;
                out.pass[h] = a_s.passing[h];
            } else {
                if (a_s.down[h] > 0 && !a_s.passing[h] && !a_s.together && a_wait > 0) a_s.pulse[h] = a_wait;   // a tap: show it now
                a_s.down[h] = 0;
                a_s.passing[h] = false;
                if (a_s.pulse[h] > 1e-4f) {   // what rounding leaves of the last step isn't a poll's worth
                    out.pass[h] = true;
                    a_s.pulse[h] -= a_dt;
                }
            }
        }
        return out;
    }
}
