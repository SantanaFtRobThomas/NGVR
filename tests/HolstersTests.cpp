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

    // The default slots' centres and their front, sides, top and bottom stay out of [Throw]'s place behind the back. The back of a hip's
    // sphere reaches into it (the estimate has the hips 8 cm behind the eyes); there a slot that acts is the holsters', Holsters.cpp.
    void ClearOfTheThrow()
    {
        const ngvr::throwing::Back back;
        const Facing f = FacingOf(0.0f);
        const ngvr::math::Vec3 eyes{ 0, 0, 160 };
        const char* const defaults[] = { "RLeg_Thigh, 8, 4, -4, 0, -90, 0, 0", "LLeg_Thigh, -8, 4, -4, 0, 90, 0, 180", "Chest, -10, 14, -6, 0, 0, -60, 90" };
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

int main()
{
    Parse();
    Table();
    Margin();
    Place();
    Button();
    Owning();
    ClearOfTheThrow();
    std::printf("HolstersTests: all passed\n");
    return 0;
}
