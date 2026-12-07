// PadTests.cpp - [Input] sPadRegions: a pad's press counted by region (PadLogic.h).
#include "PadLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace ngvr::pad;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

static bool Near(float a, float b) { return std::fabs(a - b) < 1e-4f; }

int main()
{
    {   // FO4VR's regions: the centre within half the radius, then quarters split at 45 degrees.
        CHECK(RegionOf(0, 0, 0.5f) == Region::Centre);
        CHECK(RegionOf(0.3f, 0.3f, 0.5f) == Region::Centre);     // 0.42 out
        CHECK(RegionOf(0, 0.8f, 0.5f) == Region::Up);
        CHECK(RegionOf(0, -0.8f, 0.5f) == Region::Down);
        CHECK(RegionOf(0.8f, 0, 0.5f) == Region::Right);
        CHECK(RegionOf(-0.8f, 0, 0.5f) == Region::Left);
        CHECK(RegionOf(0.6f, 0.55f, 0.5f) == Region::Right);     // 42 degrees up from the right: still the right
        CHECK(RegionOf(0.55f, 0.6f, 0.5f) == Region::Up);        // 48: the top
        CHECK(RegionOf(-0.55f, -0.6f, 0.5f) == Region::Down);
        CHECK(RegionOf(0.1f, 0.12f, 0) == Region::Up);           // no centre: every press is a quarter's
        CHECK(RegionOf(0, 0, 0) == Region::Centre);              // but the very middle
    }
    {   // The INI's lists.
        const Map turn = DefaultTurnMap();
        CHECK(turn.does[static_cast<int>(Region::Centre)] == Does::A && turn.does[static_cast<int>(Region::Left)] == Does::Push && turn.pressOnly);
        int bad = 0;
        const Map m = ParseMap(" center : stickclick , Up:B,down:menu, Left:None ,Right:Push", DefaultMoveMap(), &bad);
        CHECK(bad == 0);
        CHECK(m.does[static_cast<int>(Region::Centre)] == Does::StickClick);
        CHECK(m.does[static_cast<int>(Region::Up)] == Does::B);
        CHECK(m.does[static_cast<int>(Region::Down)] == Does::Menu);
        CHECK(m.does[static_cast<int>(Region::Left)] == Does::None);
        CHECK(m.does[static_cast<int>(Region::Right)] == Does::Push);
        const Map e = ParseMap("Edge:A, Middle:B, Up, Down:Jump,,", DefaultTurnMap(), &bad);
        CHECK(bad == 3);   // Middle, the bare Up and Jump unread; the empty entries aren't entries
        CHECK(e.does[static_cast<int>(Region::Up)] == Does::A && e.does[static_cast<int>(Region::Down)] == Does::A && e.does[static_cast<int>(Region::Left)] == Does::A);
        CHECK(e.does[static_cast<int>(Region::Centre)] == Does::A);   // the default's, kept
        CHECK(e.pressOnly);                                            // the base's
        CHECK(ParseMap("", DefaultMoveMap()) == DefaultMoveMap());
        CHECK(RegionsDoing(DefaultMoveMap(), Does::StickClick) == kEdgeBits);
        CHECK(RegionsDoing(DefaultMoveMap(), Does::A) == 1u << static_cast<int>(Region::Centre));
        CHECK(RegionsDoing(DefaultTurnMap(), Does::StickClick) == 0);
    }
    {   // The turning pad: its touch alone moves nothing; a press past the centre is the stick pushed fully that way once the click
        // passes (alone past the wait), held while it is, and for a tap's pulse after.
        Hand h;
        const Map m = DefaultTurnMap();
        Out o = Step(h, false, 0.9f, 0, m, 0.5f, false);
        CHECK(o.x == 0 && o.y == 0);
        o = Step(h, true, 0.6f, 0, m, 0.5f, false);      // pressed, waiting for the other pad: nothing yet
        CHECK(o.x == 0 && o.y == 0 && o.click == Does::Push);
        o = Step(h, true, 0.6f, 0, m, 0.5f, true);       // passed
        CHECK(Near(o.x, 1) && Near(o.y, 0));
        o = Step(h, true, 0.3f, 0.7f, m, 0.5f, true);    // slid up while held: still the right's push, not a jump
        CHECK(Near(o.x, 1) && Near(o.y, 0) && o.click == Does::Push);
        o = Step(h, false, 0, 0, m, 0.5f, true);         // let go, the thumb off: a tap's pulse keeps the way
        CHECK(Near(o.x, 1) && Near(o.y, 0) && o.click == Does::Push);
        o = Step(h, false, 0, 0, m, 0.5f, false);
        o = Step(h, true, -0.2f, 0.75f, m, 0.5f, true);  // up: the flick up, straight
        CHECK(Near(o.x, 0) && Near(o.y, 1));
        o = Step(h, false, 0, 0, m, 0.5f, false);
        // A centre that pushes: the thumb's way at the press, kept.
        Hand c;
        const Map cm = ParseMap("Centre:Push", m);
        o = Step(c, true, 0.3f, 0.4f, cm, 0.5f, true);
        CHECK(Near(o.x, 0.6f) && Near(o.y, 0.8f));
        o = Step(c, true, -0.3f, 0, cm, 0.5f, true);
        CHECK(Near(o.x, 0.6f) && Near(o.y, 0.8f));
        o = Step(h, false, 0, 0, m, 0.5f, false);
        CHECK(o.x == 0 && o.y == 0 && o.click == Does::Push);
        o = Step(h, true, 0.1f, -0.2f, m, 0.5f, true);   // the centre: its A, the stick still
        CHECK(o.click == Does::A && o.x == 0 && o.y == 0);
        o = Step(h, true, 0.9f, 0, m, 0.5f, true);       // slid out while held: still the centre's A
        CHECK(o.click == Does::A && o.x == 0 && o.y == 0);
        o = Step(h, false, 0, 0, m, 0.5f, false);
        CHECK(o.click == Does::A);
        // Not press-only: the touch moves it while the push waits.
        Map t = m;
        t.pressOnly = false;
        Hand k;
        o = Step(k, false, 0.3f, 0, t, 0.5f, false);
        CHECK(Near(o.x, 0.3f));
        o = Step(k, true, 0.7f, 0, t, 0.5f, false);
        CHECK(Near(o.x, 0.7f));
    }
    {   // The moving pad: its touch moves; a press at its edge is the stick click with the walk going on; its centre is its A, still.
        Hand h;
        const Map m = DefaultMoveMap();
        Out o = Step(h, false, 0, 0.9f, m, 0.5f, false);
        CHECK(Near(o.y, 0.9f) && o.x == 0);
        o = Step(h, true, 0, 0.9f, m, 0.5f, false);
        CHECK(o.click == Does::StickClick && Near(o.y, 0.9f));
        o = Step(h, false, 0, 0.2f, m, 0.5f, false);
        CHECK(o.click == Does::StickClick && Near(o.y, 0.2f));
        o = Step(h, true, 0, 0.2f, m, 0.5f, false);
        CHECK(o.click == Does::A && o.x == 0 && o.y == 0);
        // A centre that's the stick click keeps the walk.
        const Map c = ParseMap("Centre:StickClick", m);
        Hand k;
        o = Step(k, true, 0, 0.2f, c, 0.5f, false);
        CHECK(o.click == Does::StickClick && Near(o.y, 0.2f));
    }
    std::printf("PadTests passed\n");
    return 0;
}
