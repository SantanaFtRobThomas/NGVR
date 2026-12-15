#include "HandLogic.h"
#include "HandPoseData.h"
#include "SideLogic.h"
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)
static bool Near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) < eps; }
static bool Near(const ngvr::math::Vec3& a, const ngvr::math::Vec3& b, float eps = 1e-3f) { return Near(a.x, b.x, eps) && Near(a.y, b.y, eps) && Near(a.z, b.z, eps); }

int main()
{
    namespace math = ngvr::math;
    namespace m = ngvr::math;
    using namespace ngvr::hands;

    {
        const auto nearM = [](const math::Mat3& a, const math::Mat3& b) {
            for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) if (!Near(a.m[i][j], b.m[i][j], 1e-3f)) return false;
            return true;
        };
        for (const float x : { -170.0f, -45.0f, 0.0f, 30.0f, 179.0f })
            for (const float y : { -90.0f, -89.9f, -20.0f, 0.0f, 60.0f, 89.9f, 90.0f })
                for (const float z : { -135.0f, 0.0f, 10.0f, 175.0f }) {
                    float a, b, c;
                    ToEulerDegrees(FromEulerDegrees(x, y, z), a, b, c);
                    CHECK(nearM(FromEulerDegrees(a, b, c), FromEulerDegrees(x, y, z)));
                }
        float a, b, c;
        ToEulerDegrees(FromEulerDegrees(12, -34, 56), a, b, c);
        CHECK(Near(a, 12) && Near(b, -34) && Near(c, 56));
        const math::Mat3 axes = FromEulerDegrees(13, -47, 71);
        const Grip g{ 25, -40, 70, 0.012f, -0.03f, 0.05f };
        const GripHold h = HoldFromGrip(axes, g);
        const Grip back = GripFromHold(axes, h);
        CHECK(Near(back.pitch, g.pitch) && Near(back.yaw, g.yaw) && Near(back.roll, g.roll));
        CHECK(Near(back.right, g.right, 1e-5f) && Near(back.up, g.up, 1e-5f) && Near(back.back, g.back, 1e-5f));
        CHECK(Near(math::Length(h.t), math::Length(Vec3{ 0.012f, -0.03f, 0.05f }) * math::kUnitsPerMetre));
        const GripHold none = HoldFromGrip(axes, Grip{});
        CHECK(nearM(none.r, math::Mat3{}) && Near(none.t, { 0, 0, 0 }));
    }
    // facing the anchor at heading 0: right is east, forward is north, up is up
    CHECK(Near(TrackToGame(math::Vec3{ 1, 0, 0 }, 0, 0), { 1, 0, 0 }));
    CHECK(Near(TrackToGame(math::Vec3{ 0, 0, -1 }, 0, 0), { 0, 1, 0 }));
    CHECK(Near(TrackToGame(math::Vec3{ 0, 1, 0 }, 0, 0), { 0, 0, 1 }));
    for (const float yaw : { 0.0f, 0.7f, -2.1f }) {
        for (const float heading : { 0.0f, 1.3f, -0.4f }) {
            const math::Vec3 v{ 0.3f, -1.2f, 2.5f };
            CHECK(Near(GameToTrack(TrackToGame(v, yaw, heading), yaw, heading), v));
            CHECK(Near(TrackToGame(GameToTrack(v, yaw, heading), yaw, heading), v));
        }
    }
    {
        const auto near = FacingEye({ 0, 0, -1 }, { 0, 0, 0 }, 1.0f);
        const auto far = FacingEye({ 0, 0, -10 }, { 0, 0, 0 }, 1.0f);
        CHECK(Near(math::Cross(near.right, near.up), { 0, 0, 1 }));
        CHECK(std::fabs(far.width / near.width - 10.0f) < 1e-3f);
        CHECK(std::fabs(near.width - 0.017453f) < 1e-4f);
        const auto above = FacingEye({ 0, -5, 0 }, { 0, 0, 0 }, 1.0f);   // straight down at it
        CHECK(Near(math::Cross(above.right, above.up), { 0, 1, 0 }));
    }
    {
        const auto level = FromHeadCm({ 0, 1.6f, 0 }, math::Mat3{}, { 0.2f, 1.5f, -0.3f });
        CHECK(Near(level.right, 20) && Near(level.up, -10) && Near(level.forward, 30));
        const auto turned = FromHeadCm({ 0, 1.6f, 0 }, math::RotY(math::Rad(90)), { -0.3f, 1.6f, 0 });   // left of where it started is ahead of it now
        CHECK(Near(turned.forward, 30) && Near(turned.right, 0) && Near(turned.up, 0));
    }
    {
        const math::Vec3 head{ 0, 1.6f, 0 }, point{ 0.15f, 1.65f, 0.2f };
        for (const float pitch : { -60.0f, -40.0f, 0.0f, 30.0f }) {
            const auto l = FromHeadLevelCm(head, math::RotX(math::Rad(pitch)), point);
            CHECK(Near(l.right, 15) && Near(l.up, 5) && Near(l.forward, -20));
        }
        const auto tilted = FromHeadCm(head, math::RotX(math::Rad(-40)), point);
        CHECK(!Near(tilted.up, 5) && !Near(tilted.forward, -20));
        const auto turned = FromHeadLevelCm(head, math::Mul(math::RotY(math::Rad(90)), math::RotX(math::Rad(-40))), { 0.2f, 1.65f, -0.15f });
        CHECK(Near(turned.right, 15) && Near(turned.up, 5) && Near(turned.forward, -20));
    }
    // heading 90 is east: forward in the room is east in the game
    CHECK(Near(TrackToGame(math::Vec3{ 0, 0, -1 }, 0, math::Rad(90)), { 1, 0, 0 }));
    CHECK(Near(TrackToGame(math::Vec3{ 1, 0, 0 }, math::Rad(90), 0), { 0, 1, 0 }));
    // the hands must map as the head does: a forward through GazeOf matches a direct map
    {
        const auto m = TrackToGame(math::Mat3{}, math::Rad(30), math::Rad(50));
        const auto g = math::GazeOf(math::Mul(math::RotY(math::Rad(30)), math::Mat3{}));
        CHECK(Near(math::Column(m, 2), math::Scale(math::Mul(math::RotZ(-math::Rad(50)), g.forward), -1)));
    }

    {
        Xform a; a.r = math::RotZ(math::Rad(30)); a.t = { 1, 2, 3 }; a.s = 2;
        Xform b; b.r = FromEulerDegrees(10, 20, 30); b.t = { -4, 5, 6 };
        const auto c = Compose(a, b);
        CHECK(Near(Apply(c, { 1, 1, 1 }), Apply(a, Apply(b, { 1, 1, 1 }))));
        const auto i = Inverse(a);
        CHECK(Near(Apply(i, Apply(a, { 7, 8, 9 })), { 7, 8, 9 }));
    }

    {
        const math::Vec3 shoulder{ 0, 0, 0 }, hand{ 30, 0, 0 };
        const auto e = SolveElbow(shoulder, hand, 25, 18, { 0, 0, -1 });
        CHECK(Near(math::Length(math::Sub(e, shoulder)), 25));
        CHECK(Near(math::Length(math::Sub(e, hand)), 18));
        CHECK(e.z < 0 && Near(e.y, 0));
    }
    {
        const auto e = SolveElbow({ 0, 0, 0 }, { 100, 0, 0 }, 25, 18, { 0, 0, -1 });
        CHECK(Near(e, { 25, 0, 0 }, 0.5f));
    }
    {
        const auto e = SolveElbow({ 0, 0, 0 }, { 30, 0, 0 }, 25, 18, { 1, 0, 0 });
        CHECK(Near(math::Length(e), 25));
    }

    {
        const math::Mat3 a = FromEulerDegrees(0, 0, 0);
        const auto rolled = RollX(a, math::Rad(40));
        CHECK(Near(math::Column(rolled, 0), { 1, 0, 0 }));
        CHECK(Near(math::Dot(math::Column(rolled, 1), { 0, 1, 0 }), std::cos(math::Rad(40))));
        CHECK(Near(math::Deg(RollBetween(a, rolled, 1)), 40, 0.01f));
        CHECK(Near(math::Deg(RollBetween(a, rolled, 2)), 40, 0.01f));
        CHECK(Near(RollBetween(rolled, RollX(rolled, 0.3f), 1), 0.3f));
    }

    {
        auto a = AnglesFor({ 0, 1, 0 });
        CHECK(Near(a.z, 0) && Near(a.x, 0));
        a = AnglesFor({ 1, 0, 0 });
        CHECK(Near(math::Deg(a.z), 90));
        a = AnglesFor({ 0, 1, 1 });   // up 45: x is negative
        CHECK(Near(math::Deg(a.x), -45));
        a = AnglesFor({ 0, 0, -3 });  // straight down: no heading to speak of
        CHECK(Near(math::Deg(a.x), 90) && Near(a.z, 0));
    }

    {
        const auto kicked = KickOf(1.0f, 90.0f, 2.0f);
        CHECK(Near(m::Mul(kicked.r, m::Vec3{ 0, 1, 0 }), { 0, 0, 1 }));
        CHECK(Near(kicked.t, { 0, -2, 0 }));
        const auto half = KickOf(0.5f, 90.0f, 2.0f);
        CHECK(Near(half.t, { 0, -1, 0 }));
        const auto none = KickOf(0.0f, 90.0f, 2.0f);
        CHECK(Near(m::Mul(none.r, m::Vec3{ 0, 1, 0 }), { 0, 1, 0 }));
        CHECK(Near(StepKick(0.0f, 1.0f, 2.0f, 0.0f, 0.1f), 1.0f));
        CHECK(Near(StepKick(1.0f, 0.0f, 2.0f, 0.1f, 0.1f), std::exp(-1.0f)));
        CHECK(Near(StepKick(1.9f, 1.0f, 2.0f, 0.0f, 0.1f), 2.0f));
        CHECK(Near(StepKick(1.0f, 0.0f, 2.0f, 0.1f, 0.0f), 0.0f));
        const m::Vec3 wrist{ 2, -6, -3 };
        const auto about = KickAbout(kicked, wrist);
        CHECK(Near(Apply(about, wrist), m::Add(wrist, kicked.t)));
        CHECK(Near(about.r.m[0][0], kicked.r.m[0][0]) && Near(m::Mul(about.r, m::Vec3{ 0, 1, 0 }), { 0, 0, 1 }));
        CHECK(Near(KickAbout(kicked, {}).t, kicked.t));
    }

    {
        Grip g{ -38.5f, 1.25f, -3, 0.01f, 0.02f, -0.03f };
        Grip back;
        CHECK(GripFromText(GripText(g), back));
        CHECK(Near(back.pitch, g.pitch) && Near(back.yaw, g.yaw) && Near(back.roll, g.roll) && Near(back.right, g.right) && Near(back.up, g.up) && Near(back.back, g.back));
        Grip kept{ 1, 2, 3, 4, 5, 6 };
        CHECK(!GripFromText("1,2,3", kept));
        CHECK(Near(kept.back, 6));
        std::uint32_t id = 0;
        CHECK(FormIdFromNodeName("Weapon  (00004822)", id) && id == 0x4822);
        CHECK(FormIdFromNodeName("Weapon  (0A00FfA1)", id) && id == 0x0A00FFA1);
        CHECK(!FormIdFromNodeName("Weapon", id));
        CHECK(!FormIdFromNodeName("Weapon (123)", id));
        CHECK(!FormIdFromNodeName("Weapon (0000XY22)", id));
        CHECK(WeaponKey("Fallout4.esm", 0x4822) == "fallout4.esm|004822");
        const Grip a = AdjustGrip({}, 0.5f, 1, 1, 1, false, 0.5f, 10, 0.1f);
        CHECK(Near(a.yaw, -5) && Near(a.pitch, 5) && Near(a.up, 0.05f) && Near(a.right, 0.025f) && Near(a.roll, 0) && Near(a.back, 0));
        const Grip b = AdjustGrip({}, 0, 1, 1, 1, true, 0.5f, 10, 0.1f);
        CHECK(Near(b.roll, 5) && Near(b.back, -0.05f) && Near(b.yaw, 0) && Near(b.pitch, 0) && Near(b.up, 0));

        // near yaw 90 a pitch and a roll must stay different turns, where adding angles would make them alike
        const auto turnOf = [](const Grip& g) { return FromEulerDegrees(g.pitch, g.yaw, g.roll); };
        const auto angleBetween = [](const math::Mat3& p, const math::Mat3& q, math::Vec3& axis) {
            const math::Mat3 d = math::Mul(q, math::Transpose(p));
            const float c = std::clamp((d.m[0][0] + d.m[1][1] + d.m[2][2] - 1) * 0.5f, -1.0f, 1.0f);
            axis = math::Normalized({ d.m[2][1] - d.m[1][2], d.m[0][2] - d.m[2][0], d.m[1][0] - d.m[0][1] });
            return math::Deg(std::acos(c));
        };
        const Grip held{ -56.45f, -89.9f, 89.59f, 0.006f, -0.2059f, -0.0782f };
        const Grip same = TurnedGrip(held, Grip{});
        math::Vec3 axis;
        CHECK(Near(angleBetween(turnOf(held), turnOf(same), axis), 0, 0.05f) && Near(same.right, held.right) && Near(same.up, held.up) && Near(same.back, held.back));
        const Grip moved = TurnedGrip(Grip{}, a);
        CHECK(Near(angleBetween(turnOf(a), turnOf(moved), axis), 0, 0.05f) && Near(moved.up, 0.05f) && Near(moved.right, 0.025f));
        Grip pitch{}, roll{};
        pitch.pitch = 10;
        roll.roll = 10;
        CHECK(Near(angleBetween(turnOf(held), turnOf(TurnedGrip(held, pitch)), axis), 10, 0.05f) && Near(std::fabs(axis.x), 1, 1e-3f));
        CHECK(Near(angleBetween(turnOf(held), turnOf(TurnedGrip(held, roll)), axis), 10, 0.05f) && Near(std::fabs(axis.z), 1, 1e-3f));

        const GripHold hold{ FromEulerDegrees(90.98f, -6.04f, -179.07f), { 4.51f, -2.63f, 31.75f } };
        const math::Mat3 c = FromEulerDegrees(-40, 15, 70);
        const GripHold none = TurnedInHand(hold, c, 0, 0, 0, kFistOnHand);
        CHECK(Near(angleBetween(hold.r, none.r, axis), 0, 0.05f) && Near(none.t, hold.t));
        const GripHold onPivot{ math::Mat3{}, kFistOnHand };
        CHECK(Near(TurnedInHand(onPivot, c, 30, -20, 45, kFistOnHand).t, kFistOnHand));
        const math::Vec3 upInBone = math::Mul(c, math::Vec3{ 0, 1, 0 }), backInBone = math::Mul(c, math::Vec3{ 0, 0, 1 });
        const GripHold above{ math::Mat3{}, math::Add(kFistOnHand, math::Scale(upInBone, 10)) };
        const GripHold tipped = TurnedInHand(above, c, 90, 0, 0, kFistOnHand);
        CHECK(Near(tipped.t, math::Add(kFistOnHand, math::Scale(backInBone, 10)), 1e-3f));
        CHECK(Near(angleBetween(hold.r, TurnedInHand(hold, c, 0, 0, 25, kFistOnHand).r, axis), 25, 0.05f));
        CHECK(Near(std::fabs(math::Dot(axis, math::Mul(c, math::Vec3{ 0, 0, 1 }))), 1, 1e-3f));   // a roll turns about the controller's length
    }
    {
        const char* file =
            "; NGVR's saved grips\r\n"
            "stray=1\r\n"
            "[Fallout4.esm|004822]\r\n"
            "; 10mm\r\n"
            "sGrip=1.00,2.00,3.00,0.0100,0.0200,0.0300\r\n"
            "sMagazine=4.00,5.00,6.00,0.0400,0.0500,0.0600\r\n"
            "sMagazineRight=7.00,8.00,9.00,0.0700,0.0800,0.0900\r\n"
            "  SMAGAZINEFINGERS = 0.10,0.20 ; posed in magpose\r\n"
            "; sMagazineFingersRight=0.5\r\n"
            "sRound=1,2,3,4,5,6\r\n"
            "sBreech=CylinderNode|0,1,0,-60\r\n"
            "\r\n"
            "[fallout4.esm|0df42e]\r\n"
            "; Combat Rifle\r\n"
            "sMagazineFingersRight=0.30\r\n";
        const auto kept = KeptGripFileLines(file);
        CHECK(kept.size() == 2);
        const auto& pistol = kept.at("fallout4.esm|004822");
        CHECK(pistol.size() == 2);
        CHECK(pistol[0] == "sMagazineRight=7.00,8.00,9.00,0.0700,0.0800,0.0900");   // in the file's order, without the '\r'
        CHECK(pistol[1] == "SMAGAZINEFINGERS = 0.10,0.20 ; posed in magpose");     // as written: its case, its comment
        const auto& rifle = kept.at("fallout4.esm|0df42e");                         // a section with only another tool's key
        CHECK(rifle.size() == 1 && rifle[0] == "sMagazineFingersRight=0.30");
        CHECK(KeptGripFileLines("[a|000001]\nsGrip=1,2,3,4,5,6\nsMagazine=1,2,3,4,5,6\n").empty());   // only the writer's own keys
        CHECK(KeptGripFileLines("").empty());
        CHECK(KeptGripFileLines("[a|000001]\nx=1").at("a|000001").at(0) == "x=1");   // no line break at the end
        // a magazine mod's key carries its plugin|id, so it isn't the gun's own sMagazine
        const auto drum = KeptGripFileLines("[fallout4.esm|00463f]\r\nsMagazine=1,2,3,4,5,6\r\nsMagazine.fallout4.esm|18896f=7,8,9,0.1,0.2,0.3\r\n"
                                            "sMagazineFingersRight.fallout4.esm|18896f=0.5\r\n");
        CHECK(drum.at("fallout4.esm|00463f").size() == 2);
        CHECK(drum.at("fallout4.esm|00463f")[0] == "sMagazine.fallout4.esm|18896f=7,8,9,0.1,0.2,0.3");
    }

    {
        CHECK(std::fabs(StepCurl(0, 1, 0.1f, 0.01f) - 0.1f) < 1e-4f);
        CHECK(std::fabs(StepCurl(0.95f, 1, 0.1f, 0.01f) - 1) < 1e-4f);
        CHECK(std::fabs(StepCurl(1, 0, 0.1f, 0.01f) - 0.9f) < 1e-4f);
        CHECK(std::fabs(StepCurl(0, 1, 0, 0.01f) - 1) < 1e-4f);
        CHECK(FingerCurl(0, false, 0.35f) == 0);
        CHECK(std::fabs(FingerCurl(0, true, 0.35f) - 0.35f) < 1e-4f);
        CHECK(std::fabs(FingerCurl(0.05f, false, 0.35f) - 0.35f) < 1e-4f);
        CHECK(std::fabs(FingerCurl(1, false, 0.35f) - 1) < 1e-4f);
        CHECK(std::fabs(FingerCurl(0.5f, true, 0.35f) - 0.675f) < 1e-4f);
        CHECK(ThumbCurl(false, false, false, 0.7f, 0.2f, 0.4f) == 0);
        CHECK(ThumbCurl(true, true, true, 0.7f, 0.2f, 0.4f) == 0.7f);
        CHECK(ThumbCurl(false, true, true, 0.7f, 0.2f, 0.4f) == 0.2f);
        CHECK(ThumbCurl(false, false, true, 0.7f, 0.2f, 0.4f) == 0.4f);
        for (int side = 0; side < 2; ++side) for (int f = 0; f < 5; ++f) for (int j = 0; j < 3; ++j) {
            const auto& pose = kFingerPoses[side][f][j];
            for (const float* rows : { pose.closed, pose.open }) for (int r = 0; r < 3; ++r) {
                const float length = rows[r * 3] * rows[r * 3] + rows[r * 3 + 1] * rows[r * 3 + 1] + rows[r * 3 + 2] * rows[r * 3 + 2];
                CHECK(std::fabs(length - 1) < 0.01f);
            }
            float difference = 0;
            for (int i = 0; i < 9; ++i) difference += std::fabs(pose.closed[i] - pose.open[i]);
            CHECK(difference > 0.01f);
        }
    }
    {
        Xform frame;
        frame.t = { 100, 0, 0 };
        TwoHandSettings s;
        s.seconds = 0;
        TwoHand two;
        const m::Vec3 a{ 0, 0, -20 }, b{ 0, 0, 40 };
        CHECK(Near(OnLine(frame, a, b, { 103, 0, 10 }).away, 3.0f));
        CHECK(Near(OnLine(frame, a, b, { 103, 0, 10 }).on, m::Vec3{ 0, 0, 10 }));
        CHECK(Near(OnLine(frame, a, b, { 100, 0, 60 }).on, m::Vec3{ 0, 0, 40 }));   // past the end: the end
        StepTwoHandOnLine(two, true, frame, a, b, { 101, 0, -2 }, 5, 0.01f, s);
        CHECK(!two.on);
        StepTwoHandOnLine(two, false, frame, a, b, { 101, 0, -15 }, 5, 0.01f, s);
        StepTwoHandOnLine(two, true, frame, a, b, { 101, 0, -15 }, 5, 0.01f, s);
        CHECK(two.on);
        CHECK(Near(two.held, m::Vec3{ 0, 0, -15 }));
        const m::Vec3 palm{ 100, -15, 0 };
        const Xform held = HeldByTwo(frame, two, palm);
        CHECK(Near(held.t, frame.t));
        CHECK(Near(m::Normalized(m::Mul(held.r, two.held)), m::Vec3{ 0, -1, 0 }));
        two = {};
        StepTwoHandOnLine(two, true, frame, a, b, { 120, 0, 10 }, 5, 0.01f, s);
        CHECK(!two.on);
    }
    {
        LaserHide h;
        CHECK(!StepLaserHide(h, false, 3));
        CHECK(StepLaserHide(h, true, 3));
        CHECK(StepLaserHide(h, false, 3) && StepLaserHide(h, false, 3));
        CHECK(StepLaserHide(h, true, 3));   // a frame read mid-update, then the laser again: still hidden, the count starts over
        CHECK(StepLaserHide(h, false, 3) && StepLaserHide(h, false, 3));
        CHECK(!StepLaserHide(h, false, 3));
        CHECK(!StepLaserHide(h, false, 3));
    }
    {
        Xform gun;
        TwoHandSettings s;
        s.seconds = 0;
        TwoHand two;
        StepTwoHand(two, true, gun, 40, { 20, 20, 0 }, 0.01f, s);
        CHECK(!two.on);
        // already held doesn't count: the grip has to be pressed in reach
        StepTwoHand(two, true, gun, 40, { 2, 20, 0 }, 0.01f, s);
        CHECK(!two.on);
        StepTwoHand(two, false, gun, 40, { 2, 20, 0 }, 0.01f, s);
        StepTwoHand(two, true, gun, 40, { 2, 20, 0 }, 0.01f, s);
        CHECK(two.on);
        CHECK(Near(two.weight, 1.0f));
        CHECK(Near(two.held, m::Vec3{ 0, 20, 0 }));
        const m::Vec3 palm{ 20, 20, 0 };
        const Xform held = HeldByTwo(gun, two, palm);
        CHECK(Near(held.t, gun.t));
        CHECK(Near(m::Column(held.r, 1), m::Normalized(palm)));
        CHECK(Near(m::Column(held.r, 2), m::Vec3{ 0, 0, 1 }));
        {
            const m::Vec3 wrist{ 0, -7, -3 };
            const Xform turned = HeldByTwo(gun, two, palm, wrist);
            CHECK(Near(Apply(turned, wrist), wrist));
            CHECK(Near(m::Normalized(m::Sub(Apply(turned, two.held), wrist)), m::Normalized(m::Sub(palm, wrist))));
            CHECK(!Near(turned.t, gun.t));   // the origin swung round the wrist
            TwoHand half = two;
            half.weight = 0.5f;
            CHECK(Near(Apply(HeldByTwo(gun, half, palm, wrist), wrist), wrist));
            Xform moved;
            moved.t = { 10, -4, 30 };
            moved.r = FromEulerDegrees(10, 30, -20);
            const m::Vec3 palmThere = Apply(moved, m::Vec3{ 12, 20, 4 });
            const Xform there = HeldByTwo(moved, two, palmThere, wrist);
            CHECK(Near(Apply(there, wrist), Apply(moved, wrist)));
            CHECK(Near(m::Normalized(m::Sub(Apply(there, two.held), Apply(there, wrist))), m::Normalized(m::Sub(palmThere, Apply(moved, wrist)))));
        }
        // the Steyr AUG's animation draws the hand 14 units off a pistol's place, on either hand
        for (int side = 0; side < 2; ++side) {
            Xform pistol;   // the hand bone on the gun as a pistol has it (Hands.cpp HandOnGun), and the AUG's animation's
            pistol.t = { 2.10f, -6.39f, -3.13f };
            pistol.r = FromEulerDegrees(0, 0, 90);
            Xform drawn;
            drawn.t = { 1.0f, 4.0f, 6.4f };
            drawn.r = FromEulerDegrees(15, -5, 80);
            if (side == 0) { pistol = MirrorHandOnGun(pistol); drawn = MirrorHandOnGun(drawn); }
            const m::Vec3 move = WristMove(pistol, drawn);
            CHECK(Near(m::Length(move), 14.14f, 0.05f));
            Xform step;
            step.t = move;
            for (const float turn : { 0.0f, 35.0f, -70.0f }) {
                Xform controller;
                controller.t = { 30, 5, -12 };
                controller.r = FromEulerDegrees(turn, turn * 0.5f, -turn);
                const Xform gunAt = Compose(controller, step);
                CHECK(Near(Compose(gunAt, drawn).t, Compose(controller, pistol).t));
                TwoHand on = two;
                const Xform both = HeldByTwo(gunAt, on, Apply(gunAt, m::Vec3{ 8, 30, -2 }), m::Sub(pistol.t, move));
                CHECK(Near(Compose(both, drawn).t, Compose(controller, pistol).t));
                CHECK(Near(Compose(Compose(gunAt, KickAbout(KickOf(1.0f, 4.0f, 0.0f), m::Sub(pistol.t, move))), drawn).t, Compose(controller, pistol).t));
            }
        }
        // 14.1 back along the barrel, as the AUG; turned about the gun point it must aim as an unmoved gun
        for (const float turn : { 0.0f, 35.0f, -70.0f }) {
            Xform controller;
            controller.t = { 30, 5, -12 };
            controller.r = FromEulerDegrees(turn, turn * 0.5f, -turn);
            Xform step;
            step.t = { 0, -14.1f, 0 };
            const Xform moved = Compose(controller, step);
            TwoHand far = two;
            far.held = { 0, 30, 0 };   // taken 30 along the moved gun: 15.9 ahead of the point
            const m::Vec3 palmThere = Apply(controller, m::Vec3{ 4, 18, -9 });
            const Xform about = HeldByTwo(moved, far, palmThere, m::Scale(step.t, -1.0f));
            TwoHand near = two;
            near.held = { 0, 15.9f, 0 };
            const Xform before = HeldByTwo(controller, near, palmThere);
            CHECK(Near(m::Column(about.r, 1), m::Column(before.r, 1)));
            CHECK(Near(Apply(about, m::Scale(step.t, -1.0f)), controller.t));   // the point stays
            CHECK(Near(m::Normalized(m::Sub(palmThere, controller.t)), m::Column(about.r, 1)));
        }
        {
            TwoHand fixed;
            const GripPlace place{ { -20.7f, 1.8f, 0.7f }, { -20.7f, 1.8f, 0.7f } };
            StepTwoHand(fixed, true, gun, 40, { -18, 4, 0 }, 0.01f, s);
            CHECK(!fixed.on);   // no place given: off the line and no box
            fixed = {};
            StepTwoHand(fixed, true, gun, 40, { -18, 4, 0 }, 0.01f, s, nullptr, &place);
            CHECK(fixed.on);
            CHECK(fixed.atPlace);
            CHECK(Near(fixed.held, place.a));
            fixed = {};
            StepTwoHand(fixed, true, gun, 40, { -20.7f, 14, 0.7f }, 0.01f, s, nullptr, &place);   // 12.2 from it, past reach
            CHECK(!fixed.on);
            fixed = {};
            StepTwoHand(fixed, true, gun, 40, { 2, 20, 0 }, 0.01f, s, nullptr, &place);           // the barrel's line still takes hold
            CHECK(fixed.on);
            CHECK(!fixed.atPlace);
            CHECK(Near(fixed.held, m::Vec3{ 0, 20, 0 }));
            // a stretch, the Minigun's handle: the palm takes hold at its nearest point
            const GripPlace handle{ { -20.7f, 1.8f, 0.7f }, { -20.7f, 11.8f, 0.7f } };
            fixed = {};
            StepTwoHand(fixed, true, gun, 40, { -20.7f, 11.0f, 8.7f }, 0.01f, s, nullptr, &handle);
            CHECK(fixed.on);
            CHECK(fixed.atPlace);
            CHECK(Near(fixed.held, m::Vec3{ -20.7f, 11.0f, 0.7f }));
            fixed = {};
            StepTwoHand(fixed, true, gun, 40, { -20.7f, 30.0f, 0.7f }, 0.01f, s, nullptr, &handle);   // 18.2 past its front end
            CHECK(!fixed.on);
        }
        StepTwoHand(two, true, gun, 40, { 0, 100, 0 }, 0.01f, s);
        CHECK(!two.on);
        CHECK(Near(two.weight, 0.0f));
        CHECK(Near(HeldByTwo(gun, two, palm).r.m[0][0], gun.r.m[0][0]));
        two = {};
        StepTwoHand(two, true, gun, 40, { 2, 20, 0 }, 0.01f, s);
        CHECK(two.on);
        StepTwoHand(two, false, gun, 40, { 2, 20, 0 }, 0.01f, s);
        CHECK(!two.on);
        s.toggle = true;
        two = {};
        StepTwoHand(two, true, gun, 40, { 2, 20, 0 }, 0.01f, s);
        StepTwoHand(two, false, gun, 40, { 2, 20, 0 }, 0.01f, s);
        CHECK(two.on);
        StepTwoHand(two, true, gun, 40, { 2, 20, 0 }, 0.01f, s);
        CHECK(!two.on);
        // halfway through its swing the gun is halfway round
        s.toggle = false; s.seconds = 0.1f;
        two = {};
        StepTwoHand(two, true, gun, 40, { 2, 20, 0 }, 0.05f, s);
        CHECK(Near(two.weight, 0.5f));
        const m::Vec3 half = m::Column(HeldByTwo(gun, two, { 20, 20, 0 }).r, 1);
        CHECK(Near(half, m::Vec3{ std::sin(3.14159265f / 8), std::cos(3.14159265f / 8), 0 }));
    }
    {
        // a Junk Jet's box as the user's log measured it, round a barrel down its middle
        Xform gun;
        TwoHandSettings s;
        s.seconds = 0;
        const HeldBounds box{ { -20.3f, 4.9f, -22.1f }, { 20.4f, 80.0f, 20.0f } };
        CHECK(Near(OffBox(gun, box, { 0, 40, 0 }), 0.0f));
        CHECK(Near(OffBox(gun, box, { -26.3f, 40, 0 }), 6.0f));
        CHECK(Near(OffBox(gun, box, { -24.3f, 40, 23.0f }), 5.0f));
        // 26 from the barrel: out of the line's reach, in the box's
        const m::Vec3 side{ -26, 40, 0 };
        TwoHand two;
        StepTwoHand(two, false, gun, 75, side, 0.01f, s);
        StepTwoHand(two, true, gun, 75, side, 0.01f, s);
        CHECK(!two.on);
        two = {};
        StepTwoHand(two, false, gun, 75, side, 0.01f, s, &box);
        StepTwoHand(two, true, gun, 75, side, 0.01f, s, &box);
        CHECK(two.on);
        CHECK(Near(two.held, side));
        CHECK(Near(HeldByTwo(gun, two, side).r.m[0][0], 1.0f));
        CHECK(Near(m::Column(HeldByTwo(gun, two, side).r, 1), m::Vec3{ 0, 1, 0 }));
        const m::Vec3 up{ -26, 40, 10 };
        CHECK(m::Column(HeldByTwo(gun, two, up).r, 1).z > 0.1f);
        two = {};
        StepTwoHand(two, false, gun, 75, { -40, 40, 0 }, 0.01f, s, &box);
        StepTwoHand(two, true, gun, 75, { -40, 40, 0 }, 0.01f, s, &box);
        CHECK(!two.on);
        two = {};
        StepTwoHand(two, false, gun, 75, { -18, 3, 0 }, 0.01f, s, &box);
        StepTwoHand(two, true, gun, 75, { -18, 3, 0 }, 0.01f, s, &box);
        CHECK(!two.on);
        two = {};
        StepTwoHand(two, false, gun, 75, { 2, 30, 0 }, 0.01f, s, &box);
        StepTwoHand(two, true, gun, 75, { 2, 30, 0 }, 0.01f, s, &box);
        CHECK(two.on);
        CHECK(Near(two.held, m::Vec3{ 0, 30, 0 }));
    }

    {
        Xform a;
        a.t = { 0, 0, 0 };
        Xform b;
        b.t = { 10, -4, 2 };
        b.r = m::RotZ(m::Rad(90));
        b.s = 2;
        const Xform at0 = Blend(a, b, 0), at1 = Blend(a, b, 1), mid = Blend(a, b, 0.5f);
        CHECK(Near(at0.t, a.t) && Near(at1.t, b.t) && Near(m::Column(at1.r, 0), m::Column(b.r, 0)));
        CHECK(Near(mid.t, m::Vec3{ 5, -2, 1 }) && std::fabs(mid.s - 1.5f) < 1e-5f);
        CHECK(Near(m::Column(mid.r, 0), m::Column(m::RotZ(m::Rad(45)), 0)));
        Xform fore;
        fore.t = { 0, 20, -4 };
        CHECK(OnTheGun(fore, 40, 15));
        Xform away;
        away.t = { 30, 10, 0 };
        CHECK(!OnTheGun(away, 40, 15));
    }
    {
        KeptHold kept;
        Xform far;
        far.t = { 190, -50, 10 };
        CHECK(Near(NearHold(far, kept, 15, 0.2f, 0.011f).t, far.t) && !kept.have);   // nothing near yet: the animation's, whatever it is
        Xform near;
        near.t = { 6.39f, -2.10f, -3.13f };   // the 10mm's, from the log
        CHECK(Near(NearHold(near, kept, 15, 0.2f, 0.011f).t, near.t) && kept.have);   // never far: no going over
        CHECK(Near(NearHold(far, kept, 15, 0.2f, 0.011f).t, near.t));
        Xform back;
        back.t = { 12.39f, -2.10f, -3.13f };
        const Xform first = NearHold(back, kept, 15, 0.2f, 0.011f);
        CHECK(first.t.x > near.t.x && first.t.x < near.t.x + 0.1f);
        for (int i = 0; i < 16; ++i) NearHold(back, kept, 15, 0.2f, 0.011f);
        CHECK(!Near(NearHold(back, kept, 15, 0.2f, 0.011f).t, back.t));   // 18 frames: 0.198 s
        CHECK(Near(NearHold(back, kept, 15, 0.2f, 0.011f).t, back.t));
        NearHold(far, kept, 15, 0.2f, 0.011f);
        const Xform midway = NearHold(near, kept, 15, 0.2f, 0.1f);
        NearHold(far, kept, 15, 0.2f, 0.011f);
        CHECK(Near(kept.hold.t, midway.t) && Near(NearHold(far, kept, 15, 0.2f, 0.011f).t, midway.t));
        CHECK(Near(NearHold(back, kept, 15, 0, 0.011f).t, back.t));   // no ease: at once
        Xform edge;
        edge.t = { 15, 0, 0 };
        CHECK(Near(NearHold(edge, kept, 15, 0, 0.011f).t, edge.t) && Near(kept.hold.t, edge.t));   // at the limit still counts
        CHECK(Near(NearHold(far, kept, 0, 0.2f, 0.011f).t, far.t) && Near(kept.hold.t, far.t));   // off: the live one, kept for a_keep
        KeptHold shot;
        CHECK(Near(NearHold(near, shot, 0, 0.2f, 0.011f).t, near.t));   // off, nothing kept yet
        CHECK(Near(NearHold(back, shot, 0, 0.2f, 0.011f, true).t, near.t));
        CHECK(Near(NearHold(back, shot, 0, 0.2f, 0.011f, true).t, near.t));
        const Xform after = NearHold(back, shot, 0, 0.2f, 0.011f);
        CHECK(after.t.x > near.t.x && after.t.x < near.t.x + 0.1f);
        for (int i = 0; i < 17; ++i) NearHold(back, shot, 0, 0.2f, 0.011f);
        CHECK(Near(NearHold(back, shot, 0, 0.2f, 0.011f).t, back.t));
        CHECK(Near(NearHold(far, shot, 0, 0.2f, 0.011f).t, far.t));   // off again once over: the live one at once
        KeptHold none;
        CHECK(Near(NearHold(back, none, 0, 0.2f, 0.011f, true).t, back.t));   // nothing kept: the live one
        CHECK(Near(NearHold(back, kept, 15, 0.2f, 0.011f, true).t, kept.hold.t));   // on with fGunHoldMostUnits too
    }
    {
        Carry c;
        CHECK(StepCarry(c, true, false, true, false, 0.01f, 0.08f) == CarryStep::kNone && !c.on);   // one hand on it: nothing
        CHECK(StepCarry(c, true, true, true, false, 0.01f, 0.08f) == CarryStep::kNone);             // held already, not a press
        CHECK(StepCarry(c, true, true, false, false, 0.01f, 0.08f) == CarryStep::kNone);
        CHECK(StepCarry(c, false, true, true, false, 0.01f, 0.08f) == CarryStep::kNone && !c.on);   // off
        StepCarry(c, true, true, false, false, 0.01f, 0.08f);
        CHECK(StepCarry(c, true, true, true, false, 0.01f, 0.08f) == CarryStep::kTaken && c.on);
        CHECK(StepCarry(c, true, true, true, true, 0.01f, 0.08f) == CarryStep::kHeld);              // the same press, still held
        CHECK(StepCarry(c, true, true, false, true, 0.01f, 0.08f) == CarryStep::kHeld);
        CHECK(StepCarry(c, true, true, true, false, 0.01f, 0.08f) == CarryStep::kHeld && c.on);     // pressed away from the grip: a bolt, say
        StepCarry(c, true, true, false, false, 0.01f, 0.08f);
        CHECK(StepCarry(c, true, true, true, true, 0.01f, 0.08f) == CarryStep::kRetaken && !c.on && Near(c.back, 0));
        CHECK(StepCarry(c, true, true, true, true, 0.04f, 0.08f) == CarryStep::kNone && Near(c.back, 0.5f));
        StepCarry(c, true, true, false, false, 0.1f, 0.08f);
        CHECK(Near(c.back, 1));
        StepCarry(c, true, true, true, false, 0.01f, 0.08f);
        CHECK(c.on && StepCarry(c, true, false, true, false, 0.01f, 0.08f) == CarryStep::kLetGo && !c.on && Near(c.back, 0));   // the other hand let go
        StepCarry(c, true, true, false, false, 0.2f, 0.08f);
        StepCarry(c, true, true, true, false, 0.01f, 0.08f);
        CHECK(c.on && StepCarry(c, false, true, true, false, 0.01f, 0.08f) == CarryStep::kLetGo);   // turned off while carried

        Xform gun;
        gun.t = { 100, 0, 0 };
        gun.r = ngvr::math::FromColumns({ 0, 1, 0 }, { -1, 0, 0 }, { 0, 0, 1 });   // the gun's x along the world's y
        const Vec3 grip{ 0, -2, -3 };   // on the gun; in the world (102, 0, -3)
        CHECK(InRetake(gun, grip, { 102, 0, -3 }, 10, 3));
        CHECK(InRetake(gun, grip, { 102, 9.5f, -3 }, 10, 3) && InRetake(gun, grip, { 102, -9.5f, -3 }, 10, 3));   // out to either side
        CHECK(!InRetake(gun, grip, { 102, 10.5f, -3 }, 10, 3));   // past the reach
        CHECK(InRetake(gun, grip, { 104.9f, 5, -3 }, 10, 3) && !InRetake(gun, grip, { 105.1f, 5, -3 }, 10, 3));   // off the line
        CHECK(!InRetake(gun, grip, { 102, 0, 0.5f }, 10, 3));

        Xform off;
        off.t = { 10, 20, 30 };
        Carry k;
        k.on = true;
        k.gunInOff.t = { 1, 2, 3 };
        CHECK(Near(CarriedGun(gun, off, k).t, Vec3{ 11, 22, 33 }));
        k.on = false;
        k.back = 0;
        CHECK(Near(CarriedGun(gun, off, k).t, Vec3{ 11, 22, 33 }));
        k.back = 0.5f;
        CHECK(Near(CarriedGun(gun, off, k).t, Vec3{ 55.5f, 11, 16.5f }));
        k.back = 1;
        CHECK(Near(CarriedGun(gun, off, k).t, gun.t));
    }
    {   // a tape 8 units across put on one 2 across: a quarter the size
        const Mat3 r = math::FromColumns({ 0, 1, 0 }, { -1, 0, 0 }, { 0, 0, 1 });
        const Vec3 middle{ 1, 0, 0 }, at{ 5, 5, 5 };
        const Xform fit = FitInto(r, middle, 4, at, 1);
        CHECK(std::fabs(fit.s - 0.25f) < 1e-5f);
        CHECK(Near(Apply(fit, middle), at));
        CHECK(Near(Apply(fit, Vec3{ 1, 4, 0 }), Vec3{ 4, 5, 5 }));   // 4 along its +y is 1 along the frame's -x
        CHECK(FitInto(r, middle, 0, at, 1).s == 1.0f);
    }
    {
        std::array<Vec3, 3> joints{ Vec3{ 0, 0, 0 }, Vec3{ 2, 0, 0 }, Vec3{ 4, 0, 0 } };
        Vec3 tip{ 5, 0, 0 };
        const Vec3 goal{ 3, 3, 0 };
        const auto turns = ReachTurns(joints, tip, goal, 8, 60);
        CHECK(m::Length(m::Sub(tip, goal)) < 0.05f);
        Vec3 j1 = m::Mul(turns[0], Vec3{ 2, 0, 0 });
        Vec3 j2 = m::Add(j1, m::Mul(turns[1], Vec3{ 2, 0, 0 }));
        Vec3 t = m::Add(j2, m::Mul(turns[2], Vec3{ 1, 0, 0 }));
        CHECK(Near(t, tip, 1e-3f));
        Vec3 far{ 5, 0, 0 };   // past its reach: pointed at it, straight
        ReachTurns(joints, far, Vec3{ 0, 20, 0 }, 8, 60);
        CHECK(Near(m::Normalized(far), Vec3{ 0, 1, 0 }, 0.02f) && Near(m::Length(far), 5, 0.02f));
        Vec3 small{ 5, 0, 0 };   // one pass, each turn at most 10 degrees
        const auto few = ReachTurns(joints, small, goal, 1, 10);
        const float base = m::Deg(std::acos(std::clamp(few[0].m[0][0], -1.0f, 1.0f)));
        CHECK(base <= 10.01f);
    }
    std::printf("hand tests passed\n");
    return 0;
}
