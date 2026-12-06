// DrsTests.cpp - what NGVR took from Dynamic Ragdoll System as code (DrsLogic.h).
#include "DrsLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace ngvr::drs;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    bool Near(float a_a, float a_b, float a_tolerance = 1e-4f) { return std::fabs(a_a - a_b) <= a_tolerance; }
}

int main()
{
    {   // At 30 updates a second a gain is as tuned; at 90 the same correction each second takes three updates.
        CHECK(Near(GainForStep(0.6f, 1.0f / 30), 0.6f));
        const float at90 = GainForStep(0.6f, 1.0f / 90);
        CHECK(Near(1 - std::pow(1 - at90, 3.0f), 0.6f));
        CHECK(at90 < 0.6f);
        CHECK(Near(GainForStep(1.0f, 1.0f / 30), 0.99f));   // never a full correction
        CHECK(Near(GainForStep(0.0f, 1.0f / 30), 0.0f));
        CHECK(Near(GainForStep(0.5f, 10.0f), 1 - std::pow(0.5f, 4.0f)));   // a long step counts as four
    }
    {   // DRS's defaults: 0.1 soft at the hit, back to full over 0.8 s, eased.
        CHECK(Near(Stiffness(0, 0.1f, 0.8f), 0.1f));
        CHECK(Near(Stiffness(0.4f, 0.1f, 0.8f), 0.55f));
        CHECK(Near(Stiffness(0.8f, 0.1f, 0.8f), 1.0f));
        CHECK(Near(Stiffness(5, 0.1f, 0.8f), 1.0f));
        CHECK(Stiffness(0.1f, 0.1f, 0.8f) < Stiffness(0.2f, 0.1f, 0.8f));
        CHECK(Near(Stiffness(0, 0.1f, 0), 1.0f));
    }
    {   // Fading over the last 0.3 s.
        CHECK(Near(Weight(1, 0.3f), 1));
        CHECK(Near(Weight(0.15f, 0.3f), 0.5f));
        CHECK(Near(Weight(-1, 0.3f), 0));
        CHECK(Near(Weight(0.1f, 0), 1));
        CHECK(Near(Weight(0, 0), 0));
    }
    {   // 25 damage pushes as set; within 0.5 and 2.
        CHECK(Near(PushScale(25, 25, 0.5f, 2), 1));
        CHECK(Near(PushScale(5, 25, 0.5f, 2), 0.5f));
        CHECK(Near(PushScale(500, 25, 0.5f, 2), 2));
        CHECK(Near(PushScale(500, 0, 0.5f, 2), 1));
    }
    {   // 8 on the body struck, 5.5, 2.75 and 1.375 a joint, two and three away; none further.
        CHECK(Near(PushSpeed(0, 8, 5.5f), 8));
        CHECK(Near(PushSpeed(1, 8, 5.5f), 5.5f));
        CHECK(Near(PushSpeed(2, 8, 5.5f), 2.75f));
        CHECK(Near(PushSpeed(3, 8, 5.5f), 1.375f));
        CHECK(Near(PushSpeed(4, 8, 5.5f), 0));
        CHECK(Near(PushSpeed(-1, 8, 5.5f), 0));
    }
    {   // A tree: pelvis 1; spine 2 on it; chest 3 on the spine; upper arm 4 on the chest; forearm 5 on it; hand 6 on that; thigh 7 on the pelvis.
        const std::vector<std::pair<std::uint32_t, std::uint32_t>> tree{ { 1, 0x7fffffff }, { 2, 1 }, { 3, 2 }, { 4, 3 }, { 5, 4 }, { 6, 5 }, { 7, 1 } };
        CHECK(JointsBetween(tree, 5, 5) == 0);
        CHECK(JointsBetween(tree, 5, 4) == 1);
        CHECK(JointsBetween(tree, 5, 6) == 1);
        CHECK(JointsBetween(tree, 5, 3) == 2);
        CHECK(JointsBetween(tree, 5, 2) == 3);
        CHECK(JointsBetween(tree, 5, 1) == -1);   // four away
        CHECK(JointsBetween(tree, 1, 7) == 1);
        CHECK(JointsBetween(tree, 7, 3) == 3);
        CHECK(JointsBetween(tree, 5, 99) == -1);
    }
    {   // Near the floor a downward push goes; an upward one stays; higher up both stay.
        CHECK(Near(KeepOffFloor(-2, 0.1f, 0.36f), 0));
        CHECK(Near(KeepOffFloor(2, 0.1f, 0.36f), 2));
        CHECK(Near(KeepOffFloor(-2, 0.5f, 0.36f), -2));
    }
    {   // Full strength at 30 a second: the defaults, but the catch-up; soft: the gains scaled, the limits not.
        const Control full = Soften(1, 1.0f / 30, 7);
        CHECK(Near(full.velocityGain, 0.6f));
        CHECK(Near(full.accelerationGain, 1.0f));
        CHECK(Near(full.positionMaxLinearVelocity, 7));
        CHECK(Near(full.snapMaxLinearDistance, 0.03f));
        const Control soft = Soften(0.1f, 1.0f / 30, 7);
        CHECK(Near(soft.velocityGain, 0.06f));
        CHECK(Near(soft.accelerationGain, 0.1f));
        CHECK(Near(soft.hierarchyGain, 0.017f));
        CHECK(Near(soft.positionMaxAngularVelocity, 1.8f));
        CHECK(Soften(0.1f, 1.0f / 90, 7).velocityGain < soft.velocityGain);
        // fSoftBodyDamping: half of the velocity gain's softening held back, all of it, and nothing else changed.
        CHECK(Near(Soften(0.1f, 1.0f / 30, 7, 0.5f).velocityGain, 0.6f * 0.55f));
        CHECK(Near(Soften(0.1f, 1.0f / 30, 7, 1).velocityGain, 0.6f));
        CHECK(Near(Soften(0.1f, 1.0f / 30, 7, 1).hierarchyGain, 0.017f));
    }
    {   // A joint that meets: not apart. One whose child is 10 % shorter than the ragdoll: 10 % apart. The bodies the other way round:
        // found swapped, the same gap.
        Frame upper, lower;
        lower.at = { 0, 0, -0.30f };                                   // the elbow, 0.30 below the shoulder
        const Vec a{ 0, 0, -0.30f }, b{ 0, 0, 0 };                     // pivot a on the upper arm reaches the elbow; b is the forearm's origin
        const JointGapOf meets = JointGap(upper, lower, a, b);
        CHECK(!meets.apart && Near(meets.gap, 0) && !meets.swapped);
        lower.at = { 0, 0, -0.27f };                                   // a skeleton sized 0.9
        const JointGapOf sized = JointGap(upper, lower, a, b);
        CHECK(sized.apart && Near(sized.gap, 0.1f) && !sized.swapped);
        const JointGapOf back = JointGap(lower, upper, a, b);
        CHECK(back.swapped && back.apart && Near(back.gap, 0.1f));
        // Under the 8 % line: not apart. Far past the 50 % line: reported as it is.
        lower.at = { 0, 0, -0.29f };
        CHECK(!JointGap(upper, lower, a, b).apart);
        lower.at = { 0, 0, 0.0f };
        CHECK(JointGap(upper, lower, a, b).gap > kJointGapWrong);
    }
    {   // A turned body: its pivot is read on its own axes. The lower body turned 90 degrees about x (its y points down): its pivot
        // (0, -0.12, 0) lands at -0.33, against a's -0.30, so 0.03 of the longer 0.12.
        Frame upper, lower;
        upper.at = { 0, 0, -0.2f };
        lower.axis = { Vec{ 1, 0, 0 }, Vec{ 0, 0, -1 }, Vec{ 0, 1, 0 } };
        lower.at = { 0, 0, -0.45f };
        const JointGapOf turned = JointGap(upper, lower, Vec{ 0, 0, -0.1f }, Vec{ 0, -0.12f, 0 });
        CHECK(turned.apart && !turned.swapped && Near(turned.gap, 0.03f / 0.12f));
    }
    {   // Too short to say: nothing.
        CHECK(!JointGap(Frame{}, Frame{}, Vec{}, Vec{}).apart);
    }
    std::printf("DrsTests passed\n");
    return 0;
}
