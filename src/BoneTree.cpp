// BoneTree.cpp - see BoneTree.h.
#include "BoneTree.h"

#include "Config.h"

namespace ngvr::hands
{
    Xform ToXform(const RE::NiTransform& a_t)
    {
        Xform x;
        for (int i = 0; i < 3; ++i) { x.r.m[0][i] = a_t.rotate.entry[i].x; x.r.m[1][i] = a_t.rotate.entry[i].y; x.r.m[2][i] = a_t.rotate.entry[i].z; }
        x.t = { a_t.translate.x, a_t.translate.y, a_t.translate.z };
        x.s = a_t.scale;
        return x;
}

void FromXform(const Xform& a_x, RE::NiTransform& a_t)
{
        for (int i = 0; i < 3; ++i) { a_t.rotate.entry[i].x = a_x.r.m[0][i]; a_t.rotate.entry[i].y = a_x.r.m[1][i]; a_t.rotate.entry[i].z = a_x.r.m[2][i]; }
        a_t.translate = { a_x.t.x, a_x.t.y, a_x.t.z };
        a_t.scale = a_x.s;
}

int FindBone(const RE::BSFlattenedBoneTree* a_tree, const char* a_name)
{
        for (int i = 0; i < a_tree->boneCount; ++i) {
            if (_stricmp(a_tree->bone[i].name.c_str(), a_name) == 0) return i;
        }
        return -1;
}

Xform LocalOf(const RE::BSFlattenedBoneTree* a_tree, int a_i)
{
        const auto& b = a_tree->bone[a_i];
        return ToXform(b.node ? b.node->local : b.local);
}

Xform WorldOf(const RE::BSFlattenedBoneTree* a_tree, int a_i)
{
        const auto& b = a_tree->bone[a_i];
        return ToXform(b.node ? b.node->world : b.world);
}

void PutLocal(RE::BSFlattenedBoneTree* a_tree, int a_i, const Xform& a_local)
{
        auto& b = a_tree->bone[a_i];
        FromXform(a_local, b.node ? b.node->local : b.local);
}

Arm ArmOf(const RE::BSFlattenedBoneTree* a_tree, int a_side)
{
        const char* const names[2][5] = { { "LArm_UpperArm", "LArm_ForeArm1", "LArm_ForeArm2", "LArm_ForeArm3", "LArm_Hand" }, { "RArm_UpperArm", "RArm_ForeArm1", "RArm_ForeArm2", "RArm_ForeArm3", "RArm_Hand" } };
        Arm a;
        a.upper = FindBone(a_tree, names[a_side][0]); a.fore1 = FindBone(a_tree, names[a_side][1]); a.fore2 = FindBone(a_tree, names[a_side][2]); a.fore3 = FindBone(a_tree, names[a_side][3]); a.hand = FindBone(a_tree, names[a_side][4]);
        if (a.upper < 0 || a.fore1 < 0 || a.fore2 < 0 || a.fore3 < 0 || a.hand < 0) { REX::WARN("hands: arm {} of this skeleton has missing bones", a_side); a.upper = -1; return a; }
        a.collar = FindBone(a_tree, a_side == 1 ? "RArm_Collarbone" : "LArm_Collarbone");
            if (a.collar >= 0) a.collarAtRest = LocalOf(a_tree, a.collar);
            a.upperAtRest = LocalOf(a_tree, a.upper);
            a.upperLength = m::Length(LocalOf(a_tree, a.fore1).t);
        a.foreLength = m::Length(LocalOf(a_tree, a.fore2).t) + m::Length(LocalOf(a_tree, a.fore3).t) + m::Length(LocalOf(a_tree, a.hand).t);
        return a;
}

void UnfoldArm(RE::BSFlattenedBoneTree* a_tree, const Arm& a_arm)
    {
        if (a_arm.upper < 0) return;
        if (a_arm.collar >= 0) PutLocal(a_tree, a_arm.collar, a_arm.collarAtRest);
        PutLocal(a_tree, a_arm.upper, a_arm.upperAtRest);
    }

    void PoseArm(RE::BSFlattenedBoneTree* a_tree, const Arm& a_arm, int a_side, const Xform& a_hand, const m::Mat3& a_body, bool a_fold,
        const m::Vec3* a_shoulder, const m::Vec3* a_elbow)
{
        const auto& s = GetSettings();
        const int parent = a_tree->bone[a_arm.upper].parent;
        if (parent < 0) return;
        const Xform parentWorld = WorldOf(a_tree, parent);
        const m::Vec3 shoulder = a_shoulder ? *a_shoulder : WorldOf(a_tree, a_arm.upper).t;
        const float sign = a_side == 1 ? 1.0f : -1.0f;
        const m::Vec3 hint = m::Mul(a_body, m::Vec3{ sign * s.elbowOut, -s.elbowBack, -s.elbowDown });
        const m::Vec3 elbow = a_elbow ? *a_elbow : SolveElbow(shoulder, a_hand.t, a_arm.upperLength * s.armScale, a_arm.foreLength * s.armScale, hint);

        const m::Vec3 ux = m::Normalized(m::Sub(elbow, shoulder));
        const m::Vec3 fx = m::Normalized(m::Sub(a_hand.t, elbow));
        // An arm's bones bend towards their own +y and hinge about +z (measured on both arms).
        m::Vec3 inner = m::Sub(fx, m::Scale(ux, m::Dot(fx, ux)));
        if (m::Length(inner) < 1e-3f) inner = m::Sub(m::Scale(hint, -1), m::Scale(ux, m::Dot(hint, ux) * -1));
        inner = m::Normalized(inner);
        const m::Vec3 hinge = m::Cross(ux, inner);
        const m::Mat3 upperRot = m::FromColumns(ux, inner, hinge);
        const m::Mat3 foreRot = m::FromColumns(fx, m::Cross(hinge, fx), hinge);

        // The wrist's roll against the forearm, some of it taken up along the forearm. At rest the hand lies a quarter turn round from the forearm (right +, left -).
        const m::Mat3 neutral = RollX(foreRot, sign * m::Rad(90));
        const float roll = RollBetween(neutral, a_hand.r, 1) * s.forearmTwist * 0.5f;
        const m::Mat3 fore2Rot = RollX(foreRot, roll);
        const m::Mat3 fore3Rot = RollX(fore2Rot, roll);

        const float forearm = m::Length(m::Sub(a_hand.t, elbow));
        constexpr float kFolded = 0.01f;
    const bool fold = a_fold && a_arm.collar >= 0 && a_tree->bone[a_arm.collar].parent >= 0;
    const Xform upperWorld{ upperRot, fold ? elbow : shoulder, fold ? kFolded : 1 };
        const Xform fore1World{ foreRot, elbow, 1 };
        const Xform fore2World{ fore2Rot, m::Add(elbow, m::Scale(fx, forearm / 3)), 1 };
        const Xform fore3World{ fore3Rot, m::Add(elbow, m::Scale(fx, forearm * 2 / 3)), 1 };
        if (fold) {
            Xform collarWorld = parentWorld;
            collarWorld.t = elbow;
            collarWorld.s = kFolded;
            PutLocal(a_tree, a_arm.collar, Compose(Inverse(WorldOf(a_tree, a_tree->bone[a_arm.collar].parent)), collarWorld));
            PutLocal(a_tree, a_arm.upper, Compose(Inverse(collarWorld), upperWorld));
        } else {
            PutLocal(a_tree, a_arm.upper, Compose(Inverse(parentWorld), upperWorld));
        }
        PutLocal(a_tree, a_arm.fore1, Compose(Inverse(upperWorld), fore1World));
        PutLocal(a_tree, a_arm.fore2, Compose(Inverse(fore1World), fore2World));
        PutLocal(a_tree, a_arm.fore3, Compose(Inverse(fore2World), fore3World));
        PutLocal(a_tree, a_arm.hand, Compose(Inverse(fore3World), a_hand));
}

}
