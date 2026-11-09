// HeldPoseTests.cpp - magpose's holds: the right hand's own, the fingers, a magazine mod's set, and where the adjust mode saves.
#include "HeldPoseLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    bool Near(float a, float b, float e = 1e-4f) { return std::fabs(a - b) <= e; }
    bool Same(const ngvr::hands::Grip& a, const ngvr::hands::Grip& b)
    {
        return Near(a.pitch, b.pitch) && Near(a.yaw, b.yaw) && Near(a.roll, b.roll) && Near(a.right, b.right) && Near(a.up, b.up) && Near(a.back, b.back);
    }
}

int main()
{
    using namespace ngvr::hands;
    {   // the fingers' text: 15 curls, held to 0 to 1, nothing else
        std::array<float, 15> f{};
        CHECK(FingersFromText("0.10,0.20,0.30,0.40,0.50,0.60,0.70,0.80,0.90,1.00,0.00,0.25,0.50,0.75,1.00", f));
        CHECK(Near(f[0], 0.1f) && Near(f[9], 1.0f) && Near(f[14], 1.0f));
        CHECK(FingersFromText(" 2 , -1 ,0,0,0,0,0,0,0,0,0,0,0,0,0.5", f) && Near(f[0], 1.0f) && Near(f[1], 0.0f) && Near(f[14], 0.5f));
        std::array<float, 15> keep = f;
        CHECK(!FingersFromText("0,0,0", f) && f == keep);
        CHECK(!FingersFromText("0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0", f));
        CHECK(!FingersFromText("0,0,0,0,0,0,0,x,0,0,0,0,0,0,0", f));
        CHECK(!FingersFromText("0,0,0,0,0,0,0,0,0,0,0,0,0,0,", f));
    }
    {   // a section's kept lines, as magpose writes them: the gun's right hold and fingers, a round's, and a mod's four
        const std::vector<std::string> lines{
            "sMagazineRight=10,20,30,0.01,0.02,0.03",
            "sMagazineFingers=0,1,1,0,0,0,1,1,1,1,1,1,1,1,1",
            "SMAGAZINEFINGERSRIGHT = 1,1,1,1,1,1,1,1,1,1,1,1,1,1,1 ; a comment",
            "sRoundRight=1,2,3,0,0,0",
            "sRoundFingers=0.5,0.5,0.5,0.5,0.5,0.5,0.5,0.5,0.5,0.5,0.5,0.5,0.5,0.5,0.5",
            "sMagazine.fallout4.esm|18896f=45,0,0,0.1,0,0",
            "sMagazineRight.fallout4.esm|18896f=-45,0,0,-0.1,0,0",
            "sMagazineFingers.fallout4.esm|18896f=0,0,0,0,0,0,0,0,0,0,0,0,0,0,0",
            "sMagazineFingersRight.fallout4.esm|18896f=1,1,1,1,1,1,1,1,1,1,1,1,1,1,1",
            "sMagazineFingers.fallout4.esm|0abcde=0,0,0",   // doesn't read: no set for that mod
            "sRound.fallout4.esm|000001=1,1,1,1,1,1",       // rounds have no per-mod keys
            "sOther=whatever",
        };
        const WeaponHolds h = HoldsFromLines(lines);
        CHECK(!h.magazine.side[0].hasHold);   // sMagazine is LoadGrips' own, not a kept line
        CHECK(h.magazine.side[1].hasHold && Same(h.magazine.side[1].hold, Grip{ 10, 20, 30, 0.01f, 0.02f, 0.03f }));
        CHECK(h.magazine.side[0].hasFingers && Near(h.magazine.side[0].fingers[0], 0) && Near(h.magazine.side[0].fingers[1], 1));
        CHECK(h.magazine.side[1].hasFingers && Near(h.magazine.side[1].fingers[0], 1));
        CHECK(h.round.side[1].hasHold && Same(h.round.side[1].hold, Grip{ 1, 2, 3, 0, 0, 0 }) && h.round.side[0].hasFingers && !h.round.side[1].hasFingers);
        CHECK(h.magazineByMod.size() == 1);
        const HoldSet& drum = h.magazineByMod.at("fallout4.esm|18896f");
        CHECK(drum.side[0].hasHold && Near(drum.side[0].hold.pitch, 45) && drum.side[1].hasHold && Near(drum.side[1].hold.right, -0.1f));
        CHECK(drum.side[0].hasFingers && drum.side[1].hasFingers && Near(drum.side[1].fingers[14], 1));
        // the set in use: the fitted mod's when it has one, else the gun's
        std::string mod = "stale";
        CHECK(&MagazineSetFor(h, { "fallout4.esm|000123", "fallout4.esm|18896f" }, mod) == &drum && mod == "fallout4.esm|18896f");
        CHECK(&MagazineSetFor(h, { "fallout4.esm|000123" }, mod) == &h.magazine && mod.empty());
        CHECK(&MagazineSetFor(h, {}, mod) == &h.magazine);
    }
    {   // a hand's hold: the right's own as it is, else the left's mirrored; none is the zero grip
        HoldSet set;
        CHECK(HoldFor(set, 0).from == HoldFrom::kNone && HoldFor(set, 1).from == HoldFrom::kNone && Same(HoldFor(set, 1).grip, Grip{}));
        set.side[0].hasHold = true;
        set.side[0].hold = Grip{ 10, 20, 30, 0.1f, 0.2f, 0.3f };
        CHECK(HoldFor(set, 0).from == HoldFrom::kLeft && Same(HoldFor(set, 0).grip, set.side[0].hold));
        CHECK(HoldFor(set, 1).from == HoldFrom::kLeftMirrored && Same(HoldFor(set, 1).grip, MirrorGrip(set.side[0].hold)));
        set.side[1].hasHold = true;
        set.side[1].hold = Grip{ 90, 0, 0, 0, 0, 0 };
        CHECK(HoldFor(set, 1).from == HoldFrom::kRight && Same(HoldFor(set, 1).grip, Grip{ 90, 0, 0, 0, 0, 0 }));
        CHECK(HoldFor(set, 0).from == HoldFrom::kLeft);   // the left hand doesn't take the right's
    }
    {   // the adjust mode: what it changes is what's shown, and it's saved where that came from
        const Grip g{ 5, -15, 25, 0.05f, -0.02f, 0.01f };
        for (int side = 0; side < 2; ++side) {
            HoldSet none;
            PutShownHold(none, side, g);
            CHECK(Same(HoldFor(none, side).grip, g));
            CHECK(none.side[0].hasHold && !none.side[1].hasHold);
            CHECK(ShownHoldKey(none, side, false, "") == "sMagazine");
            HoldSet left;
            left.side[0].hasHold = true;
            left.side[0].hold = Grip{ 1, 2, 3, 0, 0, 0 };
            PutShownHold(left, side, g);
            CHECK(Same(HoldFor(left, side).grip, g) && !left.side[1].hasHold);
            HoldSet both = left;
            both.side[1].hasHold = true;
            both.side[1].hold = Grip{ 7, 8, 9, 0, 0, 0 };
            const Grip leftBefore = both.side[0].hold;
            PutShownHold(both, side, g);
            CHECK(Same(HoldFor(both, side).grip, g));
            if (side == 1) CHECK(Same(both.side[0].hold, leftBefore) && ShownHoldKey(both, 1, false, "") == "sMagazineRight");
            else CHECK(Same(both.side[1].hold, Grip{ 7, 8, 9, 0, 0, 0 }) && ShownHoldKey(both, 0, false, "") == "sMagazine");
        }
        // left-handed with no right hold: saved to the left's key, mirrored back, as before
        HoldSet none;
        PutShownHold(none, 1, g);
        CHECK(Same(none.side[0].hold, MirrorGrip(g)));
        HoldSet right;
        right.side[1].hasHold = true;
        CHECK(ShownHoldKey(right, 1, true, "") == "sRoundRight" && ShownHoldKey(right, 1, false, "fallout4.esm|18896f") == "sMagazineRight.fallout4.esm|18896f");
        CHECK(ShownHoldKey(right, 0, false, "fallout4.esm|18896f") == "sMagazine.fallout4.esm|18896f");
    }
    {   // the sticks change the grip as it's kept: the right's own, else the left's, so left-handed they act mirrored as before
        HoldSet set;
        const Grip g{ 3, 6, 9, 0.03f, 0.06f, 0.09f };
        SetStoredHold(set, 1, g);
        CHECK(set.side[0].hasHold && Same(set.side[0].hold, g) && Same(HoldFor(set, 1).grip, MirrorGrip(g)) && Same(StoredHold(set, 1), g));
        set.side[1].hasHold = true;
        SetStoredHold(set, 1, Grip{ 90, 0, 0, 0, 0, 0 });
        CHECK(Same(set.side[0].hold, g) && Same(HoldFor(set, 1).grip, Grip{ 90, 0, 0, 0, 0, 0 }) && Same(StoredHold(set, 0), g));
        SetStoredHold(set, 0, Grip{});
        CHECK(Same(set.side[0].hold, Grip{}) && Near(set.side[1].hold.pitch, 90));
    }
    {   // the fingers: a hand's own, else the left's as they are
        HoldSet set;
        CHECK(!FingersFor(set, 0) && !FingersFor(set, 1));
        set.side[0].hasFingers = true;
        set.side[0].fingers[3] = 0.4f;
        CHECK(FingersFor(set, 1) == &set.side[0].fingers && FingersFor(set, 0) == &set.side[0].fingers);
        set.side[1].hasFingers = true;
        CHECK(FingersFor(set, 1) == &set.side[1].fingers && FingersFor(set, 0) == &set.side[0].fingers);
        HoldSet onlyRight;
        onlyRight.side[1].hasFingers = true;
        CHECK(!FingersFor(onlyRight, 0) && FingersFor(onlyRight, 1) == &onlyRight.side[1].fingers);
        CHECK(FingersKey(set, 1, false, "") == "sMagazineFingersRight" && FingersKey(set, 0, true, "") == "sRoundFingers");
        CHECK(FingersKey(onlyRight, 0, false, "fallout4.esm|18896f") == "sMagazineFingers.fallout4.esm|18896f");
        // the order: each finger's three joints, base to tip, thumb first
        std::array<float, 15> f{};
        for (int i = 0; i < 15; ++i) f[i] = static_cast<float>(i);
        CHECK(Near(JointCurl(f, 0, 0), 0) && Near(JointCurl(f, 0, 2), 2) && Near(JointCurl(f, 1, 0), 3) && Near(JointCurl(f, 4, 2), 14));
    }
    {   // a kept line set: its key spelled as it was, its comment dropped; added only when asked
        std::vector<std::string> lines{ "sMagazineRight=1,2,3,0,0,0 ; mine", "sMagazineFingers=0,0,0,0,0,0,0,0,0,0,0,0,0,0,0" };
        CHECK(SetKeptLine(lines, "smagazineright", "4,5,6,0,0,0", false) && lines[0] == "sMagazineRight=4,5,6,0,0,0");
        CHECK(!SetKeptLine(lines, "sRoundRight", "1,1,1,0,0,0", false) && lines.size() == 2);
        CHECK(SetKeptLine(lines, "sMagazine.fallout4.esm|18896f", "9,0,0,0,0,0", true) && lines.size() == 3 && lines[2] == "sMagazine.fallout4.esm|18896f=9,0,0,0,0,0");
        CHECK(Near(HoldsFromLines(lines).magazineByMod.at("fallout4.esm|18896f").side[0].hold.pitch, 9));
        CHECK(Near(HoldsFromLines(lines).magazine.side[1].hold.pitch, 4));
    }
    {   // a thing's saved holds: read as written, the right's own or none, names kept, a section with nothing that reads dropped
        const std::string text = "; a comment\r\n[fallout4.esm|0deded]\r\nsName=Wine Bottle\r\nsHold=10,20,30,0.01,0.02,0.03\r\n"
                                 "[Fallout4.esm|0822CB]\r\nsHoldRight=-45,0,90,0,0.05,0\r\n[mine.esp|000800]\r\nsHold=nonsense\r\n";
        std::map<std::string, std::string> names;
        const auto holds = ObjectHoldsFromText(text, names);
        CHECK(holds.size() == 2 && names.size() == 1 && names.at("fallout4.esm|0deded") == "Wine Bottle");
        const HoldSet& bottle = holds.at("fallout4.esm|0deded");
        CHECK(bottle.side[0].hasHold && !bottle.side[1].hasHold && Same(bottle.side[0].hold, Grip{ 10, 20, 30, 0.01f, 0.02f, 0.03f }));
        CHECK(HoldFor(bottle, 1).from == HoldFrom::kLeftMirrored);   // the right hand takes the left's mirrored
        const HoldSet& shovel = holds.at("fallout4.esm|0822cb");      // sections in lower case, as the reader has them
        CHECK(!shovel.side[0].hasHold && shovel.side[1].hasHold && HoldFor(shovel, 1).from == HoldFrom::kRight && HoldFor(shovel, 0).from == HoldFrom::kNone);
        // Written and read again, the same.
        std::map<std::string, std::string> again;
        const auto back = ObjectHoldsFromText(ObjectHoldsText(holds, names), again);
        CHECK(back.size() == 2 && again == names);
        CHECK(Same(back.at("fallout4.esm|0deded").side[0].hold, bottle.side[0].hold) && Same(back.at("fallout4.esm|0822cb").side[1].hold, shovel.side[1].hold));
        CHECK(ObjectHoldsText(holds, names).find("sName=Wine Bottle") != std::string::npos);
    }
    std::printf("HeldPoseTests passed\n");
    return 0;
}
