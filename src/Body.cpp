// Body.cpp - the third-person model as your own body. The game keeps it, posed by its own graph, and culled in first person.
//
// It's shown, stood under the head and its arms laid on the same hands as the first-person ones. The first-person pass draws its arms and weapon over
// the world, so those show where the two overlap. See HANDOFF, "The body".
#include "Body.h"
#include "Forever.h"

#include "GameState.h"

#include "BodyLogic.h"
#include "HolstersLogic.h"
#include "PostureLogic.h"
#include "BoneTree.h"
#include "Camera.h"
#include "Config.h"
#include "Hands.h"
#include "Holsters.h"
#include "Rays.h"

#include <format>
#include <string>

namespace ngvr::body
{
    namespace
    {
        std::atomic<float> g_scale{ 0.0f };   // the model's size as last shown, for Scale()
        // [Holsters]: the anchors as last drawn, and when
        std::mutex                            g_anchorsMutex;
        Anchors                               g_anchors;
        std::chrono::steady_clock::time_point g_anchorsAt{};
        namespace m = math;

        struct Bones
        {
            RE::BSFlattenedBoneTree* tree = nullptr;
            int boneCount = 0;
            hands::Arm arm[2];
            int weapon = -1;
            float eyes = 0;   // the camera bone's height in the model, at its own size
            int com = -1;
            int thigh[2]{ -1, -1 }, calf[2]{ -1, -1 }, foot[2]{ -1, -1 };
            // As first seen, which the game's animation doesn't touch again while you're in first person. The legs start from here each frame.
            hands::Xform comRest, thighRest[2], calfRest[2], footRest[2];
            int spine1 = -1, spine2 = -1, neck = -1, head = -1;
            int anchor[holsters::kBones]{ -1, -1, -1, -1, -1, -1 };   // [Holsters]: the bones its slots hang on
            hands::Xform spine1Rest, spine2Rest, headRest;
            m::Vec3 neckOnRoot;
            m::Vec3 spineToNeck{};        // SPINE1 to the neck at rest, on the root, in the model's units: what [Body] bFrikPosture pitches about
            hands::Xform footOnRoot[2];   // where each foot stands, on the root
            bool legs = false;
        };

        Bones g_bones;

        // The rest pose is what the game's animation left it in, the first time a skeleton is seen in first person. That's only good once:
        // power armor rebuilds the skeleton, and the new one comes posed mid-step with its camera bone off on the exit's camera move, which made
        // a body 7% too small. So each kind of skeleton keeps its first rest for the session.
        Bones& BonesOf(RE::NiAVObject* a_third, RE::BSFlattenedBoneTree* a_tree)
        {
            auto& s = g_bones;
            // The address alone won't do: a load can free one skeleton and allocate a different kind in its place.
            if (s.tree == a_tree && s.boneCount == a_tree->boneCount) return s;
            static std::map<int, Bones> s_kinds;
            auto* const me = RE::PlayerCharacter::GetSingleton();
            const int kind = a_tree->boneCount * 2 + (me && me->GetSex() == RE::SEX::kFemale ? 1 : 0);
            if (const auto seen = s_kinds.find(kind); seen != s_kinds.end()) {
                s = seen->second;
                s.tree = a_tree;
                REX::INFO("body: a skeleton of {} bones again, at the rest pose it first had", a_tree->boneCount);
                return s;
            }
            s = {};
            s.tree = a_tree;
            s.boneCount = a_tree->boneCount;
            for (int i = 0; i < 2; ++i) s.arm[i] = hands::ArmOf(a_tree, i);
            s.weapon = hands::FindBone(a_tree, "Weapon");
            for (int i = 0; i < holsters::kBones; ++i) s.anchor[i] = hands::FindBone(a_tree, std::string(holsters::kBoneNames[i]).c_str());
            s.spine1 = hands::FindBone(a_tree, "SPINE1"); s.spine2 = hands::FindBone(a_tree, "SPINE2"); s.neck = hands::FindBone(a_tree, "Neck"); s.head = hands::FindBone(a_tree, "Head");
            if (s.spine1 >= 0 && s.spine2 >= 0 && s.neck >= 0) {
                s.spine1Rest = hands::LocalOf(a_tree, s.spine1);
                s.spine2Rest = hands::LocalOf(a_tree, s.spine2);
                if (s.head >= 0) s.headRest = hands::LocalOf(a_tree, s.head);
                s.neckOnRoot = hands::Apply(hands::Inverse(hands::ToXform(a_third->world)), hands::WorldOf(a_tree, s.neck).t);
                s.spineToNeck = m::Sub(s.neckOnRoot, hands::Apply(hands::Inverse(hands::ToXform(a_third->world)), hands::WorldOf(a_tree, s.spine1).t));
            }
            const auto bone = [&](const char* a_name) { const int i = hands::FindBone(a_tree, a_name); return i < 0 ? hands::Xform{} : hands::WorldOf(a_tree, i); };
            const auto ground = a_third->world.translate;
            for (const char* name : { "COM", "SPINE2", "Chest", "Neck", "Head", "Camera", "LLeg_Calf", "LLeg_Foot", "RArm_UpperArm" }) {
                const auto at = bone(name);
                REX::INFO("body: {} at ({:.1f} {:.1f} {:.1f}) from the root", name, at.t.x - ground.x, at.t.y - ground.y, at.t.z - ground.z);
            }
            s.com = hands::FindBone(a_tree, "COM");
            const char* const legs[2][3] = { { "LLeg_Thigh", "LLeg_Calf", "LLeg_Foot" }, { "RLeg_Thigh", "RLeg_Calf", "RLeg_Foot" } };
            for (int i = 0; i < 2; ++i) { s.thigh[i] = hands::FindBone(a_tree, legs[i][0]); s.calf[i] = hands::FindBone(a_tree, legs[i][1]); s.foot[i] = hands::FindBone(a_tree, legs[i][2]); }
            s.legs = s.com >= 0;
            for (int i = 0; i < 2; ++i) if (s.thigh[i] < 0 || s.calf[i] < 0 || s.foot[i] < 0) s.legs = false;
            if (s.legs) {
                s.comRest = hands::LocalOf(a_tree, s.com);
                const hands::Xform rootAtRest = hands::Inverse(hands::ToXform(a_third->world));
                for (int i = 0; i < 2; ++i) {
                    s.thighRest[i] = hands::LocalOf(a_tree, s.thigh[i]);
                    s.calfRest[i] = hands::LocalOf(a_tree, s.calf[i]);
                    s.footRest[i] = hands::LocalOf(a_tree, s.foot[i]);
                    s.footOnRoot[i] = hands::Compose(rootAtRest, hands::WorldOf(a_tree, s.foot[i]));
                }
            } else REX::WARN("body: this skeleton has missing leg bones; the legs stay as they are");
            const int camera = hands::FindBone(a_tree, "Camera");
            if (camera >= 0 && s.head >= 0) {
                const m::Vec3 onRoot = hands::LocalOf(a_tree, camera).t;   // the camera bone's parent is the root
                const m::Vec3 head = hands::Apply(hands::Inverse(hands::ToXform(a_third->world)), hands::WorldOf(a_tree, s.head).t);
                s.eyes = EyesOf(onRoot, head, 20);
            } else if (camera >= 0) s.eyes = hands::LocalOf(a_tree, camera).t.z;
            REX::INFO("body: a skeleton of {} bones; arms {} and {}; {} head, weapon bone {}", a_tree->boneCount, s.arm[0].upper, s.arm[1].upper, a_third->GetObjectByName(RE::BSFixedString{ "BSFaceGenNiNodeSkinned" }) ? "a" : "no", s.weapon);
            s_kinds[kind] = s;
            return s;
        }

        // A leg from its hip to a_foot: each of its two bones turned the least, from where they rest, to get the knee to where it must go. The foot takes a_foot's rotation.
        void LayLeg(const Bones& a_b, int a_i, const hands::Xform& a_foot, const m::Vec3& a_hint)
        {
            auto* tree = a_b.tree;
            const int hip = tree->bone[a_b.thigh[a_i]].parent;
            if (hip < 0) return;
            const hands::Xform thigh = hands::WorldOf(tree, a_b.thigh[a_i]);
            const hands::Xform calf = hands::WorldOf(tree, a_b.calf[a_i]);
            const hands::Xform foot = hands::WorldOf(tree, a_b.foot[a_i]);
            const float upper = m::Length(m::Sub(calf.t, thigh.t)), lower = m::Length(m::Sub(foot.t, calf.t));
            hands::Xform to = a_foot;
            to.t = WithinReach(thigh.t, to.t, (upper + lower) * 0.998f);
            const m::Vec3 knee = hands::SolveElbow(thigh.t, to.t, upper, lower, a_hint);
            hands::Xform newThigh = thigh;
            newThigh.r = TurnedBy(thigh.r, m::Sub(calf.t, thigh.t), m::Sub(knee, thigh.t));
            hands::Xform newCalf = calf;
            newCalf.t = knee;
            newCalf.r = TurnedBy(calf.r, m::Sub(foot.t, calf.t), m::Sub(to.t, knee));
            hands::PutLocal(tree, a_b.thigh[a_i], hands::Compose(hands::Inverse(hands::WorldOf(tree, hip)), newThigh));
            hands::PutLocal(tree, a_b.calf[a_i], hands::Compose(hands::Inverse(newThigh), newCalf));
            hands::PutLocal(tree, a_b.foot[a_i], hands::Compose(hands::Inverse(newCalf), to));
        }

        void Show(RE::NiAVObject* a_node, bool a_show)
        {
            if (a_node && a_node->GetAppCulled() == a_show) a_node->SetAppCulled(!a_show);
        }

        RE::NiAVObject* WeaponOf(const Bones& a_b)
        {
            return a_b.weapon >= 0 ? a_b.tree->bone[a_b.weapon].node.get() : nullptr;
        }

        // [Body] bLogFace (dev): each shape under the face node, its flags (1 = culled), fade and scale, logged as they change.
        void Describe(RE::NiAVObject* a_object, int a_depth, std::string& a_out)
        {
            if (!a_object || a_depth > 8) return;
            a_out += std::format(" {}{}[{:#x} fade {:.2f} scale {:.2f}]", std::string(a_depth, '>'), a_object->name.c_str(), a_object->GetFlags(), a_object->fadeAmount, a_object->local.scale);
            if (auto* node = a_object->IsNode())
                for (auto& child : node->children) Describe(child.get(), a_depth + 1, a_out);
        }

        void LogFace(RE::NiAVObject* a_third, int a_state)
        {
            static RE::BSFixedString& s_face = Forever<RE::BSFixedString>("BSFaceGenNiNodeSkinned");
            static std::string s_said;
            static auto s_next = std::chrono::steady_clock::time_point{};
            const auto now = std::chrono::steady_clock::now();
            if (now < s_next) return;
            s_next = now + std::chrono::milliseconds(500);
            std::string what;
            Describe(a_third->GetObjectByName(s_face), 0, what);
            if (what.empty()) what = " none";
            if (what == s_said) return;
            s_said = what;
            REX::INFO("body: the face node, camera state {}:{} ([Body] bLogFace)", a_state, what);
        }

        // What's worn in the listed biped slots (armor slot numbers less 30): the camera is inside a helmet as much as a head.
        void ShowHeadParts(RE::Actor* a_me, RE::NiAVObject* a_third, bool a_show)
        {
            const auto& s = GetSettings();
            // Looked up each time and never kept: the game replaces the face behind our back, and a load frees it. Keeping it crashed on loading a save.
            static RE::BSFixedString& s_face = Forever<RE::BSFixedString>("BSFaceGenNiNodeSkinned");
            Show(a_third->GetObjectByName(s_face), a_show);
            if (auto* biped = a_me->biped.get()) {
                for (const int slot : s.bodyHideSlots) {
                    const int index = slot - 30;
                    if (index < 0 || index >= static_cast<int>(RE::BIPED_OBJECT::kEditorTotal)) continue;
                    Show(biped->object[index].partClone.get(), a_show);
                }
            }
            // Power armor's helmets are skinned straight onto the model, so no slot has them. A look once a second finds what's put on
            // later, ten times a second in the armor: once a second left its helmet round the view for most of a second after getting
            // in (pau25, pau26).
            static bool s_was = true;
            static auto s_next = std::chrono::steady_clock::time_point{};
            const auto now = std::chrono::steady_clock::now();
            if (a_show == s_was && now < s_next) return;
            s_was = a_show;
            s_next = now + (RE::PowerArmor::ActorInPowerArmor(*a_me) ? std::chrono::milliseconds(100) : std::chrono::milliseconds(1000));
            const auto check = [&](RE::NiAVObject* a_shape) { if (a_shape && NameHasAny(a_shape->name.c_str(), s.bodyHideShapes)) Show(a_shape, a_show); };
            auto* root = a_third->IsNode();
            if (!root) return;
            for (auto& child : root->children) {
                check(child.get());
                if (auto* inner = child ? child->IsNode() : nullptr) for (auto& shape : inner->children) check(shape.get());
            }
        }
    }

    namespace
    {
        void UpdateBody();

        // Objects under a_root, down to a_most levels, whose names have one of a_words: hidden while a_hide, and shown again after, only
        // those this hid. Looked at ten times a second, since an armor's pieces come a moment after its skeleton (pad3: none at the first
        // look, the chest hidden by the next, a second later then); a change in what's found is logged.
        // What this hid is kept by address, never read through (a load frees the model, as ShowHeadParts says), and shown again only if
        // it's found again then: one the game had hidden itself stays hidden, and so does one on a model of before.
        struct HiddenByName
        {
            bool                                  hidden = false;
            std::chrono::steady_clock::time_point next{};
            std::string                           named;
            std::vector<const void*>              ours;
        };
        void FindNamed(RE::NiAVObject* a_node, const std::vector<std::string>& a_words, int a_depth, int a_most, std::vector<RE::NiAVObject*>& a_out)
        {
            auto* node = a_node ? a_node->IsNode() : nullptr;
            if (!node) return;
            for (auto& child : node->children) {
                if (!child) continue;
                if (NameHasAny(child->name.c_str(), a_words)) { a_out.push_back(child.get()); continue; }
                if (a_depth < a_most) FindNamed(child.get(), a_words, a_depth + 1, a_most, a_out);
            }
        }
        void HideNamed(HiddenByName& a_state, RE::NiAVObject* a_root, const std::vector<std::string>& a_words, int a_most, bool a_hide, std::string_view a_key,
            std::string_view a_hidden = "in power armor, its pieces hidden", std::string_view a_shown = "the armor's pieces shown again")
        {
            if (a_words.empty() || (!a_hide && !a_state.hidden) || !a_root) return;   // nothing of ours to put back
            const auto now = std::chrono::steady_clock::now();
            if (a_hide == a_state.hidden && now < a_state.next) return;
            a_state.hidden = a_hide;
            a_state.next = now + std::chrono::milliseconds(100);
            std::vector<RE::NiAVObject*> found;
            FindNamed(a_root, a_words, 1, a_most, found);
            std::string named;
            for (auto* object : found) {
                const bool ours = std::ranges::find(a_state.ours, static_cast<const void*>(object)) != a_state.ours.end();
                if (a_hide) {
                    if (!ours && object->GetAppCulled()) continue;   // the game's
                    if (!ours) a_state.ours.push_back(object);
                } else if (!ours) continue;
                Show(object, !a_hide);
                named += std::format(" '{}'", object->name.c_str());
            }
            if (!a_hide) a_state.ours.clear();
            named.insert(0, a_hide ? "h" : "s");   // logged again when the list or the way changes (pau21's back-in hid the same five, unlogged)
            if (named != a_state.named)
                REX::INFO("body: {} ([Body] {}):{}", a_hide ? a_hidden : a_shown, a_key, named.size() == 1 ? std::string(" none named so") : named.substr(1));
            a_state.named = named;
        }

        // [Body] sPowerArmorHideShapes: the armor's own pieces on the third-person model, at any depth (its plates at the first, as its
        // helmet hangs; the frame, PAFrame01, at the second; the T-60's headlamp, PA_T60_HeadLamp, at the ninth, on the head bone's
        // p-Headlamp, the piece floating above the view in pau14), hidden while in it in first person; its chest piece is in the way
        // looking down (the user's play test, 2026-11-12).
        void ShowArmorParts(RE::NiAVObject* a_third, bool a_hide)
        {
            static HiddenByName s_state;
            HideNamed(s_state, a_third, GetSettings().bodyArmorHideShapes, 64, a_hide, "sPowerArmorHideShapes");   // 64: any depth
        }

        // [Body] bHideLowPipboy: with bArms the body's own low Pip-Boy ('PipboyBodyLowPlayer', its shapes under the skeleton) is on the
        // same wrist as the first person's, round it. DLSS off, lpb4 and lpb6 hidden alike, lpb5 drawn: its edge a thin rim round the
        // first person's silhouette, the surface the first person's in all three. The user's F10s of 2026-11-27 18:49 had both drawn;
        // the mottled patch on its top there shows with it hidden too (lpb7, lpb8), its own texture. Hidden in first person, shown again
        // outside it.
        void ShowLowPipboy(RE::NiAVObject* a_third, bool a_hide)
        {
            static HiddenByName s_state;
            static const std::vector<std::string> s_words{ "PipboyBodyLowPlayer" };
            HideNamed(s_state, a_third, s_words, 64, a_hide, "bHideLowPipboy", "the body's low Pip-Boy hidden, the first person's on that wrist",
                "the body's low Pip-Boy shown again");
        }
    }

    float Scale() { return g_scale; }

    bool LastAnchors(Anchors& a_out)
    {
        std::scoped_lock l(g_anchorsMutex);
        if (g_anchorsAt == std::chrono::steady_clock::time_point{} || std::chrono::steady_clock::now() - g_anchorsAt > std::chrono::milliseconds(250)) return false;
        a_out = g_anchors;
        return true;
    }

    void Update()
    {
        if (g_gameLoading) return;
        if (!GetSettings().bodyEnabled) { holsters::HideOnBody(); return; }
        if (!GetSettings().dumpBody) { UpdateBody(); return; }
        const auto from = std::chrono::steady_clock::now();
        UpdateBody();
        static double s_total = 0, s_most = 0;
        static int s_count = 0;
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
        s_total += ms;
        s_most = std::max(s_most, ms);
        if (++s_count == 600) { REX::INFO("body: {:.3f} ms a frame on average, {:.3f} at most", s_total / s_count, s_most); s_total = 0; s_most = 0; s_count = 0; }
    }

    namespace
    {
    void UpdateBody()
    {
        const auto& s = GetSettings();
        auto* me = RE::PlayerCharacter::GetSingleton();
        auto* third = me ? me->Get3D(false) : nullptr;
        auto* tree = third ? RE::BSUtilities::GetFlattenedBoneTree(third) : nullptr;
        if (!tree) return;
        // When the armor's flag came on, whatever the camera, and the last skeleton out of it: its pieces are looked for once that's
        // gone (ShowArmorParts below), whichever of the flag and the armor's skeleton comes first.
        static bool s_wasIn = false;
        static auto s_inSince = std::chrono::steady_clock::time_point{};
        static const void* s_treeOut = nullptr;
        const bool inArmor = RE::PowerArmor::ActorInPowerArmor(*me);
        if (inArmor && !s_wasIn) s_inSince = std::chrono::steady_clock::now();
        if (!inArmor) s_treeOut = tree;
        s_wasIn = inArmor;
        auto* cam = RE::PlayerCamera::GetSingleton();
        const auto state = cam && cam->currentState ? cam->currentState->id.get() : RE::CameraState::kTotal;
        const bool first = state == RE::CameraState::kFirstPerson;
        if (s.bodyLogFace) LogFace(third, static_cast<int>(state));
        static bool s_shown = false;
        if (!first) holsters::HideOnBody();
        if (!first) {
            if (s_shown) {
                s_shown = false;
                if (g_bones.tree == tree) {   // a new skeleton has nothing hidden on it
                    ShowHeadParts(me, third, true);
                    ShowArmorParts(third, false);
                    ShowLowPipboy(third, false);
                    Show(WeaponOf(g_bones), true);
                }
                // The game shows it when the camera goes outside, and hasn't hidden it again for a state that stays inside.
                const bool inside = state == RE::CameraState::kIronSights || state == RE::CameraState::kFurniture || state == RE::CameraState::kMount || state == RE::CameraState::kBleedout || state == RE::CameraState::kDialogue;
                if (inside) third->SetAppCulled(true);
            }
            return;
        }
        if (!s.bodyPowerArmor && RE::PowerArmor::ActorInPowerArmor(*me)) {
            holsters::HideOnBody();
            s_shown = false;
            Show(third, false);
            return;
        }
        s_shown = true;
        auto& bones = BonesOf(third, tree);
        Show(third, true);
        ShowHeadParts(me, third, !s.bodyHideHead || s.bodySelfieMetres > 0);   // a selfie looks at it from outside
        ShowLowPipboy(third, s.bodyHideLowPipboy && s.bodyArms && s.bodySelfieMetres <= 0);
        // Once the skeleton isn't the one walked in with, or a second after getting in (a load in the armor): the flag comes before
        // the armor's skeleton (0.1 s in pau20 and pau24), and a look then hid a ScreenGlowEffect01 on the body walked in with (pau19),
        // likely its Pip-Boy's, a body the game brings back on the way out. Back in first person from another camera later, at once
        // (pau23 showed the chest plate for a second when it waited then).
        const bool settled = inArmor && (tree != s_treeOut || std::chrono::steady_clock::now() - s_inSince >= std::chrono::seconds(1));
        ShowArmorParts(third, settled && s.bodySelfieMetres <= 0);   // a selfie looks at it from outside
        Show(WeaponOf(bones), !s.bodyHideWeapon);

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

        // Its size: fixed, or measured from the head each time you recentre, or get a new skeleton (a load, power armor).
        static float s_scale = 1;
        static int s_recentres = -1;
        static RE::BSFlattenedBoneTree* s_measured = nullptr;
        if (const int recentres = Recentres(); recentres != s_recentres || tree != s_measured) {
            s_recentres = recentres;
            s_measured = tree;
            s_scale = s.bodyScale > 0 ? s.bodyScale : ScaleToHead(at.head.z, bones.eyes, s.bodyScaleLeast, s.bodyScaleMost);
            REX::INFO("body: head at {:.1f} units, the model's eyes at {:.1f}: scale {:.3f}", at.head.z, bones.eyes, s_scale);
        }
        if (s.bodyScale > 0) s_scale = s.bodyScale;   // a size set while the game runs (the menu's calibration) shows at once
        g_scale = s_scale;

        // The neck goes under the head, from where your eyes are ahead of and above it, turned as your head is. The hips and feet stay until you've leaned past fLeanUnits.
        const m::Vec3 neckWanted = m::Sub(m::Sub(head, m::Scale(at.gazeForward, s.bodyEyeAhead * s_scale)), m::Scale(at.gazeUp, s.bodyEyeAbove * s_scale));
        hands::Xform placed;
        {
            const m::Mat3 turned = m::RotZ(-s_heading);
            const m::Vec3 neck = m::Mul(turned, m::Scale(bones.neckOnRoot, s_scale));
            const m::Vec3 wanted{ neckWanted.x - neck.x, neckWanted.y - neck.y, location.z + s.bodyUp };
            static m::Vec3 s_root = wanted;
            const bool jumped = m::Length(m::Sub(wanted, s_root)) > s.bodyWalk.snap;
            s_root = jumped ? wanted : FollowWithin(s_root, wanted, s.bodyLeanUnits);
            placed.r = turned;
            placed.t = s_root;
            placed.s = s_scale;
        }
        const hands::Xform view = s.bodySelfieMetres > 0 ? SelfieOf(head, at.heading, s.bodySelfieMetres * m::kUnitsPerMetre * s.worldScale) : hands::Xform{};
        const hands::Xform root = hands::Compose(view, placed);
        hands::FromXform(third->parent ? hands::Compose(hands::Inverse(hands::ToXform(third->parent->world)), root) : root, third->local);
        RE::NiUpdateData data;
        float postureDrop = 0, posturePitch = 0;   // [Body] bFrikPosture, for bDumpBody
        posture::Hips postureHips;
        if (bones.legs) {
            hands::PutLocal(tree, bones.com, bones.comRest);
            for (int i = 0; i < 2; ++i) {
                hands::PutLocal(tree, bones.thigh[i], bones.thighRest[i]);
                hands::PutLocal(tree, bones.calf[i], bones.calfRest[i]);
                hands::PutLocal(tree, bones.foot[i], bones.footRest[i]);
            }
            if (bones.spine1 >= 0 && bones.spine2 >= 0) {
                hands::PutLocal(tree, bones.spine1, bones.spine1Rest);
                hands::PutLocal(tree, bones.spine2, bones.spine2Rest);
                if (bones.head >= 0) hands::PutLocal(tree, bones.head, bones.headRest);   // or the turn to the gaze below adds up, frame on frame
            }
            // The hips drop for a head below the model's eyes.
            static float s_hipDrop = 0;
            float crouch = CrouchOf(at.head.z - s.bodyUp, bones.eyes * s_scale, s.bodyCrouchMost);
            auto com = bones.comRest;
            // Or, FRIK's way, the torso pitches forward about the neck as the head comes down, and the hips go back for it.
            if (s.frikPosture && bones.spineToNeck.z > 0) {
                postureDrop = bones.eyes * s_scale - (at.head.z - s.bodyUp);
                const float lookDown = std::asin(std::clamp(-at.gazeForward.z, -1.0f, 1.0f));
                posturePitch = posture::BodyPitch(postureDrop, bones.eyes * s_scale, lookDown, RE::PowerArmor::ActorInPowerArmor(*me), s.posture);
                postureHips = posture::HipsFor(posturePitch, postureDrop, bones.spineToNeck.y * s_scale, bones.spineToNeck.z * s_scale);
                com.t.y -= postureHips.back / s_scale;
                crouch = std::clamp(postureHips.down, 0.0f, std::max(s.bodyCrouchMost, 0.0f));
            }
            com.t.z -= (crouch + s_hipDrop) / s_scale;
            hands::PutLocal(tree, bones.com, com);
            third->UpdateDownwardPass(data, 0);

            // The feet step in the world, unturned by a selfie, and go through it afterwards.
            static Walk s_walk;
            static m::Vec3 s_was = placed.t;
            static m::Vec3 s_velocity{};
            const m::Vec3 moved = m::Sub(placed.t, s_was);
            s_was = placed.t;
            if (dt > 1e-4f) {
                const m::Vec3 v = m::Length(moved) > s.bodyWalk.snap ? m::Vec3{} : m::Scale(moved, 1.0f / dt);
                s_velocity = m::Add(s_velocity, m::Scale(m::Sub(v, s_velocity), std::min(dt * 10, 1.0f)));
            }
            m::Vec3 rest[2];
            for (int i = 0; i < 2; ++i) rest[i] = hands::Apply(placed, bones.footOnRoot[i].t);
            if (s.bodyFeetOnGround) {
                // On the ground under where the step lands. rest's height above the ground, the ankle's, stays.
                const float ahead = StepSeconds(m::Length(s_velocity), s.bodyWalk) * 0.5f;
                for (int i = 0; i < 2; ++i) {
                    const m::Vec3 lands = m::Add(rest[i], m::Scale(s_velocity, ahead));
                    const auto hit = rays::Cast({ lands.x, lands.y, placed.t.z + s.bodyFootRayUp }, { lands.x, lands.y, placed.t.z - s.bodyFootRayDown }, rays::kPath);
                    rest[i].z += GroundAbove(hit.hit, hit.point.z, placed.t.z, s.bodyFootMost);
                    if (s.dumpBody) {
                        static int s_said = 0;
                        if (++s_said % 120 < 2) REX::INFO("body: foot {} at z {:.1f}, body {:.1f}: ground {:.1f} layer {} hit {}", i, s_walk.foot[i].at.z, placed.t.z, hit.point.z, hit.layer, hit.hit);
                    }
                }
            }
            StepFeet(s_walk, rest, s_velocity, dt, s.bodyWalk);
            // For next frame's hips, smoothly: the lower foot's distance below where it would stand on a flat floor.
            const float below = std::max(hands::Apply(placed, bones.footOnRoot[0].t).z - s_walk.foot[0].at.z, hands::Apply(placed, bones.footOnRoot[1].t).z - s_walk.foot[1].at.z);
            s_hipDrop += (HipDrop(s.bodyFeetOnGround ? below : 0, s.bodyHipDropMost) - s_hipDrop) * std::min(dt * 8, 1.0f);
            const m::Vec3 forward = m::Mul(root.r, m::Vec3{ 0, 1, 0 });
            const m::Vec3 right = m::Mul(root.r, m::Vec3{ 1, 0, 0 });
            for (int i = 0; i < 2; ++i) {
                hands::Xform foot = hands::Compose(root, bones.footOnRoot[i]);
                foot.t = hands::Apply(view, s_walk.foot[i].at);
                LayLeg(bones, i, foot, m::Add(forward, m::Scale(right, (i == 1 ? 1.0f : -1.0f) * s.bodyKneeOut)));
            }
        }
        // The torso leans from the waist to get the neck there, half in each of two bones. The split falls short of the whole turn, by more
        // the further it leans, so with bFrikPosture's bend it leans again from where the first left it, within what fLeanMostDegrees has left.
        const int leans = s.frikPosture ? 2 : 1;
        float leaned = 0;   // radians, as asked of the passes so far
        for (int pass = 0; pass < leans && bones.spine1 >= 0 && bones.spine2 >= 0 && bones.neck >= 0 && s.bodyLeanMostDegrees > 0; ++pass) {
            third->UpdateDownwardPass(data, 0);
            const int parent = tree->bone[bones.spine1].parent;
            if (parent >= 0) {
                const hands::Xform spine1 = hands::WorldOf(tree, bones.spine1);
                const m::Vec3 now3 = m::Sub(hands::WorldOf(tree, bones.neck).t, spine1.t);
                const m::Vec3 to = m::Sub(hands::Apply(view, neckWanted), spine1.t);
                const m::Mat3 lean = LeanFrom(now3, to, std::max(m::Rad(s.bodyLeanMostDegrees) - leaned, 0.0f));
                const m::Vec3 after = m::Mul(lean, now3);
                leaned += std::acos(std::clamp(m::Dot(m::Normalized(now3), m::Normalized(after)), -1.0f, 1.0f));
                const m::Mat3 half = HalfWay(now3, after);
                hands::Xform new1 = spine1;
                new1.r = m::Mul(half, spine1.r);
                hands::PutLocal(tree, bones.spine1, hands::Compose(hands::Inverse(hands::WorldOf(tree, parent)), new1));
                hands::Xform new2 = hands::Compose(new1, pass == 0 ? bones.spine2Rest : hands::LocalOf(tree, bones.spine2));
                new2.r = m::Mul(half, new2.r);
                hands::PutLocal(tree, bones.spine2, hands::Compose(hands::Inverse(new1), new2));
            }
        }
        third->UpdateDownwardPass(data, 0);
        // [Holsters]: the torso and legs are where they'll be drawn; the slots hang on them, and a holstered weapon is shown there. The
        // hand's slots aren't taken from a selfie's view: the body's moved out in front of you.
        {
            Anchors a;
            for (int i = 0; i < holsters::kBones; ++i) {
                if (bones.anchor[i] < 0) continue;
                const m::Vec3 t = hands::WorldOf(tree, bones.anchor[i]).t;
                a.bone[i][0] = t.x; a.bone[i][1] = t.y; a.bone[i][2] = t.z;
                a.has[i] = true;
            }
            const m::Vec3 f = m::Mul(root.r, m::Vec3{ 0, 1, 0 });
            a.forward[0] = f.x; a.forward[1] = f.y; a.forward[2] = f.z;
            if (s.bodySelfieMetres <= 0) {
                std::scoped_lock l(g_anchorsMutex);
                g_anchors = a;
                g_anchorsAt = std::chrono::steady_clock::now();
            }
            holsters::ShowOnBody(third, a);
        }
        // bDumpBody: the torso as drawn, from the bones. The hips against their rest and the torso's pitch in the root's axes, and how far the
        // neck is from where the placement wanted it.
        if (s.dumpBody && bones.legs && bones.spine1 >= 0 && bones.neck >= 0) {
            static int s_said = 0;
            if (++s_said % 120 == 30) {
                const hands::Xform onRoot = hands::Inverse(root);
                const m::Vec3 com = hands::Apply(onRoot, hands::WorldOf(tree, bones.com).t);
                const m::Vec3 torso = m::Mul(m::Transpose(root.r), m::Sub(hands::WorldOf(tree, bones.neck).t, hands::WorldOf(tree, bones.spine1).t));
                REX::INFO("body: posture: head {:.1f} below standing, pitch {:.1f} degrees, hips back {:.1f} down {:.1f}; drawn: COM ({:.1f} {:.1f} {:.1f}) on the root, rest ({:.1f} {:.1f} {:.1f}); torso pitched {:.1f}; neck {:.2f} from where it's wanted; frik {}",
                    postureDrop, m::Deg(posturePitch), postureHips.back, postureHips.down, com.x, com.y, com.z, bones.comRest.t.x, bones.comRest.t.y, bones.comRest.t.z,
                    m::Deg(std::atan2(torso.y, torso.z)), m::Length(m::Sub(hands::WorldOf(tree, bones.neck).t, hands::Apply(view, neckWanted))), s.frikPosture);
            }
        }

        // A head you can see looks where you look: turned by what's between the body's way and the gaze.
        const bool headShown = !s.bodyHideHead || s.bodySelfieMetres > 0;
        if (s.bodyHeadFollowsGaze && headShown && bones.head >= 0) {
            if (const int parent = tree->bone[bones.head].parent; parent >= 0) {
                const m::Mat3 gaze = m::FromColumns(m::Normalized(m::Cross(at.gazeForward, at.gazeUp)), at.gazeForward, at.gazeUp);
                const m::Mat3 turn = m::Mul(m::Mul(view.r, gaze), m::Transpose(root.r));
                hands::Xform headBone = hands::WorldOf(tree, bones.head);
                headBone.r = m::Mul(turn, headBone.r);
                hands::PutLocal(tree, bones.head, hands::Compose(hands::Inverse(hands::WorldOf(tree, parent)), headBone));
                third->UpdateDownwardPass(data, 0);
            }
        }

        if (s.bodyArms) {
            for (int i = 0; i < 2; ++i) {
                if (!at.tracked[i] || bones.arm[i].upper < 0) continue;
                hands::Xform hand = at.hand[i];
                hand.t = m::Add(hand.t, location);
                if (s.bodyHideHands && s.bodySelfieMetres <= 0) hand.s = 0.01f;   // the first-person hand is there; this one would show around its fingers
                static hands::ArmIk s_ik[2];   // [Hands] bFrikArms, this place's own
                hands::PoseArm(tree, bones.arm[i], i, hands::Compose(view, hand), root.r, false, nullptr, nullptr, &s_ik[i]);
            }
            third->UpdateDownwardPass(data, 0);
            // The arm as it's drawn, read back from the bones: the elbow and hand from the shoulder in the body's right, forward and up, the
            // elbow's bend, and how far the shoulder has reached from its rest.
            if (s.dumpBody) {
                static int s_said = 0;
                if (++s_said % 120 == 0) {
                    const m::Mat3 toBody = m::Transpose(root.r);
                    for (int i = 0; i < 2; ++i) {
                        const auto& a = bones.arm[i];
                        if (!at.tracked[i] || a.upper < 0) continue;
                        const m::Vec3 sh = hands::WorldOf(tree, a.upper).t, el = hands::WorldOf(tree, a.fore1).t, ha = hands::WorldOf(tree, a.hand).t;
                        const m::Vec3 e = m::Mul(toBody, m::Sub(el, sh)), h = m::Mul(toBody, m::Sub(ha, sh));
                        const float bend = 180 - m::Deg(std::acos(std::clamp(m::Dot(m::Normalized(m::Sub(sh, el)), m::Normalized(m::Sub(ha, el))), -1.0f, 1.0f)));
                        float reach = 0;
                        if (const int cp = a.collar >= 0 ? tree->bone[a.collar].parent : -1; cp >= 0)
                            reach = m::Length(m::Sub(sh, hands::Apply(hands::Compose(hands::WorldOf(tree, cp), a.collarAtRest), a.upperAtRest.t)));
                        REX::INFO("body: arm {} drawn: elbow ({:.1f} {:.1f} {:.1f}) hand ({:.1f} {:.1f} {:.1f}) from the shoulder, right forward up; bent {:.0f} degrees; shoulder {:.1f} from rest; frik {}",
                            i, e.x, e.y, e.z, h.x, h.y, h.z, bend, reach, s.frikArms ? 1 : 0);
                    }
                }
            }
            // The first-person forearm, which is the one drawn, then lies along this one, so only one shows.
            if (s.bodyFirstPersonArmFollows) {
                bool has[2]{ false, false };
                m::Vec3 shoulder[2], elbow[2];
                float forearm[2]{ 0, 0 };
                const hands::Xform back = hands::Inverse(view);
                for (int i = 0; i < 2; ++i) {
                    if (!at.tracked[i] || bones.arm[i].upper < 0) continue;
                    has[i] = true;
                    shoulder[i] = m::Sub(hands::Apply(back, hands::WorldOf(tree, bones.arm[i].upper).t), location);
                    elbow[i] = m::Sub(hands::Apply(back, hands::WorldOf(tree, bones.arm[i].fore1).t), location);
                    forearm[i] = hands::ForearmLength(bones.arm[i]);
                }
                hands::LayArmsOnBody(has, shoulder, elbow, forearm);
            }
        }
    }
    }
}
