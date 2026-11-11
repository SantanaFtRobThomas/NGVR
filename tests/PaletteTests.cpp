// PaletteTests.cpp - [Workshop] bPalette: where a point is on the palette, its buttons, and when a poke presses one.
#include "PaletteLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace ngvr;
using namespace ngvr::palette;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    bool Near(float a, float b, float e = 1e-4f) { return std::fabs(a - b) <= e; }
    bool Near(const math::Vec3& a, const math::Vec3& b, float e = 1e-4f) { return Near(a.x, b.x, e) && Near(a.y, b.y, e) && Near(a.z, b.z, e); }
    OnPanel At(float u, float v, float depth) { return { u, v, depth }; }
}

int main()
{
    // A panel 0.07 wide and 0.12 high, facing +x (its right along -z, its up along y), at (1, 2, 3).
    ui::PanelPose pose;
    pose.centre = { 1, 2, 3 };
    pose.right = { 0, 0, -1 };
    pose.up = { 0, 1, 0 };
    pose.width = 0.07f;
    pose.height = 0.12f;
    {   // Its middle is u 0.5, v 0.5; its top left corner u 0, v 0; in front is +x.
        const auto mid = ToPanel({ 1.02f, 2, 3 }, pose);
        CHECK(Near(mid.u, 0.5f) && Near(mid.v, 0.5f) && Near(mid.depth, 0.02f));
        const auto corner = ToPanel({ 1, 2.06f, 3.035f }, pose);
        CHECK(Near(corner.u, 0) && Near(corner.v, 0) && Near(corner.depth, 0));
        CHECK(ToPanel({ 0.99f, 2, 3 }, pose).depth < 0);
        CHECK(Near(PointAt(pose, 0, 0), { 1, 2.06f, 3.035f }) && Near(PointAt(pose, 0.5f, 0.5f), pose.centre));
    }
    {   // Four buttons, a tenth of a row between two: the rows' middles are buttons, the gaps and the edges aren't.
        CHECK(ButtonAt(0.5f, 0.125f, 4, 0.1f) == 0 && ButtonAt(0.5f, 0.875f, 4, 0.1f) == 3 && ButtonAt(0.5f, 0.375f, 4, 0.1f) == 1);
        CHECK(ButtonAt(0.5f, 0.25f, 4, 0.1f) == -1 && ButtonAt(0.5f, 0.005f, 4, 0.1f) == -1 && ButtonAt(0.5f, 0.995f, 4, 0.1f) == -1);
        CHECK(ButtonAt(-0.01f, 0.125f, 4, 0.1f) == -1 && ButtonAt(1.01f, 0.125f, 4, 0.1f) == -1 && ButtonAt(0.5f, 0.5f, 0, 0.1f) == -1);
        CHECK(ButtonAt(0.5f, 1.0f, 4, 0) == 3);   // the bottom edge with no gap is the last, not past it
        const auto m = ButtonMiddle(2, 4);
        CHECK(Near(m.first, 0.5f) && Near(m.second, 0.625f) && ButtonAt(m.first, m.second, 4, 0.1f) == 2);
    }
    {   // In from the front over button 1: pressed once as it crosses, not again while it rests or goes on through, again after backing out.
        Poke p;
        CHECK(StepPoke(p, At(0.5f, 0.375f, 0.03f), 4, 0.1f, 0.015f, 0.05f).pressed == -1);
        CHECK(StepPoke(p, At(0.5f, 0.375f, 0.01f), 4, 0.1f, 0.015f, 0.05f).over == 1);
        CHECK(StepPoke(p, At(0.5f, 0.375f, -0.004f), 4, 0.1f, 0.015f, 0.05f).pressed == 1);
        CHECK(StepPoke(p, At(0.5f, 0.375f, -0.01f), 4, 0.1f, 0.015f, 0.05f).pressed == -1);
        CHECK(StepPoke(p, At(0.5f, 0.375f, 0.005f), 4, 0.1f, 0.015f, 0.05f).pressed == -1);   // not out far enough to arm again
        CHECK(StepPoke(p, At(0.5f, 0.375f, -0.002f), 4, 0.1f, 0.015f, 0.05f).pressed == -1);
        CHECK(StepPoke(p, At(0.5f, 0.375f, 0.02f), 4, 0.1f, 0.015f, 0.05f).pressed == -1);   // armed again
        CHECK(StepPoke(p, At(0.5f, 0.375f, 0), 4, 0.1f, 0.015f, 0.05f).pressed == 1);         // touching counts
    }
    {   // The crossing decides the button: from over button 0 in front to over button 1 behind, crossing at v 0.15, presses 0.
        Poke p;
        StepPoke(p, At(0.5f, 0.1f, 0.01f), 4, 0.1f, 0.015f, 0.05f);
        CHECK(StepPoke(p, At(0.5f, 0.35f, -0.04f), 4, 0.1f, 0.015f, 0.05f).pressed == 0);
    }
    {   // From behind, or a jump from far off, or across a gap or off the edge: nothing.
        Poke p;
        StepPoke(p, At(0.5f, 0.375f, -0.03f), 4, 0.1f, 0.015f, 0.05f);
        CHECK(StepPoke(p, At(0.5f, 0.375f, 0.01f), 4, 0.1f, 0.015f, 0.05f).pressed == -1);
        Poke far;
        StepPoke(far, At(0.5f, 0.375f, 0.3f), 4, 0.1f, 0.015f, 0.05f);
        CHECK(StepPoke(far, At(0.5f, 0.375f, -0.01f), 4, 0.1f, 0.015f, 0.05f).pressed == -1);
        Poke gap;
        StepPoke(gap, At(0.5f, 0.25f, 0.01f), 4, 0.1f, 0.015f, 0.05f);
        CHECK(StepPoke(gap, At(0.5f, 0.25f, -0.01f), 4, 0.1f, 0.015f, 0.05f).pressed == -1);
        Poke off;
        StepPoke(off, At(1.2f, 0.375f, 0.01f), 4, 0.1f, 0.015f, 0.05f);
        CHECK(StepPoke(off, At(1.2f, 0.375f, -0.01f), 4, 0.1f, 0.015f, 0.05f).pressed == -1);
        Poke first;   // the first frame has no last to cross from
        CHECK(StepPoke(first, At(0.5f, 0.375f, -0.01f), 4, 0.1f, 0.015f, 0.05f).pressed == -1);
    }
    {   // Pressed, then slid off the edge behind it: armed again, but coming back on behind and out to the front presses nothing.
        Poke p;
        StepPoke(p, At(0.5f, 0.375f, 0.01f), 4, 0.1f, 0.015f, 0.05f);
        CHECK(StepPoke(p, At(0.5f, 0.375f, -0.01f), 4, 0.1f, 0.015f, 0.05f).pressed == 1);
        StepPoke(p, At(1.1f, 0.375f, -0.01f), 4, 0.1f, 0.015f, 0.05f);
        CHECK(p.armed);
        CHECK(StepPoke(p, At(0.5f, 0.375f, -0.01f), 4, 0.1f, 0.015f, 0.05f).pressed == -1);
        CHECK(StepPoke(p, At(0.5f, 0.375f, 0.01f), 4, 0.1f, 0.015f, 0.05f).pressed == -1);
        CHECK(StepPoke(p, At(0.5f, 0.375f, -0.01f), 4, 0.1f, 0.015f, 0.05f).pressed == 1);
    }
    {   // The hover: over a button within a_hover in front, or just behind.
        Poke p;
        CHECK(StepPoke(p, At(0.5f, 0.625f, 0.04f), 4, 0.1f, 0.015f, 0.05f).over == 2);
        CHECK(StepPoke(p, At(0.5f, 0.625f, 0.06f), 4, 0.1f, 0.015f, 0.05f).over == -1);
        CHECK(StepPoke(p, At(0.5f, 0.625f, -0.03f), 4, 0.1f, 0.015f, 0.05f).over == -1);
    }
    {   // The fake poke's controller: its tip lands a_depth in front of the point, and it points into the panel.
        math::Vec3 pos;
        math::Mat3 rot;
        const math::Vec3 tip{ 0, -0.02f, -0.07f };
        const auto target = PointAt(pose, 0.5f, 0.375f);
        ControllerFor(pose, target, 0.01f, tip, pos, rot);
        const auto tipAt = math::Add(pos, math::Mul(rot, tip));
        const auto on = ToPanel(tipAt, pose);
        CHECK(Near(on.u, 0.5f) && Near(on.v, 0.375f) && Near(on.depth, 0.01f));
        CHECK(Near(math::Mul(rot, math::Vec3{ 0, 0, -1 }), { -1, 0, 0 }));   // pointing at the panel, which faces +x
    }
    std::printf("PaletteTests passed\n");
    return 0;
}
