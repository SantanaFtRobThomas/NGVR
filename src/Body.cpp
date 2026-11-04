// Body.cpp - the third-person model as your own body. The game keeps it, posed by its own graph, and culled in first person.
//
// It's shown, stood under the head and its arms laid on the same hands as the first-person ones. The first-person pass draws its arms and weapon over
// the world, so those show where the two overlap. See HANDOFF, "The body".
#include "Body.h"

#include "BodyLogic.h"
#include "BoneTree.h"
#include "Camera.h"
#include "Config.h"
#include "Hands.h"

namespace ngvr::body
{
    namespace
    {
        namespace m = math;

        struct Bones
        {
            RE::BSFlattenedBoneTree* tree = nullptr;
            RE::NiAVObject* face = nullptr;
            hands::Arm arm[2];
            RE::NiAVObject* weapon = nullptr;
            float eyes = 0;   // the camera bone's height in the model, at its own size
            int com = -1;
            int thigh[2]{ -1, -1 }, calf[2]{ -1, -1 }, foot[2]{ -1, -1 };
        };

        Bones& BonesOf(RE::NiAVObject* a_third, RE::BSFlattenedBoneTree* a_tree)
        {
            static Bones s;
            if (s.tree == a_tree) return s;
            s = {};
            s.tree = a_tree;
            static RE::BSFixedString s_face{ "BSFaceGenNiNodeSkinned" };
            s.face = a_third->GetObjectByName(s_face);
            for (int i = 0; i < 2; ++i) s.arm[i] = hands::ArmOf(a_tree, i);
            const int weapon = hands::FindBone(a_tree, "Weapon");
            if (weapon >= 0) s.weapon = a_tree->bone[weapon].node.get();
            const auto bone = [&](const char* a_name) { const int i = hands::FindBone(a_tree, a_name); return i < 0 ? hands::Xform{} : hands::WorldOf(a_tree, i); };
            const auto ground = a_third->world.translate;
            for (const char* name : { "COM", "SPINE2", "Chest", "Neck", "Head", "Camera", "LLeg_Calf", "LLeg_Foot", "RArm_UpperArm" }) {
                const auto at = bone(name);
                REX::INFO("body: {} at ({:.1f} {:.1f} {:.1f}) from the root", name, at.t.x - ground.x, at.t.y - ground.y, at.t.z - ground.z);
            }
            s.com = hands::FindBone(a_tree, "COM");
            const char* const legs[2][3] = { { "LLeg_Thigh", "LLeg_Calf", "LLeg_Foot" }, { "RLeg_Thigh", "RLeg_Calf", "RLeg_Foot" } };
            for (int i = 0; i < 2; ++i) { s.thigh[i] = hands::FindBone(a_tree, legs[i][0]); s.calf[i] = hands::FindBone(a_tree, legs[i][1]); s.foot[i] = hands::FindBone(a_tree, legs[i][2]); }
            const int camera = hands::FindBone(a_tree, "Camera");
            s.eyes = camera >= 0 ? hands::LocalOf(a_tree, camera).t.z : 0;
            REX::INFO("body: a skeleton of {} bones; arms {} and {}; {} head, {} weapon bone", a_tree->boneCount, s.arm[0].upper, s.arm[1].upper, s.face ? "a" : "no", s.weapon ? "a" : "no");
            return s;
        }

        // The feet where they are, a_crouch lower hips above them: each leg's two bones turned the least that gets the knee to where it must go.
        void Crouch(RE::NiAVObject* a_third, const Bones& a_b, float a_crouch, const m::Mat3& a_body, RE::NiUpdateData& a_data)
        {
            auto* tree = a_b.tree;
            if (a_b.com < 0) return;
            hands::Xform feet[2];
            for (int i = 0; i < 2; ++i) if (a_b.foot[i] >= 0) feet[i] = hands::WorldOf(tree, a_b.foot[i]);
            hands::Xform com = hands::WorldOf(tree, a_b.com);
            com.t.z -= a_crouch;
            const int parent = tree->bone[a_b.com].parent;
            hands::PutLocal(tree, a_b.com, parent >= 0 ? hands::Compose(hands::Inverse(hands::WorldOf(tree, parent)), com) : hands::Compose(hands::Inverse(hands::ToXform(tree->world)), com));
            a_third->UpdateDownwardPass(a_data, 0);
            const auto& s = GetSettings();
            const m::Vec3 forward = m::Mul(a_body, m::Vec3{ 0, 1, 0 });
            const m::Vec3 right = m::Mul(a_body, m::Vec3{ 1, 0, 0 });
            for (int i = 0; i < 2; ++i) {
                if (a_b.thigh[i] < 0 || a_b.calf[i] < 0 || a_b.foot[i] < 0) continue;
                hands::Xform thigh = hands::WorldOf(tree, a_b.thigh[i]);
                const hands::Xform calf = hands::WorldOf(tree, a_b.calf[i]);
                const hands::Xform foot = hands::WorldOf(tree, a_b.foot[i]);
                const float upper = m::Length(m::Sub(calf.t, thigh.t)), lower = m::Length(m::Sub(foot.t, calf.t));
                const m::Vec3 hint = m::Add(forward, m::Scale(right, (i == 1 ? 1.0f : -1.0f) * s.bodyKneeOut));
                const m::Vec3 knee = hands::SolveElbow(thigh.t, feet[i].t, upper, lower, hint);
                hands::Xform newThigh = thigh;
                newThigh.r = TurnedBy(thigh.r, m::Sub(calf.t, thigh.t), m::Sub(knee, thigh.t));
                hands::Xform newCalf = calf;
                newCalf.t = knee;
                newCalf.r = TurnedBy(calf.r, m::Sub(foot.t, calf.t), m::Sub(feet[i].t, knee));
                const int hip = tree->bone[a_b.thigh[i]].parent;
                if (hip < 0) continue;
                hands::PutLocal(tree, a_b.thigh[i], hands::Compose(hands::Inverse(hands::WorldOf(tree, hip)), newThigh));
                hands::PutLocal(tree, a_b.calf[i], hands::Compose(hands::Inverse(newThigh), newCalf));
                hands::PutLocal(tree, a_b.foot[i], hands::Compose(hands::Inverse(newCalf), feet[i]));
            }
        }

        void Show(RE::NiAVObject* a_node, bool a_show)
        {
            if (a_node && a_node->GetAppCulled() == a_show) a_node->SetAppCulled(!a_show);
        }
    }

    void Update()
    {
        const auto& s = GetSettings();
        if (!s.bodyEnabled) return;
        auto* me = RE::PlayerCharacter::GetSingleton();
        auto* third = me ? me->Get3D(false) : nullptr;
        auto* tree = third ? RE::BSUtilities::GetFlattenedBoneTree(third) : nullptr;
        if (!tree) return;
        auto& bones = BonesOf(third, tree);
        auto* cam = RE::PlayerCamera::GetSingleton();
        const bool first = cam && cam->currentState && cam->currentState->id.get() == RE::CameraState::kFirstPerson;
        if (!first) {
            // The model is the game's to show from out there, whole.
            Show(bones.face, true);
            Show(bones.weapon, true);
            return;
        }
        Show(third, true);
        Show(bones.face, !s.bodyHideHead);
        Show(bones.weapon, !s.bodyHideWeapon);

        const auto& at = hands::LastTargets();
        if (!at.valid) return;
        const m::Vec3 location{ me->data.location.x, me->data.location.y, me->data.location.z };
        const m::Vec3 head = m::Add(location, at.head);

        // The heading follows the head's past a dead zone.
        static auto s_last = std::chrono::steady_clock::now();
        static float s_heading = at.heading;
        const auto now = std::chrono::steady_clock::now();
        const float dt = std::chrono::duration<float>(now - s_last).count();
        s_last = now;
        s_heading = StepHeading(s_heading, at.heading, m::Rad(s.bodyYawDeadzoneDegrees), m::Rad(s.bodyYawDegreesPerSecond), dt);

        // Its size: fixed, or measured from the head each time you recentre.
        static float s_scale = 1;
        static int s_recentres = -1;
        if (const int recentres = Recentres(); recentres != s_recentres) {
            s_recentres = recentres;
            s_scale = s.bodyScale > 0 ? s.bodyScale : ScaleToHead(at.head.z, bones.eyes, s.bodyScaleLeast, s.bodyScaleMost);
            REX::INFO("body: head at {:.1f} units, the model's eyes at {:.1f}: scale {:.3f}", at.head.z, bones.eyes, s_scale);
        }

        hands::Xform root = RootUnderHead(head, location.z, s_heading, s.bodyBack, s.bodyUp, s_scale);
        const hands::Xform view = s.bodySelfieMetres > 0 ? SelfieOf(head, at.heading, s.bodySelfieMetres * m::kUnitsPerMetre * s.worldScale) : hands::Xform{};
        root = hands::Compose(view, root);
        hands::FromXform(third->parent ? hands::Compose(hands::Inverse(hands::ToXform(third->parent->world)), root) : root, third->local);
        RE::NiUpdateData data;
        // The hips as the game's animation left them. If it hasn't been round since, that's still last frame's drop, so it comes off.
        if (bones.com >= 0) {
            static m::Vec3 s_wrote, s_was;
            const m::Vec3 now3 = hands::LocalOf(tree, bones.com).t;
            if (m::Length(m::Sub(now3, s_wrote)) < 1e-3f) { auto local = hands::LocalOf(tree, bones.com); local.t = s_was; hands::PutLocal(tree, bones.com, local); }
            else s_was = now3;
            third->UpdateDownwardPass(data, 0);
            const float crouch = CrouchOf(at.head.z - s.bodyUp, bones.eyes * s_scale, s.bodyCrouchMost);
            if (crouch > 0.01f) { Crouch(third, bones, crouch, root.r, data); s_wrote = hands::LocalOf(tree, bones.com).t; }
            else s_wrote = { 1e9f, 1e9f, 1e9f };
        }
        third->UpdateDownwardPass(data, 0);

        if (s.bodyArms) {
            for (int i = 0; i < 2; ++i) {
                if (!at.tracked[i] || bones.arm[i].upper < 0) continue;
                hands::Xform hand = at.hand[i];
                hand.t = m::Add(hand.t, location);
                if (s.bodyHideHands && s.bodySelfieMetres <= 0) hand.s = 0.01f;   // the first-person hand is there; this one would show around its fingers
                hands::PoseArm(tree, bones.arm[i], i, hands::Compose(view, hand), root.r);
            }
            third->UpdateDownwardPass(data, 0);
        }
    }
}
