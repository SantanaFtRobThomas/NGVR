#pragma once
#include "ArmLogic.h"
#include "HandLogic.h"
#include "WristLogic.h"
#include <chrono>

namespace ngvr::hands
{
    namespace m = math;

    Xform ToXform(const RE::NiTransform& a_t);
    void FromXform(const Xform& a_x, RE::NiTransform& a_t);

    int FindBone(const RE::BSFlattenedBoneTree* a_tree, const char* a_name);
    Xform LocalOf(const RE::BSFlattenedBoneTree* a_tree, int a_i);
    Xform WorldOf(const RE::BSFlattenedBoneTree* a_tree, int a_i);
    void PutLocal(RE::BSFlattenedBoneTree* a_tree, int a_i, const Xform& a_local);
    // from the locals alone: the worlds are what was last drawn, not the pose the animation just wrote
    Xform ModelOf(const RE::BSFlattenedBoneTree* a_tree, int a_i);

    struct Arm
    {
        int collar = -1, upper = -1, fore1 = -1, fore2 = -1, fore3 = -1, hand = -1;
        int chest = -1;
        float upperLength = 0, foreLength = 0;
        bool handOnFore1 = false;          // the hand's parent is ForeArm1, with ForeArm2 and ForeArm3 beside it (the power armor body's skeleton)
        float handLength = 0;
        Xform collarAtRest, upperAtRest;   // as found, to undo a fold, and where bFrikArms' shoulder reach starts from each frame
    };

    // one per place an arm is solved, passed once a frame, or the smoothing would go faster
    struct ArmIk
    {
        arm::Twist twist;
        std::chrono::steady_clock::time_point last{};
        float turn = 0;
        std::chrono::steady_clock::time_point turnAt{};
    };

    Arm ArmOf(const RE::BSFlattenedBoneTree* a_tree, int a_side);

    // before [Hands] fArmScale, as PoseArm lays it
    float ForearmLength(const Arm& a_arm);

    // call before the tree's update that PoseArm reads
    void UnfoldArm(RE::BSFlattenedBoneTree* a_tree, const Arm& a_arm);

    // in the tree's world; a_ik is ignored with a fold or a given elbow
    void PoseArm(RE::BSFlattenedBoneTree* a_tree, const Arm& a_arm, int a_side, const Xform& a_hand, const m::Mat3& a_body, bool a_fold = false,
        const m::Vec3* a_shoulder = nullptr, const m::Vec3* a_elbow = nullptr, ArmIk* a_ik = nullptr, float a_elbowForearm = 0,
        const arm::wrist::Limit& a_wrist = {});
}
