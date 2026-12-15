// HolstersTests.cpp - [Holsters]: slots parsed from the INI, the holster-or-draw table, the hand in a slot with its margin, the slot's
// centre on the body's facing, the button named, and whose a press is.
#include "HolstersLogic.h"
#include "ThrowLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

using namespace ngvr::holsters;

namespace
{
    bool Near(float a, float b, float e = 1e-3f) { return std::fabs(a - b) <= e; }

    void Parse()
    {
        auto s = ParseSlot("RLeg_Thigh, 8, 2, -6", 12);
        CHECK(s && s->on && s->bone == 5 && Near(s->right, 8) && Near(s->forward, 2) && Near(s->up, -6) && Near(s->radius, 12));
        s = ParseSlot(" chest,-10,+12,-5, 9.5 ", 12);   // the bone's name in any case, a sign, a radius
        CHECK(s && s->on && s->bone == 3 && Near(s->right, -10) && Near(s->forward, 12) && Near(s->radius, 9.5f));
        s = ParseSlot("", 12);
        CHECK(s && !s->on);                                // empty: off
        CHECK(!ParseSlot("Knee, 0, 0, 0", 12));            // no such bone
        CHECK(!ParseSlot("Chest, 0, 0", 12));              // too few
        CHECK(!ParseSlot("Chest, 0, 0, 0, 5, 6", 12));     // a turn needs all three
        CHECK(!ParseSlot("Chest, 0, 0, 0, 5, 6, 7, 8, 9", 12));   // too many
        CHECK(!ParseSlot("Chest, 0, x, 0", 12));
        CHECK(!ParseSlot("Chest, 0, 0, 0, -3", 12));
        s = ParseSlot("Chest, 0, 0, 0, 0", 12);            // 0: the default radius
        CHECK(s && Near(s->radius, 12));
        s = ParseSlot("RLeg_Thigh, 8, 4, -4, 0, -90, 5, 10", 12);
        CHECK(s && Near(s->radius, 12) && Near(s->pitch, -90) && Near(s->yaw, 5) && Near(s->roll, 10));
        CHECK(BoneIndex("pelvis") == 0 && BoneIndex("LLeg_Thigh") == 4 && BoneIndex("Pelvis2") == -1);
    }

    void Table()
    {
        CHECK(Decide(true, false) == Act::Holster);
        CHECK(Decide(false, true) == Act::Draw);
        CHECK(Decide(true, true) == Act::None);     // no swapping
        CHECK(Decide(false, false) == Act::None);
    }

    void Margin()
    {
        CHECK(Inside(11.9f, 12, false, 3));
        CHECK(!Inside(12.5f, 12, false, 3));        // not in yet
        CHECK(Inside(14.5f, 12, true, 3));          // in, and stays in up to the margin
        CHECK(!Inside(15.5f, 12, true, 3));
        CHECK(!Inside(NAN, 12, true, 3));

        std::array<Slot, kSlots> slots{};
        slots[0] = { true, 5, 0, 0, 0, 12 };
        slots[1] = { true, 4, 0, 0, 0, 12 };
        std::array<bool, kSlots> inside{};
        std::array<float, kSlots> d{ 10, 8, 1, 1, 1 };   // the off slots are never in, however near
        CHECK(SlotAt(d, slots, inside, 3) == 1);
        CHECK(inside[0] && inside[1] && !inside[2]);
        d = { 14, 30, 1, 1, 1 };
        CHECK(SlotAt(d, slots, inside, 3) == 0);         // kept by the margin
        d = { 16, 30, 1, 1, 1 };
        CHECK(SlotAt(d, slots, inside, 3) == -1);
    }

    void Place()
    {
        const Facing north = FacingOf(0.0f);
        CHECK(Near(north.forward.y, 1) && Near(north.right.x, 1));
        const Facing east = FacingOf(1.5707963f);        // the game's heading is clockwise: east's right is south
        CHECK(Near(east.forward.x, 1) && Near(east.right.y, -1));
        const Facing leaning = FacingOf(ngvr::math::Vec3{ 0.5f, 0, -0.8f }, 0);
        CHECK(Near(leaning.forward.x, 1) && Near(leaning.forward.z, 0));
        const Facing down = FacingOf(ngvr::math::Vec3{ 0, 0, -1 }, 1.5707963f);
        CHECK(Near(down.forward.x, 1));                  // straight down: the fallback heading

        const Slot hip{ true, 5, 10, 2, -5, 12 };
        const auto c = Centre({ 100, 200, 90 }, east, hip, 0.7f);
        CHECK(Near(c.x, 100 + 2 * 0.7f) && Near(c.y, 200 - 10 * 0.7f) && Near(c.z, 90 - 5 * 0.7f));

        // the estimate without the body: the thighs at the same height, either side of the pelvis, under and behind the eyes
        const ngvr::math::Vec3 eyes{ 0, 0, 160 };
        const auto l = BoneFromHead(4, eyes, 160, north), r = BoneFromHead(5, eyes, 160, north), chest = BoneFromHead(3, eyes, 160, north);
        CHECK(Near(l.z, r.z) && l.x < 0 && r.x > 0 && r.y < 0 && chest.z > r.z && chest.z < 160);
    }

    void Button()
    {
        CHECK(ButtonBit("Grip") == 4 && ButtonBit(" grip ") == 4 && ButtonBit("A") == 1 && ButtonBit("b") == 2 && ButtonBit("Trigger") == 8);
        CHECK(ButtonBit("Menu") == 0 && ButtonBit("") == 0);
    }

    void Owning()
    {
        Owner o;
        Own(o, false, true);              // up, at a slot that acts: the next press is claimed
        CHECK(o.owns);
        Own(o, true, true);               // pressed: ours to its let-go
        CHECK(o.owns);
        Own(o, true, false);              // the hand leaves the slot still pressed: still ours
        CHECK(o.owns);
        Own(o, false, false);
        CHECK(!o.owns);
        Own(o, true, true);               // pressed outside and then moved in: not ours, the game has it
        CHECK(!o.owns);
        Own(o, true, true);
        CHECK(!o.owns);
        Own(o, false, false);
        CHECK(!o.owns);
    }

    // The default slots' centres and their front, sides, top and bottom stay out of [Throw]'s place over the shoulder. Where a slot
    // would reach into it, a slot that acts is the holsters', Throw.cpp.
    void ClearOfTheThrow()
    {
        const ngvr::throwing::Back back;
        const Facing f = FacingOf(0.0f);
        const ngvr::math::Vec3 eyes{ 0, 0, 160 };
        const char* const defaults[] = { "RLeg_Thigh, 8, 19, 11, 0, -90, 0, 0", "LLeg_Thigh, -8, 19, 11, 0, 90, 0, 180", "Chest, -10, 20, 0, 0, 0, -60, 90" };
        for (const char* d : defaults) {
            const auto s = ParseSlot(d, 12);
            CHECK(s && s->on);
            const auto c = Centre(BoneFromHead(s->bone, eyes, 160, f), f, *s, 1.0f);   // a unit a centimetre here
            // the slot's sphere, sampled: none of it behind the back
            for (int i = 0; i < 6; ++i) {
                const float dx[6] = { 0, 1, -1, 0, 0, 0 }, dy[6] = { 0, 0, 0, 1, 0, 0 }, dz[6] = { 0, 0, 0, 0, 1, -1 };
                const float x = c.x + dx[i] * s->radius, y = c.y + dy[i] * s->radius, z = c.z + dz[i] * s->radius;
                CHECK(!ngvr::throwing::AtBack(x, y, z - 160, back));
            }
        }
    }
}

void Two()
{
    {   // the defaults parse, with their own radii
        const auto side = ParseEyesSlot("22, -10, -45, 18, -90, 0, 0", 12, false), chest = ParseEyesSlot("-12, 5, -24, 11, 0, -60, 90", 12, false);
        CHECK(side && side->on && side->radius == 18 && chest && chest->on && chest->radius == 11);
        // the user's hand resting in front, seated, on 2026-11-21 (right -20 to 10, forward 5 to 35, up -37 from the eyes) is in neither;
        // a hand let down beside the body is in the side slot
        const auto in = [](const Slot& a_s, float a_r, float a_f, float a_u) {
            const float dr = a_r - a_s.right, df = a_f - a_s.forward, du = a_u - a_s.up;
            return std::sqrt(dr * dr + df * df + du * du) <= a_s.radius;
        };
        for (const float r : { -20.0f, -10.0f, -3.0f, 10.0f })
            for (const float f : { 5.0f, 20.0f, 35.0f }) CHECK(!in(*side, r, f, -37) && !in(*chest, r, f, -37));
        CHECK(in(*side, 25, -5, -45) && in(*side, 20, -15, -50));
    }
    {   // sLayout=Two's slots: from the eyes, mirrored for a left gun hand.
        auto s = ParseEyesSlot("26, 4, -48, 16, -90, 10, 20", 12, false);
        CHECK(s && s->on && s->fromEyes && s->bone == -1);
        CHECK(s->right == 26 && s->forward == 4 && s->up == -48 && s->radius == 16 && s->pitch == -90 && s->yaw == 10 && s->roll == 20);
        s = ParseEyesSlot("26, 4, -48, 16, -90, 10, 20", 12, true);
        CHECK(s && s->right == -26 && s->forward == 4 && s->yaw == -10 && s->roll == -20 && s->pitch == -90);
        s = ParseEyesSlot("-12, 12, -28", 13, false);
        CHECK(s && s->on && s->radius == 13);
        s = ParseEyesSlot("", 12, false);
        CHECK(s && !s->on);
        CHECK(!ParseEyesSlot("1, 2", 12, false));
    }
    {   // From the eyes: with the head level, the offsets from the eyes; looking down, the slot stays nearer where it was than the eyes'
        // own offsets would leave it.
        const Facing f = FacingOf(0.0f);   // forward +y
        Slot s;
        s.on = true; s.fromEyes = true; s.right = 26; s.forward = 4; s.up = -48;
        const ngvr::math::Vec3 eyes{ 0, 0, 160 };
        const auto level = FromEyes(eyes, { 0, 1, 0 }, f, s, 8, 1.0f);
        CHECK(std::fabs(level.x - 26) < 1e-3f && std::fabs(level.y - 4) < 1e-3f && std::fabs(level.z - 112) < 1e-3f);
        // the head pitched 60 degrees down about a neck 8 behind the eyes: the eyes go forward and down, the slot stays put
        const float c = std::cos(60.0f * 3.14159265f / 180.0f), sn = std::sin(60.0f * 3.14159265f / 180.0f);
        const ngvr::math::Vec3 neck{ 0, -8, 160 };
        const ngvr::math::Vec3 eyesDown{ 0, neck.y + 8 * c, neck.z - 8 * sn };
        const auto down = FromEyes(eyesDown, { 0, c, -sn }, f, s, 8, 1.0f);
        CHECK(std::fabs(down.x - level.x) < 1e-3f && std::fabs(down.y - level.y) < 1e-3f && std::fabs(down.z - level.z) < 1e-3f);
    }
    // The side slot: the game's own holstering of what's equipped.
    CHECK(DecideSide(true, false) == Act::Holster);
    CHECK(DecideSide(false, true) == Act::Draw);
    CHECK(DecideSide(false, false) == Act::None);
    // The chest: a pistol in, anything drawn with pistols only off, a full one drawn with nothing drawn.
    CHECK(DecideChest(true, true, true, false) == Act::Holster);
    CHECK(DecideChest(true, false, true, false) == Act::None);
    CHECK(DecideChest(true, false, false, false) == Act::Holster);
    CHECK(DecideChest(false, false, true, true) == Act::Draw);
    CHECK(DecideChest(true, true, true, true) == Act::None);
    CHECK(DecideChest(false, false, true, false) == Act::None);
}

// bZones: the user's play test of 2026-11-22. The hand's places at the grip presses the old rings refused (12:28:14 to 12:28:24, the
// side) and in front of the chest (12:28:05 to 12:28:09), from the eyes along the body's facing, all fall in their zones.
void Zoned()
{
    const Zones z;
    const float side[][3]{ { 33, 7, -20 }, { 35, 3, -26 }, { 33, 6, -21 }, { 29, 7, -15 }, { 23, 11, -22 }, { 24, 12, -18 }, { 36, -6, -24 },
                           { 27, 6, -18 }, { 36, -7, -39 }, { 38, -12, -37 }, { 30, -23, -35 } };
    for (const auto& p : side) CHECK(ZoneAt(p[0], p[1], p[2], z, -1, 3) == 0);
    // Held out to aim (the harness's hand, 18 right 24 ahead 22 below, was in the side's zone before fZoneFrontCm): in neither.
    CHECK(ZoneAt(18, 24, -22, z, -1, 3) == -1);
    CHECK(ZoneAt(0, 40, -25, z, -1, 3) == -1);
    CHECK(ZoneAt(18, 22, -22, z, 0, 3) == 0);   // within the margin of the side it was in
    const float chest[][3]{ { -3, 12, -17 }, { -2, 12, -20 }, { -2, 12, -21 }, { 5, 9, -16 } };
    for (const auto& p : chest) CHECK(ZoneAt(p[0], p[1], p[2], z, -1, 3) == 1);
    CHECK(ZoneAt(20, 14, 2, z, -1, 3) == -1);     // raised above the eyes' line less 10: neither
    CHECK(ZoneAt(0, -20, -30, z, -1, 3) == -1);   // behind the chest
    CHECK(ZoneAt(-40, 10, -30, z, -1, 3) == -1);  // far across
    CHECK(ZoneAt(0, 10, -70, z, -1, 3) == -1);    // under the chest
    // the edge between them: the zone it was in holds it a margin over
    CHECK(ZoneAt(13, 10, -20, z, -1, 3) == 0);
    CHECK(ZoneAt(13, 10, -20, z, 1, 3) == 1);
    CHECK(ZoneAt(10, 10, -20, z, 0, 3) == 0);
    CHECK(ZoneAt(8, 10, -20, z, 0, 3) == 1);
    CHECK(ZoneAt(30, 0, -8, z, 0, 3) == 0);       // up to 3 above the top while in
    CHECK(ZoneAt(30, 0, -8, z, -1, 3) == -1);
    CHECK(ZoneAt(NAN, 0, -20, z, 0, 3) == -1);
    // the barrel's angle below level
    CHECK(Near(DownDegrees(-1), 90, 0.01f) && Near(DownDegrees(0), 0, 0.01f) && Near(DownDegrees(0.5f), -30, 0.01f));
    CHECK(PointsDown(DownDegrees(-0.6f), 30, false, 5));      // 37 degrees down
    CHECK(!PointsDown(DownDegrees(-0.45f), 30, false, 5));    // 27
    CHECK(PointsDown(DownDegrees(-0.45f), 30, true, 5));      // 27, already down: within the margin
    CHECK(!PointsDown(NAN, 30, true, 5));
}

// [Throw]'s place over the shoulder and sLayout=Two's zones (their defaults). The side zone has no limit behind, so its top reaches
// into the throw's place: there [Throw] bBeforeHolsters gives the grip to the throw while one is equipped (Holsters.cpp). Every
// grip that holstered or drew in the user's logs to 2026-11-24 (the wrist from the game's eyes, as [Holsters] measures it; the
// controller [Throw] measures is lower with the gun pointing down) is outside the throw's place, the three behind the hip among them.
void ClearOfTheUsersGrips()
{
    const Zones z;
    const ngvr::throwing::Back back;
    CHECK(InZone(0, 20, -12, -20, z, 0) && ngvr::throwing::AtBack(20, -12, -20, back));   // shared: the throw's with one equipped
    const float grips[][3]{ { 10, 11, -21 }, { 1, 13, -14 }, { 17, 9, -24 }, { 19, -25, -41 }, { -2, 13, -17 }, { 22, 11, -13 }, { 22, 9, -16 },
                            { 23, -23, -41 }, { 23, 8, -17 }, { 24, 17, -73 }, { 24, -5, -23 }, { 25, 10, -18 }, { 25, 5, -17 }, { 26, 11, -18 },
                            { 26, 12, -17 }, { 27, -23, -37 }, { 28, 16, -69 }, { 28, 8, -19 }, { 29, 0, -22 }, { 29, 7, -15 }, { 30, 7, -19 },
                            { 31, -26, -34 }, { 32, 5, -25 }, { 34, 0, -22 }, { 38, -14, -40 }, { 6, 19, -20 } };
    for (const auto& p : grips) {
        CHECK(ZoneAt(p[0], p[1], p[2], z, -1, 3) >= 0);
        CHECK(!ngvr::throwing::AtBack(p[0], p[1], p[2], back));
    }
}

int main()
{
    Parse();
    Table();
    Margin();
    Place();
    Button();
    Owning();
    ClearOfTheThrow();
    Two();
    Zoned();
    ClearOfTheUsersGrips();
    std::printf("HolstersTests: all passed\n");
    return 0;
}
