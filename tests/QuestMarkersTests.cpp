// QuestMarkersTests.cpp - a quest marker in the world: along the line to its target, no further than its limit, the same angle across at
// any distance, upright and facing the head; the gaze's angle; the picture; the type list.
#include "QuestMarkersLogic.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace ngvr;
using namespace ngvr::questmarkers;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    bool Near(float a, float b, float tol = 1e-4f) { return std::fabs(a - b) <= tol; }
    bool Near(const math::Vec3& a, const math::Vec3& b, float tol = 1e-4f) { return Near(a.x, b.x, tol) && Near(a.y, b.y, tol) && Near(a.z, b.z, tol); }
}

int main()
{
    const math::Vec3 head{ 0, 1.6f, 0 };
    const math::Mat3 level = math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });   // looking along -z

    {   // A target 10 m ahead and up a little: on its line, 10 m off, 2 degrees across, facing the head.
        const math::Vec3 target{ 0, 2.6f, -10 };
        ui::PanelPose p;
        CHECK(Billboard(head, target, 25, 2, p, 0));
        CHECK(Near(p.centre, target));
        CHECK(Near(p.width, 2 * math::Length(math::Sub(target, head)) * std::tan(1.0f * 3.14159265f / 180.0f)));
        CHECK(Near(p.height, p.width));
        const math::Vec3 normal = math::Cross(p.right, p.up);   // towards the viewer
        CHECK(Near(normal, math::Normalized(math::Sub(head, target))));
        CHECK(Near(p.right.y, 0) && Near(math::Length(p.right), 1) && p.right.x > 0.99f);   // level, to the right as the head sees it
        CHECK(p.up.y > 0.99f);
    }
    {   // 100 m away: hung at 25 m on the same line, so the same angle across.
        const math::Vec3 target{ 60, 1.6f, -80 };
        ui::PanelPose p;
        CHECK(Billboard(head, target, 25, 2, p, 0));
        CHECK(Near(math::Length(math::Sub(p.centre, head)), 25));
        CHECK(Near(math::Normalized(math::Sub(p.centre, head)), math::Normalized(math::Sub(target, head))));
        CHECK(Near(p.width / 25, 2 * std::tan(1.0f * 3.14159265f / 180.0f)));
        CHECK(Near(math::Dot(p.right, math::Sub(target, head)), 0, 1e-3f));
    }
    {   // By default its point, not its middle, is on the line: the middle kPointBelowMiddle of its height above it.
        const math::Vec3 target{ 0, 2.6f, -10 };
        ui::PanelPose p;
        CHECK(Billboard(head, target, 25, 2, p));
        CHECK(Near(p.centre, math::Add(target, math::Scale(p.up, kPointBelowMiddle * p.height))));
    }
    {   // On the head: none. Straight above: still a frame.
        ui::PanelPose p;
        CHECK(!Billboard(head, head, 25, 2, p));
        CHECK(Billboard(head, { 0, 20, 0 }, 25, 2, p));
        CHECK(Near(p.right, { 1, 0, 0 }) && Near(math::Length(p.up), 1));
    }
    // The gaze: straight ahead 0, to the side 90, behind 180, 10 degrees off.
    CHECK(Near(GazeDegrees(head, level, { 0, 1.6f, -5 }), 0, 1e-2f));
    CHECK(Near(GazeDegrees(head, level, { 5, 1.6f, 0 }), 90, 1e-2f));
    CHECK(Near(GazeDegrees(head, level, { 0, 1.6f, 5 }), 180, 1e-2f));
    CHECK(Near(GazeDegrees(head, level, { std::tan(10 * 3.14159265f / 180) * 5, 1.6f, -5 }), 10, 1e-2f));

    // The picture: the stroke on the top edge and on the sides, hollow in the middle, nothing outside or below the point.
    CHECK(Chevron(0.5f, 0.18f + 0.07f) > 0.99f);          // in the top stroke
    CHECK(Chevron(0.5f, 0.86f - 0.08f) > 0.99f);          // just above the point, between the sides' strokes
    CHECK(Chevron(0.5f, 0.42f) < 0.01f);                  // the hollow

    {   // [QuestMarkers] bUserShapes: the user's drawings (MarkerShapes.h). The filled one: its stem, its body, the notch above the body.
        const auto* fp = markers::kFilledMarkerPoints.data();
        const auto* fc = markers::kFilledMarkerContours.data();
        const int fn = static_cast<int>(markers::kFilledMarkerContours.size());
        CHECK(Shape(fp, fc, fn, 0.5f, 0.80f, 0) > 0.99f);       // the stem
        CHECK(Shape(fp, fc, fn, 0.40f, 0.40f, 0) > 0.99f);      // the body
        CHECK(Shape(fp, fc, fn, 0.5f, 0.20f, 0) < 0.01f);       // the notch between its two points
        CHECK(Shape(fp, fc, fn, 0.1f, 0.1f, 0) < 0.01f);        // outside
        CHECK(Shape(fp, fc, fn, 0.40f, 0.86f, 0) < 0.01f);      // beside the stem's foot
        // The stem's foot is the picture's point, as Chevron's: its bottom middle at (0.5, 0.86).
        float bottom = 0, left = 1, right = 0;
        for (const auto& p : markers::kFilledMarkerPoints) { bottom = std::max(bottom, p.v); if (p.v > 0.85f) { left = std::min(left, p.u); right = std::max(right, p.u); } }
        CHECK(Near(bottom, 0.86f) && Near((left + right) * 0.5f, 0.5f));
        // The hollow one, as drawn (even-odd, its 1-unit outline) and as NGVR draws it (the outer edge, a band 0.06 inside).
        const auto* hp = markers::kHollowMarkerPoints.data();
        const auto* hc = markers::kHollowMarkerContours.data();
        CHECK(markers::kHollowMarkerContours.size() == 2);
        CHECK(Shape(hp, hc, 2, 0.40f, 0.40f, 0) < 0.01f);       // the drawing's hollow
        CHECK(Shape(hp, hc, 2, 0.3135f, 0.40f, 0) > 0.99f);     // its thin outline
        CHECK(Shape(hp, hc, 1, 0.40f, 0.40f, 0, 0.06f) < 0.01f);   // NGVR's: still hollow 9 in from the edge
        CHECK(Shape(hp, hc, 1, 0.35f, 0.40f, 0, 0.06f) > 0.99f);   // and 4 in, on the band
        CHECK(Shape(hp, hc, 1, 0.5f, 0.80f, 0, 0.06f) > 0.99f);    // the stem, narrower than the band, solid
    }
    CHECK(Chevron(0.5f, 0.10f) < 0.01f);                  // above the top
    CHECK(Chevron(0.5f, 0.95f) < 0.01f);                  // below the point
    CHECK(Chevron(0.05f, 0.5f) < 0.01f && Chevron(0.95f, 0.5f) < 0.01f);   // beside it
    CHECK(Near(Chevron(0.3f, 0.6f), Chevron(0.7f, 0.6f)));   // mirrored

    // The enemy picture: the stroke at its four points' edges, hollow in the middle, its point where the chevron's is.
    CHECK(Diamond(0.5f, 0.86f - 0.08f) > 0.99f);          // just above the bottom point
    CHECK(Diamond(0.5f, 0.18f + 0.08f) > 0.99f);          // just below the top point
    CHECK(Diamond(0.5f, 0.52f) < 0.01f);                  // the hollow
    CHECK(Diamond(0.5f, 0.95f) < 0.01f && Diamond(0.5f, 0.10f) < 0.01f);   // past the points
    CHECK(Diamond(0.5f - 0.34f + 0.08f, 0.52f) > 0.99f);  // the left point
    CHECK(Diamond(0.10f, 0.25f) < 0.01f);                 // a corner of the picture
    CHECK(Near(Diamond(0.3f, 0.6f), Diamond(0.7f, 0.6f)));   // mirrored
    CHECK(EnemyType(4) && EnemyType(6) && EnemyType(10) && !EnemyType(1) && !EnemyType(8));

    // The type list.
    const auto types = TypesOf("1, 2,3");
    CHECK(types.size() == 3 && types[0] == 1 && types[1] == 2 && types[2] == 3);
    CHECK(Drawn(2, types) && !Drawn(4, types));
    CHECK(TypesOf("").empty());

    // [QuestMarkers] bPlayerMarkerLabel: the distance on the ground, whatever the heights; its text in steps.
    CHECK(Near(FlatMetres(0, 0, 300, 400, 70), 500.0f / 70.0f));
    CHECK(DistanceText(0) == "0 m" && DistanceText(-3) == "0 m");
    CHECK(DistanceText(12.4f) == "12 m" && DistanceText(99.4f) == "99 m");
    CHECK(DistanceText(99.6f) == "100 m" && DistanceText(354) == "350 m" && DistanceText(356) == "360 m" && DistanceText(994) == "990 m");
    CHECK(DistanceText(995) == "1.0 km" && DistanceText(1260) == "1.3 km" && DistanceText(12340) == "12.3 km");

    {   // The label under a marker: the same facing, its top under the marker's point, its middle under the marker's.
        const math::Vec3 target{ 0, 1.6f, -10 };
        ui::PanelPose m;
        CHECK(Billboard(head, target, 25, 2, m));
        const auto l = LabelUnder(m, 0.1f, 3.0f, 0.12f);
        CHECK(Near(l.width, 0.3f) && Near(l.height, 0.1f));
        CHECK(Near(l.right, m.right) && Near(l.up, m.up));
        const math::Vec3 point = math::Sub(m.centre, math::Scale(m.up, m.height * kPointBelowMiddle));   // the marker's point, on the target's line
        CHECK(Near(point, math::Vec3{ 0, 1.6f, -10 }, 1e-3f));
        const math::Vec3 top = math::Add(l.centre, math::Scale(l.up, l.height * 0.5f));
        CHECK(Near(math::Length(math::Sub(point, top)), m.height * 0.12f, 1e-4f));
        CHECK(top.y < point.y);
    }

    std::printf("QuestMarkers tests passed\n");
    return 0;
}
