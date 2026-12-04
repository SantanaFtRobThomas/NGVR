// HandHudTests.cpp - cutting pieces of the HUD and hanging them on a frame.
#include "HandHudLogic.h"
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)
static bool Near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) < eps; }
static bool Near(const ngvr::math::Vec3& a, const ngvr::math::Vec3& b, float eps = 1e-3f) { return Near(a.x, b.x, eps) && Near(a.y, b.y, eps) && Near(a.z, b.z, eps); }

int main()
{
    namespace math = ngvr::math;
    using namespace ngvr::handhud;

    // Rectangles.
    const Rect u = Union({ 10, 10, 20, 20 }, { 25, 5, 10, 10 });
    CHECK(Near(u.x, 10) && Near(u.y, 5) && Near(u.w, 25) && Near(u.h, 25));
    CHECK(Near(Union({}, { 1, 2, 3, 4 }).w, 3));
    CHECK(Near(Union({ 1, 2, 3, 4 }, {}).h, 4));
    const Rect p = Padded({ 10, 10, 20, 20 }, 2);
    CHECK(Near(p.x, 8) && Near(p.w, 24));
    CHECK(Empty(Padded({}, 2)));
    const Rect c = Clipped({ -5, 90, 20, 20 }, 100, 100);
    CHECK(Near(c.x, 0) && Near(c.w, 15) && Near(c.y, 90) && Near(c.h, 10));
    CHECK(Empty(Clipped({ 200, 200, 5, 5 }, 100, 100)));

    // bLeaveOutOthers: the workshop's item piece over the build row's right half.
    {
        const Rect item{ 638, 132, 603, 604 };
        const std::vector<Rect> own{ { 633, 134, 580, 33 }, { 800, 229, 245, 286 } };
        const std::vector<Rect> row{ { 41, 520, 1221, 125 } };
        const auto parts = PartsLeftOut(item, own, row);
        float area = 0;
        for (const auto& r : parts) {
            area += r.w * r.h;
            CHECK(!Holds(r, 700, 580));            // the row's part is out
            CHECK(r.x >= item.x && r.x + r.w <= item.x + item.w && r.y >= item.y && r.y + r.h <= item.y + item.h);
            for (const auto& o : parts) if (&o != &r) CHECK(!(r.x < o.x + o.w && o.x < r.x + r.w && r.y < o.y + o.h && o.y < r.y + r.h));
        }
        CHECK(Near(area, 603.0f * 604.0f - 603.0f * 125.0f));   // the whole box less the row's band across it
        CHECK(std::ranges::any_of(parts, [](const Rect& r) { return Holds(r, 700, 300); }));
        CHECK(std::ranges::any_of(parts, [](const Rect& r) { return Holds(r, 700, 700); }));   // below the row: still the piece's
        // An own element's box over the other's: kept.
        const auto keep = PartsLeftOut(item, { { 638, 500, 100, 100 } }, row);
        CHECK(std::ranges::any_of(keep, [](const Rect& r) { return Holds(r, 650, 580); }));
        CHECK(!std::ranges::any_of(keep, [](const Rect& r) { return Holds(r, 900, 580); }));
        // Nothing of another's in the box, or only the piece's own: the box alone.
        CHECK(PartsLeftOut(item, own, { { 0, 0, 100, 100 } }).size() == 1);
        CHECK(PartsLeftOut(item, { { 638, 520, 603, 125 } }, row).size() == 1);   // an own box smaller than the other's over it: kept
        CHECK(PartsLeftOut({}, own, row).empty());
        // FallUI's requirements list reaching down over the row (wrl1): the smaller box, the row's, has the cells both cover.
        const auto tall = PartsLeftOut(item, { { 633, 134, 580, 33 }, { 788, 164, 257, 546 } }, { { 213, 551, 854, 73 }, { 46, 515, 1187, 30 } });
        CHECK(!std::ranges::any_of(tall, [](const Rect& r) { return Holds(r, 900, 580) || Holds(r, 900, 530); }));
        CHECK(std::ranges::any_of(tall, [](const Rect& r) { return Holds(r, 900, 300); }));
        CHECK(std::ranges::any_of(tall, [](const Rect& r) { return Holds(r, 900, 548); }));   // between the path and the brackets
        // The crit meter inside the compass's box, on show (VATS): out of the compass.
        const auto compass = PartsLeftOut({ 461, 579, 380, 133 }, { { 461, 579, 380, 133 } }, { { 508, 596, 274, 46 } });
        CHECK(compass.size() > 1 && !std::ranges::any_of(compass, [](const Rect& r) { return Holds(r, 600, 610); }));
    }

    // The stage as measured on a 1280x720 window, then the same stage in a window twice the size and off to one side.
    const StageMap same{ 0, 0, 1280, 720, 0, 0, 1280, 720 };
    const Rect a = ToPixels({ 61, 644, 237, 37 }, same);
    CHECK(Near(a.x, 61) && Near(a.y, 644) && Near(a.w, 237) && Near(a.h, 37));
    const StageMap twice{ 0, 0, 1280, 720, 100, 50, 2560, 1440 };
    const Rect b = ToPixels({ 61, 644, 237, 37 }, twice);
    CHECK(Near(b.x, 222) && Near(b.y, 1338) && Near(b.w, 474) && Near(b.h, 74));
    // A wider window shows more of the stage than the frame: the visible frame starts left of 0.
    const StageMap wide{ -160, 0, 1440, 720, 0, 0, 1600, 720 };
    CHECK(Near(ToPixels({ 0, 0, 100, 100 }, wide).x, 160));
    CHECK(Empty(ToPixels({ 0, 0, 100, 100 }, StageMap{ 0, 0, 0, 0, 0, 0, 100, 100 })));
    // Back from pixels, and a box cut at the layer's top keeps the shape of what's left (the workshop's stats bar, whg0).
    const Rect back = FromPixels(b, twice);
    CHECK(Near(back.x, 61) && Near(back.y, 644) && Near(back.w, 237) && Near(back.h, 37));
    const Rect cut = FromPixels(Clipped(ToPixels({ 14, -6, 1267, 70 }, same), 1280, 720), same);
    CHECK(Near(cut.y, 0) && Near(cut.h, 64) && Near(cut.w, 1266));
    CHECK(Empty(FromPixels({ 0, 0, 10, 10 }, StageMap{ 0, 0, 0, 0, 0, 0, 100, 100 })));
    const float region[4]{ 0.5f, 0.25f, 0.25f, 0.5f };
    const Rect f = FromFractions(region, same);
    CHECK(Near(f.x, 640) && Near(f.y, 180) && Near(f.w, 320) && Near(f.h, 360));
    // A part covering the whole stage, as FallUI - HUD's FallUiHUD_coverAllFix (0 0 1280 720), and the compass without it.
    CHECK(CoversStage({ 0, 0, 1280, 720 }, same));
    CHECK(CoversStage({ -10, -5, 1300, 730 }, same));
    CHECK(!CoversStage({ 460, 572, 360, 119 }, same));
    CHECK(!CoversStage({ 0, 0, 1280, 300 }, same));   // a full-width strip isn't the stage
    CHECK(CoversStage({ -160, 0, 1600, 720 }, wide));
    CHECK(!CoversStage({ 0, 0, 1280, 720 }, StageMap{ 0, 0, 0, 0, 0, 0, 100, 100 }));

    // Hung on a frame with no turn: the offset is taken as given, the piece upright and facing you.
    const auto flat = PieceOn({ 1, 2, 3 }, math::Mat3{}, Mount{ 0.1f, 0.2f, 0.3f }, 0.2f, 0.1f);
    CHECK(Near(flat.centre, { 1.1f, 2.2f, 3.3f }));
    CHECK(Near(flat.right, { 1, 0, 0 }) && Near(flat.up, { 0, 1, 0 }));
    CHECK(Near(flat.width, 0.2f) && Near(flat.height, 0.1f));
    // Pitched back 90: the top of the piece goes forward (-z), so it lies flat, facing up.
    const auto lying = PieceOn({ 0, 0, 0 }, math::Mat3{}, Mount{ 0, 0, 0, -90 }, 0.2f, 0.1f);
    CHECK(Near(lying.up, { 0, 0, -1 }));
    CHECK(Near(lying.right, { 1, 0, 0 }));
    // Yaw 90: the piece's right goes forward, so it faces +x.
    const auto turned = PieceOn({ 0, 0, 0 }, math::Mat3{}, Mount{ 0, 0, 0, 0, 90 }, 0.2f, 0.1f);
    CHECK(Near(turned.right, { 0, 0, -1 }));
    // Roll 90: its right goes to up.
    const auto rolled = PieceOn({ 0, 0, 0 }, math::Mat3{}, Mount{ 0, 0, 0, 0, 0, 90 }, 0.2f, 0.1f);
    CHECK(Near(rolled.right, { 0, 1, 0 }));
    // On a frame turned 90 to the left about y: the offset and the axes turn with it.
    const auto left = math::FromColumns({ 0, 0, -1 }, { 0, 1, 0 }, { 1, 0, 0 });
    const auto hung = PieceOn({ 0, 0, 0 }, left, Mount{ 1, 0, 0 }, 0.2f, 0.1f);
    CHECK(Near(hung.centre, { 0, 0, -1 }));
    CHECK(Near(hung.right, { 0, 0, -1 }));

    // The cone has hysteresis.
    const math::Vec3 ahead{ 0, 0, -1 };
    const math::Vec3 at40{ std::sin(math::Rad(40)), 0, -std::cos(math::Rad(40)) };
    CHECK(!WithinCone(ahead, at40, 35, 50, false));
    CHECK(WithinCone(ahead, at40, 35, 50, true));
    const math::Vec3 at60{ std::sin(math::Rad(60)), 0, -std::cos(math::Rad(60)) };
    CHECK(!WithinCone(ahead, at60, 35, 50, true));
    CHECK(!WithinCone(ahead, { 0, 0, 0 }, 35, 50, true));

    // Fading.
    CHECK(Near(StepFade(0, true, 0.075f, 0.15f), 0.5f));
    CHECK(Near(StepFade(1, false, 0.075f, 0.15f), 0.5f));
    CHECK(Near(StepFade(0.9f, true, 1.0f, 0.15f), 1.0f));
    CHECK(Near(StepFade(0.5f, false, 0, 0), 0.0f));
    CHECK(Near(StepFade(0.5f, true, 0, 0), 1.0f));

    {   // Facing the eye from beside a container: upright, z towards the eye in the level, a mount's +x to the eye's right.
        const math::Vec3 eye{ 0, 1.6f, 0 }, at{ 1.0f, 0.5f, -2.0f };
        const auto facing = FacingFrom(at, eye);
        const math::Vec3 x = math::Column(facing, 0), y = math::Column(facing, 1), z = math::Column(facing, 2);
        CHECK(Near(y, { 0, 1, 0 }));
        CHECK(Near(z.y, 0) && Near(math::Length(z), 1));
        const math::Vec3 level = math::Normalized(math::Vec3{ eye.x - at.x, 0, eye.z - at.z });
        CHECK(Near(z, level));
        CHECK(Near(math::Length(x), 1) && Near(x.x * z.x + x.z * z.z, 0));
        // The eye looks along -z at it; its right is the panel's +x: (eye's forward) x (up) is right.
        const math::Vec3 forward = math::Sub(at, eye);
        const math::Vec3 right = math::Normalized(math::Cross(math::Vec3{ forward.x, 0, forward.z }, math::Vec3{ 0, 1, 0 }));
        CHECK(Near(x, right));
        // A mount 0.3 right, 0.15 up and 0.3 towards the eye.
        const auto pose = PieceOn(at, facing, Mount{ 0.3f, 0.15f, 0.3f, 0, 0, 0 }, 0.4f, 0.2f);
        CHECK(Near(pose.centre, math::Add(math::Add(at, math::Mul(facing, math::Vec3{ 0.3f, 0, 0.3f })), math::Vec3{ 0, 0.15f, 0 })));
        CHECK(math::Length(math::Sub(pose.centre, eye)) < math::Length(math::Sub(at, eye)));
        // Straight above it: still a frame.
        const auto above = FacingFrom({ 0, 0, 0 }, { 0, 2, 0 });
        CHECK(Near(math::Column(above, 2), { 0, 0, 1 }));
        // Tilted: z straight at the eye, x as before (level, to the eye's right), y up and square to both, so it leans back to face eyes above.
        const auto tilted = FacingFrom(at, eye, true);
        const math::Vec3 tx = math::Column(tilted, 0), ty = math::Column(tilted, 1), tz = math::Column(tilted, 2);
        CHECK(Near(tz, math::Normalized(math::Sub(eye, at))));
        CHECK(Near(tx, x));
        CHECK(Near(math::Length(ty), 1) && Near(ty.x * tz.x + ty.y * tz.y + ty.z * tz.z, 0));
        CHECK(Near(ty.y, std::cos(std::atan2(1.1f, std::sqrt(5.0f)))));   // the eye 26 degrees above it: up leans back as far
        CHECK(Near(math::Cross(tx, ty), tz));
        // The eye above: the top leans away from the eye, as a lectern's would.
        CHECK(ty.x * (eye.x - at.x) + ty.z * (eye.z - at.z) < 0);
    }

    // sElements=*: a group a piece names part of is gone into, one named whole (or inside one) is left, the rest taken. "Right" isn't
    // inside "RightMeters_mc".
    {
        const std::vector<std::string> claimed{ "RightMeters_mc.ActionPointMeter_mc", "HUDNotificationsGroup_mc", "Right" };
        CHECK(ClaimOf("RightMeters_mc", claimed) == Claim::GoInto);
        CHECK(ClaimOf("RightMeters_mc.ActionPointMeter_mc", claimed) == Claim::Named);
        CHECK(ClaimOf("RightMeters_mc.HUDActiveEffectsWidget_mc", claimed) == Claim::Taken);
        CHECK(ClaimOf("HUDNotificationsGroup_mc.QuestUpdates_mc", claimed) == Claim::Named);
        CHECK(ClaimOf("TopRightGroup_mc", claimed) == Claim::Taken);
        CHECK(ClaimOf("RightMeters_mc.ActionPointMeter_mcX", claimed) == Claim::Taken);
    }

    {   // bFaceEyes: the user's notices of 4 December, 0.7 m left, 0.14 down and 1.85 ahead of the eyes, facing the body's forward, were
        // seen 20.7 degrees side-on. Turned, the front points across the floor at the eyes; its lean is kept.
        using namespace ngvr;
        const math::Mat3 level = math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
        auto fp = handhud::PieceOn({ 0, 0, 0 }, level, handhud::Mount{ -0.7f, -0.14f, -1.85f, 0, 0, 0 }, 0.4f, 0.2f);
        auto front = math::Cross(fp.right, fp.up);
        CHECK(std::fabs(math::Deg(std::atan2(front.x, front.z))) < 0.01f);
        handhud::TurnToFace(fp, { 0, 0, 0 });
        front = math::Cross(fp.right, fp.up);
        CHECK(std::fabs(math::Deg(std::atan2(front.x, front.z)) - 20.73f) < 0.05f);
        CHECK(std::fabs(fp.centre.x + 0.7f) < 1e-5f && std::fabs(fp.centre.z + 1.85f) < 1e-5f);   // it turns where it is
        CHECK(std::fabs(fp.up.y - 1.0f) < 1e-5f);   // still upright
        // Leant back 10 degrees: the same turn, the lean kept.
        auto q = handhud::PieceOn({ 0, 0, 0 }, level, handhud::Mount{ -0.7f, -0.14f, -1.85f, 10, 0, 0 }, 0.4f, 0.2f);
        const float leanBefore = math::Cross(q.right, q.up).y;
        handhud::TurnToFace(q, { 0, 0, 0 });
        const auto qf = math::Cross(q.right, q.up);
        CHECK(std::fabs(qf.y - leanBefore) < 1e-5f);
        CHECK(std::fabs(math::Deg(std::atan2(qf.x, qf.z)) - 20.73f) < 0.05f);
        // Straight ahead: no turn.
        auto r = handhud::PieceOn({ 0, 0, 0 }, level, handhud::Mount{ 0, -0.35f, -1.85f, 0, 0, 0 }, 0.4f, 0.2f);
        handhud::TurnToFace(r, { 0, 0, 0 });
        CHECK(std::fabs(r.right.x - 1.0f) < 1e-5f && std::fabs(r.right.z) < 1e-5f);
    }

    std::printf("HandHud tests passed\n");
    return 0;
}
