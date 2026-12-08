// GunPaletteTests.cpp - [GunPalette]: its buttons as sButtons names them, and its mount on either hand.
#include "GunPaletteLogic.h"
#include <cstdio>
#include <cstdlib>
using namespace ngvr;
using namespace ngvr::gunpalette;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

int main()
{
    {   // The default: two buttons, each an item and a form list the gun needs.
        std::vector<std::string> bad;
        const auto b = ButtonsOf("Zoom in=Loads.esm|B42@Loads.esm|B2B;Zoom out=Loads.esm|B51@Loads.esm|B2B", &bad);
        CHECK(b.size() == 2 && bad.empty());
        CHECK(b[0].label == "Zoom in" && b[0].item.plugin == "Loads.esm" && b[0].item.id == 0xB42);
        CHECK(b[0].needs && b[0].need.plugin == "Loads.esm" && b[0].need.id == 0xB2B);
        CHECK(b[1].label == "Zoom out" && b[1].item.id == 0xB51 && b[1].needs);
    }
    {   // No need: any gun. Spaces round the parts are trimmed, and an empty entry is nothing.
        std::vector<std::string> bad;
        const auto b = ButtonsOf(" Fire rate = Loads.esm|B15 ;; Next=Fallout4.esm|0x4A0A2 ", &bad);
        CHECK(b.size() == 2 && bad.empty());
        CHECK(b[0].label == "Fire rate" && b[0].item.id == 0xB15 && !b[0].needs);
        CHECK(b[1].label == "Next" && b[1].item.plugin == "Fallout4.esm" && b[1].item.id == 0x4A0A2);
    }
    {   // Ones that don't parse are left out and named: no label, no item, two items, a bad need.
        std::vector<std::string> bad;
        const auto b = ButtonsOf("=Loads.esm|B42;Zoom;Two=Loads.esm|B42,Loads.esm|B51;Odd=Loads.esm|B42@nothing;Good=Loads.esm|B42", &bad);
        CHECK(b.size() == 1 && b[0].label == "Good");
        CHECK(bad.size() == 4 && bad[0] == "=Loads.esm|B42" && bad[3] == "Odd=Loads.esm|B42@nothing");
    }
    {   // At most eight; the ninth is named.
        std::string list;
        for (int i = 0; i < 9; ++i) list += "B" + std::to_string(i) + "=A.esp|" + std::to_string(i + 1) + ";";
        std::vector<std::string> bad;
        const auto b = ButtonsOf(list, &bad);
        CHECK(b.size() == kMostButtons && bad.size() == 1 && bad[0] == "B8=A.esp|9");
    }
    {   // The mount as given on the right hand; mirrored on the left.
        const float m[6]{ -0.08f, 0.03f, -0.02f, -30, -20, 5 };
        const auto r = MountFor(m, 1), l = MountFor(m, 0);
        CHECK(r.x == -0.08f && r.yaw == -20 && r.roll == 5 && r.pitch == -30);
        CHECK(l.x == 0.08f && l.yaw == 20 && l.roll == -5 && l.pitch == -30 && l.y == 0.03f && l.z == -0.02f);
    }
    std::printf("GunPaletteTests passed\n");
    {   // [GunPalette] bStickMenu's pick: the stick held over as the menu opens picks nothing till it's back near the middle.
        StickPick p;
        CHECK(StepStickPick(p, 0, 0.9f, 0.6f) == -1);
        CHECK(StepStickPick(p, 0, 0.1f, 0.6f) == -1);
        CHECK(StepStickPick(p, 0, 0.7f, 0.6f) == 0);     // up
        CHECK(StepStickPick(p, 0, 0.95f, 0.6f) == -1);   // still over: once
        CHECK(StepStickPick(p, 0, 0.4f, 0.6f) == -1);    // under the threshold but not near the middle: not again yet
        CHECK(StepStickPick(p, 0, 0.7f, 0.6f) == -1);
        CHECK(StepStickPick(p, 0.1f, 0.1f, 0.6f) == -1);
        CHECK(StepStickPick(p, 0.2f, -0.8f, 0.6f) == 2);   // down, the longer axis
        CHECK(StepStickPick(p, 0, 0, 0.6f) == -1);
        CHECK(StepStickPick(p, 0.8f, 0.3f, 0.6f) == 1);    // right
        CHECK(StepStickPick(p, 0, 0, 0.6f) == -1);
        CHECK(StepStickPick(p, -0.65f, 0, 0.6f) == 3);     // left
        CHECK(StickLean(0, 0.2f, 0.6f) == -1);
        CHECK(StickLean(0, -0.35f, 0.6f) == 2);
    }
    {
        // [GunPalette] bLaserSwitch.
        CHECK(IsLaserName("[Rail Left] Lasersight ANPEQ-15"));
        CHECK(!IsLaserName("Long Scope"));
        CHECK(IsTorchName("Flashlight (Off)") && IsTorchName("Right Mounted Flash Light") && IsTorchName("Tactical Light") && IsTorchName("Torch"));
        CHECK(!IsTorchName("Flash Hider") && !IsTorchName("Light Frame Receiver") && !IsTorchName("Ultra-Light Build"));
        CHECK(IsColourName("[Laser Colour] - Green") && IsColourName("Laser Color: Red") && !IsColourName("[Laser Sight] - Right"));
        CHECK(IsSwitchName("[Laser Sight] OFF") && IsSwitchName("Flashlight On") && !IsSwitchName("Long Scope"));
        // sLaserBeamNodes: Combined Arms NV's AKM_Lasersight.nif has LaserSightBeam (a billboard), LaserSightBeam:0, LaserSightDot:0
        // and the device, LaserSight:0.
        constexpr std::string_view beams = "LaserSightBeam,LaserSightDot, LaserBeam ,LaserDot,LaserSpot";
        CHECK(IsBeamNode("LaserSightBeam:0", beams) && IsBeamNode("LaserSightBeam", beams) && IsBeamNode("lasersightdot:0", beams));
        CHECK(IsBeamNode("Laserbeam01", beams) && !IsBeamNode("LaserSight:0", beams) && !IsBeamNode("Grip1:0", beams));
        CHECK(!IsBeamNode("LaserSightBeam:0", "") && !IsBeamNode("LaserSightBeam:0", " , ,"));
        // "=Beam": WE2's P99 lasers' Beam and Beam:0, not every name with "beam" in it.
        CHECK(IsBeamNode("Beam", "LaserDot,=Beam") && IsBeamNode("beam:0", "LaserDot,=Beam") && !IsBeamNode("BeamEmitter", "=Beam") && !IsBeamNode("Beam", "="));
        CHECK(IsOffName("Flashlight (Off)") && IsOffName("Flashlight Off") && !IsOffName("Flashlight (On)"));
        CHECK(IsOffName("[Laser Sight] OFF") && IsOffName("[Laser Sight] - Off") && IsOffName("[Rail Left] Laser Sight: OFF"));
        CHECK(!IsOffName("[Laser Sight] ON") && !IsOffName("Offset Laser") && !IsOffName("[Laser Sight] - Top"));
        const std::vector<LaserMod> ely{ { 1, "[Laser Sight] OFF" }, { 2, "[Laser Sight] ON" } };
        CHECK(LaserSwitchTo(ely[1], ely) == 1);
        CHECK(LaserSwitchTo(ely[0], ely) == 2);
        const std::vector<LaserMod> mk{ { 10, "[Rail Left] Laser Sight: ON - Dot" }, { 11, "[Rail Left] Laser Sight: ON - Beam" }, { 12, "[Rail Left] Laser Sight: OFF" },
            { 13, "[Rail Left] Laser Sight: ON" }, { 14, "[Rail Upper] Laser Sight: OFF" } };
        CHECK(LaserSwitchTo(mk[1], mk) == 12);          // off: the left rail's, not the upper's
        CHECK(LaserSwitchTo(mk[2], mk) == 13);          // on: the plain ON, the shortest
        CHECK(LaserSwitchTo(mk[2], mk, 11) == 11);      // on: the one it last had
        CHECK(LaserSwitchTo(mk[2], mk, 14) == 13);      // a remembered off one isn't on
        const std::vector<LaserMod> fal{ { 20, "[Laser Sight] - Off" }, { 21, "[Laser Sight] - Right" }, { 22, "[Laser Sight] - Top" } };
        CHECK(LaserSwitchTo(fal[0], fal) == 22);        // the shorter name of two as like
        CHECK(LaserSwitchTo(fal[2], fal) == 20);
        CHECK(LaserSwitchTo({ 30, "[Laser Sight] ON" }, { { 30, "[Laser Sight] ON" } }) == 0);   // no off one
    }
    return 0;
}
