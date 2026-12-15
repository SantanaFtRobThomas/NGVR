// Hands.cpp - the first-person arms and weapon on the controllers, and shots from the muzzle.
//
// The game draws the arms and weapon in their own space near the world origin: first-person space plus the player's location is world space
// (HANDOFF: "The first-person pass"). Each frame after the game's animation:
//   1. the skeleton is laid under the head, turned only by the player's heading, so the shoulders don't tip with the head;
//   2. the gun goes on the right controller, and the hand wherever the animation holds it against the gun, so any gun works with no data for it;
//      with no gun out, each hand takes the place it would have around a pistol's grip;
//   3. each arm is solved from its shoulder to its hand.
// Bones: BSFlattenedBoneTree has a flat table of bones; those with a scene node take their transform from the node and the rest from the table
// (0x1416c7230 in 1.11.240), so a bone's local is written wherever it's read. Its update, UpdateDownwardPass on the tree's parent, does the rest.
//
// The arm solve follows the idea of FRIK's Skeleton::setArms (Fallout 4 VR Body, GPL-3.0); see HandLogic.h.
#include "RE/I/ImageSpaceEffectScalableAmbientObscuranceCS.h"
#include "Forever.h"
#include "MenuRef.h"
#include "RE/I/ImageSpaceManager.h"
#include "RE/A/AimModel.h"
#include "RE/E/EquippedWeaponData.h"
#include "Hands.h"
#include "GunLaser.h"
#include "EquippedWeapon.h"
#include "GunPalette.h"
#include "BodyLogic.h"
#include "SideLogic.h"
#include "HeldPoseLogic.h"
#include "Menu.h"
#include "Panel.h"
#include "Terminal.h"
#include "MenuLogic.h"

#include "GameState.h"
#include "Input.h"
#include "PhysicsLogic.h"
#include "Rays.h"
#include "ShapeLogic.h"
#include "Reload.h"
#include "Scope.h"
#include "GameReticle.h"
#include "AimLog.h"
#include "WetAo.h"
#include "AimLogic.h"
#include "Grab.h"
#include "Holotape.h"
#include "Holsters.h"
#include "Sight.h"
#include "BoneTree.h"
#include "Camera.h"
#include "CallSite.h"
#include "Config.h"
#include "Api.h"
#include "Throw.h"
#include "HandLogic.h"
#include "HandPoseData.h"
#include "GrabLogic.h"
#include "BipodLogic.h"
#include "StabLogic.h"
#include "ReloadLogic.h"
#include "ConfigLogic.h"

#include <algorithm>
#include <ranges>
#include <set>
#include <unordered_map>
#include <string>
#include <vector>

namespace ngvr::hands
{
    namespace
    {
        namespace m = math;

        std::atomic<bool> g_active{ false };
        m::Mat3 g_armBody;
        bool g_armFold = false;
        float             g_head[3]{};
        const char*       g_exit = "not run";

        struct Bones
        {
            RE::BSFlattenedBoneTree* tree = nullptr;
            int boneCount = 0;
            Arm arm[2];
            int camera = -1, weapon = -1;
            int pipboy = -1;
            int finger[2][5][3];
        };

        Bones& BonesOf(RE::BSFlattenedBoneTree* a_tree)
        {
            static Bones s;
            if (s.tree == a_tree && s.boneCount == a_tree->boneCount) return s;   // a load can put another kind of skeleton at the same address
            s = {};
            s.tree = a_tree;
            s.boneCount = a_tree->boneCount;
            s.camera = FindBone(a_tree, "Camera");
            for (int side = 0; side < 2; ++side) {
                for (int f = 0; f < 5; ++f) {
                    for (int j = 0; j < 3; ++j) {
                        char name[32];
                        std::snprintf(name, sizeof name, "%cArm_Finger%d%d", side == 1 ? 'R' : 'L', f + 1, j + 1);
                        s.finger[side][f][j] = FindBone(a_tree, name);
                    }
                }
            }
            s.weapon = FindBone(a_tree, "Weapon");
            s.pipboy = FindBone(a_tree, "PipboyBone");
            for (int i = 0; i < 2; ++i) {
                s.arm[i] = ArmOf(a_tree, i);
                if (s.arm[i].upper >= 0) REX::INFO("hands: arm {}: upper {:.1f}, forearm {:.1f} units", i, s.arm[i].upperLength, s.arm[i].foreLength);
            }
            REX::INFO("hands: skeleton of {} bones; camera bone {}, weapon bone {}", a_tree->boneCount, s.camera, s.weapon);
            return s;
        }

        Xform ControllerNow(const Controller& a_hand, const Pose& a_head, const m::Vec3& a_headAt, float a_yaw, float a_heading)
        {
            const float units = m::kUnitsPerMetre * GetSettings().worldScale;
            m::Mat3 rot;
            std::memcpy(rot.m, a_hand.pose.rot, sizeof rot.m);
            const m::Vec3 rel{ a_hand.pose.pos[0] - a_head.pos[0], a_hand.pose.pos[1] - a_head.pos[1], a_hand.pose.pos[2] - a_head.pos[2] };
            Xform x;
            x.r = TrackToGame(rot, a_yaw, a_heading);
            x.t = m::Add(a_headAt, m::Scale(TrackToGame(rel, a_yaw, a_heading), units));
            return x;
        }

        // render thread only; what reads a_frame's hands still sees it untracked
        const Controller& HandShown(const Frame& a_frame, int a_side, Controller& a_out)
        {
            const auto& s = GetSettings();
            struct Kept { bool had = false, lost = false, said = false; m::Vec3 pos; m::Mat3 rot; std::chrono::steady_clock::time_point since{}; };
            static Kept s_kept[2];
            auto& k = s_kept[a_side];
            const auto& real = a_frame.hand[a_side];
            const char* name = a_side == 0 ? "left" : "right";
            if (real.tracked && real.pose.valid) {
                if (k.lost && k.said) REX::INFO("hands: the {} controller tracked again: its hand back on it", name);
                k.had = true;
                k.lost = k.said = false;
                k.pos = { real.pose.pos[0], real.pose.pos[1], real.pose.pos[2] };
                std::memcpy(k.rot.m, real.pose.rot, sizeof k.rot.m);
                return real;
            }
            if (!s.untrackedAtSide || !a_frame.head.valid) return real;
            const auto now = std::chrono::steady_clock::now();
            if (!k.lost) { k.lost = true; k.since = now; }
            m::Mat3 headRot;
            std::memcpy(headRot.m, a_frame.head.rot, sizeof headRot.m);
            m::Vec3 side; m::Mat3 sideRot;
            if (!arm::HangingPose({ a_frame.head.pos[0], a_frame.head.pos[1], a_frame.head.pos[2] }, headRot, a_side,
                    { s.untrackedSide, -s.untrackedDown, s.untrackedForward }, side, sideRot)) return real;
            const float gone = std::chrono::duration<float>(now - k.since).count();
            const float t = !k.had ? 1.0f : s.untrackedDropSeconds > 0 ? (gone - s.untrackedHoldSeconds) / s.untrackedDropSeconds : gone >= s.untrackedHoldSeconds ? 1.0f : 0.0f;
            m::Vec3 pos; m::Mat3 rot;
            arm::BlendPose(k.had ? k.pos : side, k.had ? k.rot : sideRot, side, sideRot, t, pos, rot);
            if (!k.said) {
                REX::INFO("hands: the {} controller isn't tracked: its hand held {:.1f} s, then down to hang at the side over {:.1f} s ([Hands] bUntrackedAtSide)",
                    name, s.untrackedHoldSeconds, s.untrackedDropSeconds);
                k.said = true;
            }
            a_out = real;
            a_out.tracked = true;
            a_out.pose.valid = true;
            a_out.pose.pos[0] = pos.x; a_out.pose.pos[1] = pos.y; a_out.pose.pos[2] = pos.z;
            std::memcpy(a_out.pose.rot, rot.m, sizeof rot.m);
            a_out.buttons = 0;
            a_out.trigger = a_out.grip = 0;
            return a_out;
        }

        Grip GunGripDefault()
        {
            const auto& s = GetSettings();
            return { s.gripPitch, s.gripYaw, s.gripRoll, s.gripX, s.gripY, s.gripZ };
        }
        Grip SwungGripDefault()
        {
            const auto& s = GetSettings();
            return { s.meleePitch, s.meleeYaw, s.meleeRoll, s.meleeX, s.meleeY, s.meleeZ };
        }

        std::mutex g_gripMutex;
        // under g_gripMutex
        Xform g_muzzleChain;
        bool  g_muzzleChainOk = false;
        Grip g_heldGrip;
        m::Vec3 g_gunWrist{};
        struct HeldHolds
        {
            HoldSet     set;
            std::string mod;
        };
        HeldHolds g_heldMagazine;                  // under g_gripMutex
        HeldHolds g_heldRound;                     // under g_gripMutex
        std::atomic<bool> g_adjustingMagazine{ false };
        std::atomic<bool> g_learningByHand{ false };
        std::atomic<bool> g_learnGunHidden{ false };
        TwoHand g_twoHand;                         // under g_gripMutex
        TwoHand g_twoMelee;                        // under g_gripMutex
        bool g_twoHandSlideTaken = false;          // the hands' thread only
        std::atomic<bool> g_laserHidden{ false };
        Carry g_carry;                             // under g_gripMutex
        std::atomic<bool> g_carried{ false };
        std::atomic<bool> g_inRetake{ false };
        std::atomic<bool> g_leftGripOnGun{ false };
        std::atomic<bool> g_twoHandsOn{ false };
        std::atomic<float> g_wristDown{ 0.0f };
        std::atomic<float> g_palmBack{ 0.0f };
        std::atomic<bool> g_adjusting{ false };
        Targets g_targets;                         // render thread only

        // [Hands] bTwoHandAnimationGrip: the game's own hold for the left hand, read before anything here moves a bone. ROCK's idea (ROCK,
        // Bruno Catani, GPL-3.0-only: AuthoredWeaponGripCapture), none of its code: compose each hand from the locals the animation wrote,
        // since the worlds are what was last drawn, and keep the left hand against the weapon, with its fingers.
        struct Support
        {
            bool  ok = false;
            Xform inWeapon;
            m::Mat3 finger[5][3];
            bool  fingerOk[5][3]{};
        };
        Support g_support;                         // this frame's, render thread only
        Xform g_leftHandWrote, g_leftFingerWrote;
        // left-handed NGVR writes the weapon node, so its local isn't always the animation's; kept from when they last differed
        Xform g_animWeapon, g_weaponWrote;
        m::Vec3 g_gunHandPlace{};
        m::Vec3 g_gunHandPlaceInHold{};
        bool g_gunHandPlaceSwapped = false;
        const RE::NiAVObject* g_gunHandPlaceFor = nullptr;
        KeptHold g_keptHold;
        float    g_holdLive = 0, g_holdUsed = 0;
        Xform    g_swungSaved;
        Xform    g_swungPlace;
        Xform    g_animLive;
        bool     g_swungSavedOn = false;
        bool  g_wroteWeapon = false;
        bool  g_holdForShot = false;
        bool  g_wroteForShot = false;
        bool g_leftWrote = false;
        std::atomic<int> g_dampLogStart{ 0 };
        m::Vec3           g_gunPush{};             // under g_gripMutex
        Xform             g_bipodDelta;            // under g_gripMutex
        Xform             g_stabDelta;             // under g_gripMutex
        // handed from the game's thread (StickBlade) to the render thread's posing
        struct NewStab
        {
            bool                          fresh = false;
            stab::Pin                     pin;
            RE::NiPointer<RE::NiAVObject> into;
        };
        std::mutex        g_stabMutex;
        NewStab&           g_newStab = Forever<NewStab>();               // under g_stabMutex
        std::atomic<bool> g_bladeStuck{ false };
        std::atomic<float> g_bladeShare{ -1.0f };
        std::atomic<bool> g_bipodOwnsClick{ false };
        std::atomic<int>  g_bipodClicks{ 0 };
        WeaponLine&        g_weaponLine = Forever<WeaponLine>();            // under g_gripMutex
        m::Vec3           g_heldLo, g_heldHi;      // under g_gripMutex
        bool              g_heldBoxed = false;
        m::Vec3           g_drawnWeaponAt;         // under g_gripMutex
        bool              g_drawnWeaponKnown = false;
        std::atomic<bool> g_swungDrawn{ false };
        std::atomic<bool> g_fistsDrawn{ false };
        constexpr float kPickReachUnits = 500.0f;
        struct ToTrack { bool ok = false; m::Vec3 player, headAt, head; float yaw = 0, heading = 0, units = 1; };
        std::mutex g_pickMutex;
        bool       g_pickMet = false;
        // not a layer: call site 2233116 +0x12d passes the player's collision group (or 6), the filter's top 16 bits
        std::atomic<std::int32_t> g_pickLayer{ -1 };
        m::Vec3    g_pickAt{};
        ToTrack    g_toTrack;
        std::atomic<bool> g_gunDrawn{ false };
        std::atomic<bool> g_blockPad{ false };     // adjusting or NGVR's menu, or a button pressed for it still down: it mustn't reach the game when it stops
        std::atomic<bool> g_adjustAsked{ false };
        std::map<std::string, Grip> g_savedGrips;
        std::map<std::string, Grip> g_savedMagazines;
        std::map<std::string, Grip> g_savedRounds;
        std::map<std::string, std::string> g_savedNames;
        std::map<std::string, std::vector<std::string>> g_savedOther;
        std::mutex g_otherMutex;   // g_savedOther's writes, and its reads off the render thread (SavedWeaponValue from Throw's update)
        std::mutex g_breechMutex;                       // the reload's thread reads g_savedBreeches
        std::map<std::string, std::string> g_savedBreeches;

        void LoadGrips()
        {
            const auto path = PluginFile(L"NGVR-Weapons.ini");
            std::ifstream in(path, std::ios::binary);
            if (!in) return;
            const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            config::Values values;
            values.parse(text);
            {
                std::string section;
                std::size_t at = 0;
                while (at < text.size()) {
                    const auto nl = text.find('\n', at);
                    std::string_view line = std::string_view{ text }.substr(at, nl == std::string::npos ? std::string::npos : nl - at);
                    at = nl == std::string::npos ? text.size() : nl + 1;
                    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
                    if (line.size() > 2 && line.front() == '[' && line.back() == ']') { section = config::lower(line.substr(1, line.size() - 2)); continue; }
                    if (!section.empty() && line.size() > 2 && line.starts_with("; ") && !g_savedNames.contains(section)) g_savedNames[section] = std::string(line.substr(2));
                    section.clear();
                }
            }
            const auto take = [&](std::string_view a_suffix, std::map<std::string, Grip>& a_into) {
                for (const auto& [key, value] : values.entries) {
                    if (key.size() <= a_suffix.size() || !key.ends_with(a_suffix)) continue;
                    Grip g;
                    if (GripFromText(value, g)) a_into[key.substr(0, key.size() - a_suffix.size())] = g;
                }
            };
            take(".sgrip", g_savedGrips);
            take(".smagazine", g_savedMagazines);
            take(".sround", g_savedRounds);
            { std::scoped_lock l(g_otherMutex); g_savedOther = KeptGripFileLines(text); }
            {
                std::scoped_lock l(g_breechMutex);
                for (const auto& [key, value] : values.entries)
                    if (key.size() > 8 && key.ends_with(".sbreech") && !value.empty()) g_savedBreeches[key.substr(0, key.size() - 8)] = value;
            }
            std::size_t other = 0;
            for (const auto& [key, lines] : g_savedOther) other += lines.size();
            REX::INFO("hands: {} saved grips, {} magazine holds, {} round holds, {} breeches and {} other settings in {}", g_savedGrips.size(), g_savedMagazines.size(), g_savedRounds.size(), g_savedBreeches.size(), other, path.string());
        }

        void SaveGrips()
        {
            const auto path = PluginFile(L"NGVR-Weapons.ini");
            std::ofstream out(path, std::ios::binary | std::ios::trunc);
            if (!out) { REX::WARN("hands: can't write {}", path.string()); return; }
            out << "; NGVR's saved grips, one section per weapon: plugin|id. Made by the adjust mode (hold both sticks in, see NGVR.ini [Hands]).\r\n";
            out << "; sGrip=pitch,yaw,roll degrees, then right,up,back metres, in the controller's axes. Delete a section to go back to the defaults.\r\n";
            out << "; sMagazine=the same for a magazine held in the left hand to reload it, from where [Reload] bHeldInGrip puts it, in the left\r\n";
            out << "; controller's axes and turning about the magazine's top. Made by the adjust mode with a magazine in the hand.\r\n";
            out << "; sRound=the same for a round held in the left hand to load a gun a round at a time ([Reload] bSingleRounds), from where the\r\n";
            out << "; reload puts it, turning about the round's origin. Made by the adjust mode with a round in the hand.\r\n";
            out << "; sBreech=how a revolver or break-action opens, learned from the game's own reload ([Reload] bLearnBreeches), fields split by '|':\r\n";
            out << ";   opener: the node that turns. turn: the axis it turns about, in its own axes, then degrees, as sBreechWeapons reads them.\r\n";
            out << ";   shift: how far its origin moves by then. load: the shapes that come out and go in, comma-separated. ejector and push: a node\r\n";
            out << ";   on the opener that pushes the load out, and how far, in the opener's axes. Edit it, or delete it to learn again.\r\n";
            out << "; Other settings in a section, such as magpose's sMagazineRight and sMagazineFingers, are written back as they were.\r\n";
            std::scoped_lock breeches(g_breechMutex);
            std::set<std::string> keys;
            for (const auto& [key, grip] : g_savedGrips) keys.insert(key);
            for (const auto& [key, hold] : g_savedMagazines) keys.insert(key);
            for (const auto& [key, hold] : g_savedRounds) keys.insert(key);
            for (const auto& [key, text] : g_savedBreeches) keys.insert(key);
            for (const auto& [key, lines] : g_savedOther) keys.insert(key);
            for (const auto& key : keys) {   // its keys are kGripFileKeys (HandLogic.h): a new one goes there too, or it's written twice
                out << "[" << key << "]\r\n";
                if (const auto name = g_savedNames.find(key); name != g_savedNames.end() && !name->second.empty()) out << "; " << name->second << "\r\n";
                if (const auto grip = g_savedGrips.find(key); grip != g_savedGrips.end()) out << "sGrip=" << GripText(grip->second) << "\r\n";
                if (const auto hold = g_savedMagazines.find(key); hold != g_savedMagazines.end()) out << "sMagazine=" << GripText(hold->second) << "\r\n";
                if (const auto hold = g_savedRounds.find(key); hold != g_savedRounds.end()) out << "sRound=" << GripText(hold->second) << "\r\n";
                if (const auto text = g_savedBreeches.find(key); text != g_savedBreeches.end()) out << "sBreech=" << text->second << "\r\n";
                if (const auto lines = g_savedOther.find(key); lines != g_savedOther.end())
                    for (const auto& line : lines->second) out << line << "\r\n";
            }
            std::size_t other = 0;
            for (const auto& [key, lines] : g_savedOther) other += lines.size();
            REX::INFO("hands: {} saved grips, {} magazine holds, {} round holds, {} breeches and {} other settings written to {}", g_savedGrips.size(), g_savedMagazines.size(), g_savedRounds.size(), g_savedBreeches.size(), other, path.string());
        }

        std::string SaveHeldHold(bool a_round, const std::string& a_weapon, const HeldHolds& a_held, int a_side)
        {
            const std::string key = ShownHoldKey(a_held.set, a_side, a_round, a_held.mod);
            const std::string text = GripText(StoredHold(a_held.set, a_side));
            if (key == "sMagazine" || key == "sRound") (a_round ? g_savedRounds : g_savedMagazines)[a_weapon] = StoredHold(a_held.set, a_side);
            else { std::scoped_lock l(g_otherMutex); SetKeptLine(g_savedOther[a_weapon], key, text, true); }
            return key + "=" + text;
        }

        // the game hangs a model whose 'Prn' parent is missing on the skeleton's root; [Holsters] bShow's copies there aren't strays
        void RehangStrayWeapon(RE::NiAVObject* a_root, RE::NiAVObject* a_bone, std::uint32_t a_equipped, const char* a_which)
        {
            auto* const root = a_root ? a_root->IsNode() : nullptr;
            if (!root || !a_equipped) return;
            for (auto& child : root->children) {
                auto* const stray = child.get();
                std::uint32_t id = 0;
                if (!stray || !std::string_view(stray->name.c_str()).starts_with("Weapon") || !FormIdFromNodeName(stray->name.c_str(), id)) continue;
                if (holsters::IsBodyCopy(stray)) {
                    static std::string s_copySaid;
                    if (s_copySaid != stray->name.c_str()) {
                        s_copySaid = stray->name.c_str();
                        REX::INFO("hands: the {} '{}' on the skeleton's root is the holsters' copy: left there ([Hands] bStrayWeaponInHand)", a_which, s_copySaid);
                    }
                    continue;
                }
                if (auto* const form = RE::TESForm::GetFormByID(id); !form || !form->Is(RE::ENUM_FORM_ID::kWEAP)) continue;
                if (id != a_equipped) {
                    static std::string s_said;
                    if (s_said != stray->name.c_str()) {
                        s_said = stray->name.c_str();
                        REX::INFO("hands: the {} '{}' is on the skeleton's root, not the equipped weapon's ({:08X}): left there ([Hands] bStrayWeaponInHand)", a_which, s_said, a_equipped);
                    }
                    continue;
                }
                static const RE::BSFixedString& kWeapon = Forever<RE::BSFixedString>("Weapon");
                auto* const found = a_bone ? a_bone : a_root->GetObjectByName(kWeapon);
                auto* const bone = found && found != stray ? found->IsNode() : nullptr;
                if (!bone) return;
                for (auto& on : bone->children) {
                    std::uint32_t onId = 0;
                    if (on && !holsters::IsBodyCopy(on.get()) && FormIdFromNodeName(on->name.c_str(), onId) && onId == a_equipped) return;
                }
                RE::NiPointer<RE::NiAVObject> keep{ stray };
                root->DetachChild(stray);
                bone->AttachChild(stray, true);
                REX::INFO("hands: the {} '{}' was on the skeleton's root, not its weapon bone (its model names a parent the skeleton hasn't got): moved "
                          "onto '{}' ([Hands] bStrayWeaponInHand)", a_which, stray->name.c_str(), bone->name.c_str());
                return;
            }
        }

        std::string KeyOfWeapon(RE::NiAVObject* a_child, std::string& a_name, RE::TESForm*& a_form)
        {
            a_form = nullptr;
            std::uint32_t id = 0;
            if (!a_child || !FormIdFromNodeName(a_child->name.c_str(), id)) return {};
            auto* form = RE::TESForm::GetFormByID(id);
            auto key = FormKey(form);
            if (key.empty()) return {};
            a_form = form;
            a_name = std::string(RE::TESFullName::GetFullName(*form));
            return key;
        }

        std::vector<std::string> FittedModKeys(RE::TESForm* a_form)
        {
            std::vector<std::string> keys;
            auto* const player = RE::PlayerCharacter::GetSingleton();
            if (!a_form || !player || !player->inventoryList) return keys;
            const RE::BSAutoReadLock lock{ player->inventoryList->rwLock };
            for (auto& entry : player->inventoryList->data) {
                if (entry.object != a_form) continue;
                int stacks = 0;
                for (auto* stack = entry.stackData.get(); stack && ++stacks <= 64; stack = stack->nextStack.get()) {
                    if (!stack->IsEquipped() || !stack->extra) continue;
                    if (auto* const mods = stack->extra->GetByType<RE::BGSObjectInstanceExtra>())
                        for (const auto& index : mods->GetIndexData()) {
                            auto* const mod = RE::TESForm::GetFormByID(index.objectID);
                            auto* const file = mod ? mod->GetFile(0) : nullptr;
                            if (file) keys.push_back(WeaponKey(file->GetFilename(), file->IsLight() ? (index.objectID & 0xFFF) : (index.objectID & 0xFFFFFF)));
                        }
                    return keys;
                }
            }
            return keys;
        }

        void TellPlayer(std::string a_text)
        {
            REX::INFO("hands: {}", a_text);
            if (auto* task = F4SE::GetTaskInterface()) task->AddUITask([text = std::move(a_text)] { RE::SendHUDMessage::ShowHUDMessage(text.c_str(), nullptr, false, false); });
        }

        Xform GunOnController(int a_side, const Grip& a_grip)
        {
            const auto& s = GetSettings();
            Xform grip;
            const float units = m::kUnitsPerMetre * s.worldScale;
            grip.t = m::Scale(m::Vec3{ a_grip.right, a_grip.up, a_grip.back }, units);
            const m::Mat3 turned = FromEulerDegrees(a_grip.pitch, a_grip.yaw, a_grip.roll);
            grip.r = m::Mul(turned, m::FromColumns({ 1, 0, 0 }, { 0, 0, -1 }, { 0, 1, 0 }));   // the gun's x, y, z in the controller's axes: right, -z, up
            if (a_side == 0) {
                // mirrored across the controller's x; the gun's x reversed as well so the frame stays right-handed
                grip.t.x = -grip.t.x;
                const m::Vec3 flipX{ -1, 1, 1 };
                const auto mirror = [&](const m::Vec3& v) { return m::Vec3{ v.x * flipX.x, v.y * flipX.y, v.z * flipX.z }; };
                grip.r = m::FromColumns(m::Scale(mirror(m::Column(grip.r, 0)), -1), mirror(m::Column(grip.r, 1)), mirror(m::Column(grip.r, 2)));
            }
            return grip;
        }

        // measured in 1.11.240: RArm_Hand against Weapon, a pistol's ready pose; bone x along the barrel, y right, z down
        Xform HandOnGun(int a_side)
        {
            Xform weaponInHand;
            weaponInHand.t = { 6.39f, -2.10f, -3.13f };
            weaponInHand.r = m::FromColumns({ 0, 1, 0 }, { 1, 0, 0 }, { 0, 0, -1 });
            const Xform handInGun = Inverse(weaponInHand);
            return a_side == 0 ? MirrorHandOnGun(handInGun) : handInGun;   // the left hand: the bone's z reversed as well as the mirror (SideLogic.h)
        }

        m::Vec3 TurnPivot(int a_side, const m::Vec3& a_wrist = {}) { return GetSettings().turnsAtWrist ? m::Sub(HandOnGun(a_side).t, a_wrist) : m::Vec3{}; }
        m::Vec3 TwoHandPivot(int a_side, const m::Vec3& a_wrist) { return GetSettings().twoHandTurnsAtGrip ? m::Scale(a_wrist, -1.0f) : TurnPivot(a_side, a_wrist); }
        Xform HandOnHeldGun(int a_side, const m::Vec3& a_wrist)
        {
            Xform h = HandOnGun(a_side);
            h.t = m::Sub(h.t, a_wrist);
            return h;
        }
        Xform GunOn(const Xform& a_controller, int a_side, const Grip& a_grip, const m::Vec3& a_wrist)
        {
            Xform moved;
            moved.t = a_wrist;
            return Compose(Compose(a_controller, GunOnController(a_side, a_grip)), moved);
        }

        m::Vec3 PalmOn(const Xform& a_controller, int a_side)
        {
            const Xform hand = Compose(Compose(a_controller, GunOnController(a_side, GunGripDefault())), HandOnGun(a_side));
            return Apply(hand, m::Vec3{ GetSettings().twoHandPalm, 0, 0 });
        }

        bool HeldFingers(bool a_round, int a_side, std::array<float, 15>& a_out, std::string& a_key)
        {
            std::scoped_lock l(g_gripMutex);
            const HeldHolds& held = a_round ? g_heldRound : g_heldMagazine;
            const auto* fingers = FingersFor(held.set, a_side);
            if (!fingers) return false;
            a_out = *fingers;
            a_key = FingersKey(held.set, a_side, a_round, held.mod);
            return true;
        }

        std::mutex                            g_fingerTipMutex;
        m::Vec3                               g_fingerTip[2]{};
        m::Vec3                               g_knuckle[2]{};
        std::chrono::steady_clock::time_point g_fingerTipAt[2]{};

        struct AnimFingers
        {
            m::Mat3 turn[5][3]{}, wrote[5][3]{};
            bool    have = false, posed = false;
        };
        AnimFingers g_animFingers;

        void PoseFingers(RE::BSFlattenedBoneTree* a_tree, const Bones& a_bones, int a_side, const Controller& a_hand, float a_dt)
        {
            const auto& s = GetSettings();
            struct Joint { m::Quat closed, open; };
            struct Joints { Joint joint[2][5][3]; };
            static const Joints s_poses = [] {
                const auto mat = [](const float* a_rows) {
                    m::Mat3 r;   // the table is rows of the game's matrix, the way round ToXform reads them
                    for (int row = 0; row < 3; ++row) for (int col = 0; col < 3; ++col) r.m[col][row] = a_rows[row * 3 + col];
                    return r;
                };
                Joints poses;
                for (int side = 0; side < 2; ++side) for (int f = 0; f < 5; ++f) for (int j = 0; j < 3; ++j) {
                    const auto& pose = kFingerPoses[side][f][j];
                    poses.joint[side][f][j] = { m::QuatOf(mat(pose.closed)), m::QuatOf(mat(pose.open)) };
                }
                return poses;
            }();
            static float s_curl[2][5][3]{};
            const std::uint32_t b = a_hand.buttons;
            const float grip = FingerCurl(std::max(a_hand.grip, (b & kGrip) ? 1.0f : 0.0f), false, s.fingerTouchCurl);   // some controllers only say it's pressed
            const float wanted[5]{
                ThumbCurl((b & (kA | kATouch)) != 0, (b & (kB | kBTouch)) != 0, (b & (kStickClick | kStickTouch)) != 0, s.thumbCurlA, s.thumbCurlB, s.thumbCurlStick),
                FingerCurl(a_hand.trigger, (b & kTriggerTouch) != 0, s.fingerTouchCurl), grip, grip, grip };
            const bool holdingRound = reload::HoldingRound();
            const bool holdingHere = a_side == 1 - s.gunHand && (holdingRound || reload::HoldingMagazine());
            const float holding = holdingHere ? s.reloadHeldCurl : 0.0f;
            std::array<float, 15> saved{};
            std::string savedKey;
            bool posed = holdingHere && s.reloadHeldFingers && HeldFingers(holdingRound, a_side, saved, savedKey);
            const bool throwPosed = !posed && !holdingHere && throwing::SavedFingers(a_side, saved);
            if (throwPosed) {
                posed = true;
                savedKey = "sThrowFingers";
            }
            static float s_thumbTurn[2]{};
            static m::Quat s_thumbTurnBy[2]{};
            float thumbDegrees[3]{};
            const bool thumbTurned = throwPosed && throwing::SavedThumb(a_side, thumbDegrees);
            if (thumbTurned) s_thumbTurnBy[a_side] = m::QuatOf(FromEulerDegrees(thumbDegrees[0], thumbDegrees[1], thumbDegrees[2]));
            s_thumbTurn[a_side] = StepCurl(s_thumbTurn[a_side], thumbTurned ? 1.0f : 0.0f, s.fingerSeconds, a_dt);
            static bool s_posed[2]{}, s_throwPosed[2]{};
            if (posed != s_posed[a_side] && (throwPosed || s_throwPosed[a_side] ? s.throwLog : s.reloadLog))
                REX::INFO("hands: the {} hand's fingers {}", a_side == 1 ? "right" : "left", posed ? "from " + savedKey : std::string{ "from its controller" });
            s_posed[a_side] = posed;
            s_throwPosed[a_side] = throwPosed;
            Xform box;
            m::Vec3 boxLo, boxHi;
            const bool closing = !holdingHere && !posed && (grab::FingerBox(a_side, box, boxLo, boxHi) || throwing::FingerBox(a_side, box, boxLo, boxHi));
            float touch[5]{ 1, 1, 1, 1, 1 };
            grab::HeldShape shape;
            const Xform boxInHand = box;   // in units, in the hand's frame, for the log
            if (closing) {
                const Xform handBone = WorldOf(a_tree, a_bones.arm[a_side].hand);
                if (handBone.s > 1e-4f) { box.t = m::Scale(box.t, 1.0f / handBone.s); box.s /= handBone.s; }   // the fingers' places are in the bone's units
                shape = grab::ShapeOf(box, boxLo, boxHi, s.grabFingersRoundWithin);
                for (int f = 0; f < 5; ++f) {
                    grab::FingerChain chain;
                    chain.tip = s.grabFingerTip;
                    bool bones = true;
                    for (int j = 0; j < 3 && bones; ++j) {
                        const int bone = a_bones.finger[a_side][f][j];
                        bones = bone >= 0;
                        if (!bones) break;
                        chain.at[j] = LocalOf(a_tree, bone).t;
                        chain.open[j] = s_poses.joint[a_side][f][j].open;
                        chain.closed[j] = s_poses.joint[a_side][f][j].closed;
                    }
                    if (bones) touch[f] = grab::CurlToTouch(chain, shape, s.grabFingerRadius, 1.0f);
                }
            }
            static bool s_closing[2]{};
            static int s_closingSaid[2]{};
            if (closing != s_closing[a_side] && s.grabLog)
                REX::INFO("hands: the {} hand's fingers {}", a_side == 1 ? "right" : "left", closing ? "close on what it holds" : "from its controller again");
            s_closing[a_side] = closing;
            if (closing && s.grabLog && s_closingSaid[a_side]++ % 90 == 0) {
                const m::Vec3 middle = Apply(boxInHand, m::Scale(m::Add(boxLo, boxHi), 0.5f));
                const m::Vec3 bx = m::Column(boxInHand.r, 0), by = m::Column(boxInHand.r, 1), bz = m::Column(boxInHand.r, 2);
                REX::INFO("hands: the {} hand's fingers on what it holds, thumb to little: {:.2f} {:.2f} {:.2f} {:.2f} {:.2f}; on {}; its bounds ({:.1f} {:.1f} {:.1f}) to ({:.1f} {:.1f} {:.1f}) "
                    "at ({:.1f} {:.1f} {:.1f}) in the hand, x ({:.2f} {:.2f} {:.2f}) y ({:.2f} {:.2f} {:.2f}) z ({:.2f} {:.2f} {:.2f}), scale {:.2f}; their middle at ({:.1f} {:.1f} {:.1f}) in the hand",
                    a_side == 1 ? "right" : "left", touch[0], touch[1], touch[2], touch[3], touch[4], shape.round ? std::format("a rod {:.1f} round", shape.radius) : std::string("its box"),
                    boxLo.x, boxLo.y, boxLo.z, boxHi.x, boxHi.y, boxHi.z, boxInHand.t.x, boxInHand.t.y, boxInHand.t.z, bx.x, bx.y, bx.z, by.x, by.y, by.z, bz.x, bz.y, bz.z, boxInHand.s,
                    middle.x, middle.y, middle.z);
            }
            if (!closing) s_closingSaid[a_side] = 0;
            const float hint = grab::FingerHint(a_side);
            static bool s_hintSaid[2]{};
            if ((hint > 0) != s_hintSaid[a_side] && s.grabLog)
                REX::INFO("hands: the {} hand's fingers {} {:.2f}; index curl now {:.2f}", a_side == 1 ? "right" : "left", hint > 0 ? "hint, at least" : "lose the hint of", hint, s_curl[a_side][1][0]);
            s_hintSaid[a_side] = hint > 0;
            for (int f = 0; f < 5; ++f) {
                const float fromController = std::max({ wanted[f], s.fingerRestCurl, hint, f > 0 ? holding : 0.0f });
                for (int j = 0; j < 3; ++j) {
                    float& curl = s_curl[a_side][f][j];
                    curl = StepCurl(curl, posed ? JointCurl(saved, f, j) : closing ? touch[f] : fromController, s.fingerSeconds, a_dt);
                    const int bone = a_bones.finger[a_side][f][j];
                    if (bone < 0) continue;
                    const auto& pose = s_poses.joint[a_side][f][j];
                    Xform local = LocalOf(a_tree, bone);
                    local.r = m::MatOf(m::Slerp(pose.open, pose.closed, curl));
                    if (f == 0 && j == 0 && s_thumbTurn[a_side] > 0)
                        local.r = m::Mul(local.r, m::MatOf(m::Slerp(m::Quat{}, s_thumbTurnBy[a_side], s_thumbTurn[a_side])));
                    PutLocal(a_tree, bone, local);
                    if (a_side == 1) { g_animFingers.wrote[f][j] = local.r; g_animFingers.posed = true; }
                }
            }
            static int s_throwPosedFrames[2]{};
            if (!throwPosed) s_throwPosedFrames[a_side] = 0;
            else if (s.throwLog && ++s_throwPosedFrames[a_side] == 90) {
                const auto& c = s_curl[a_side];
                REX::INFO("hands: the {} hand's fingers as put from sThrowFingers, thumb to little, root to tip: {:.2f} {:.2f} {:.2f}, {:.2f} {:.2f} {:.2f}, "
                    "{:.2f} {:.2f} {:.2f}, {:.2f} {:.2f} {:.2f}, {:.2f} {:.2f} {:.2f}", a_side == 1 ? "right" : "left", c[0][0], c[0][1], c[0][2], c[1][0], c[1][1],
                    c[1][2], c[2][0], c[2][1], c[2][2], c[3][0], c[3][1], c[3][2], c[4][0], c[4][1], c[4][2]);
                if (thumbTurned) REX::INFO("hands: the {} hand's thumb root turned past its curl by {:.2f},{:.2f},{:.2f} from sThrowThumb, {:.0f}% in",
                    a_side == 1 ? "right" : "left", thumbDegrees[0], thumbDegrees[1], thumbDegrees[2], s_thumbTurn[a_side] * 100);
            }
            Xform tip;
            bool bones = true;
            for (int j = 0; j < 3 && bones; ++j) {
                const int bone = a_bones.finger[a_side][1][j];
                bones = bone >= 0;
                if (bones) tip = Compose(tip, LocalOf(a_tree, bone));
            }
            m::Vec3 knuckle{};
            if (const int a = a_bones.finger[a_side][2][0], b2 = a_bones.finger[a_side][2][1], c = a_bones.finger[a_side][2][2]; a >= 0 && b2 >= 0 && c >= 0) {
                const Xform first = LocalOf(a_tree, a), second = Compose(first, LocalOf(a_tree, b2)), third = Compose(second, LocalOf(a_tree, c));
                const auto& rows = kFingerPoses[a_side][2][1].closed;   // its first row is where the second bone's x goes as it curls
                m::Vec3 out = m::Sub(second.t, m::Scale(m::Add(first.t, third.t), 0.5f));
                if (m::Length(out) < 0.2f) out = m::Mul(first.r, m::Vec3{ 0, -rows[1], -rows[2] });
                out = m::Normalized(out);
                knuckle = m::Add(second.t, m::Scale(out, s.grabFingerRadius));
            } else bones = false;
            if (bones) {
                std::scoped_lock l(g_fingerTipMutex);
                g_knuckle[a_side] = knuckle;
                g_fingerTip[a_side] = Apply(tip, m::Vec3{ s.grabFingerTip, 0, 0 });
                g_fingerTipAt[a_side] = std::chrono::steady_clock::now();
            }
        }

        RE::NiAVObject* FireNode(RE::BSFlattenedBoneTree* a_tree, int a_weapon)
        {
            if (a_weapon < 0) return nullptr;
            auto* node = a_tree->bone[a_weapon].node.get();
            if (!node || node->children.empty()) return nullptr;
            static RE::BSFixedString& s_name = Forever<RE::BSFixedString>("ProjectileNode");
            return node->GetObjectByName(s_name);
        }

        // the M82a3 AMR (Weaponsmith Extended 2) hangs its ProjectileNode turned 90 degrees, its +y up the gun
        m::Vec3 ShotAlong(const Xform& a_muzzle, const Xform& a_weapon)
        {
            const m::Vec3 along = m::Normalized(m::Column(a_muzzle.r, 1)), forward = m::Normalized(m::Column(a_weapon.r, 1));
            const float limit = GetSettings().muzzleAwayDegrees;
            if (limit >= 180 || m::Dot(along, forward) >= std::cos(m::Rad(limit))) return along;
            static const RE::TESForm* s_said = nullptr;
            auto* const player = RE::PlayerCharacter::GetSingleton();
            const RE::TESForm* const form = player ? equipped::InHand(player).form : nullptr;
            if (form != s_said) {
                s_said = form;
                REX::INFO("hands: {:08X}'s projectile node points {:.0f} degrees from the gun's forward: shots and the laser along the gun's ([Hands] fMuzzleAwayDegrees)",
                    form ? form->GetFormID() : 0, std::acos(std::clamp(m::Dot(along, forward), -1.0f, 1.0f)) * 57.29578f);
            }
            return forward;
        }

        // A shot's flash and smoke. The game hangs them on a node of their own under the first-person root, and each frame places that
        // node from the projectile node as the animation posed it: MuzzleFlash's placement (Address Library 2236918, 0x140e3f750 in
        // 1.11.240), from its update (2236917, 0x140e3f560), copies the projectile node's world through the inverse of the root's into the
        // flash node's local. That runs before the gun goes on the controller, so the flash and the smoke stayed where the animation holds
        // the gun, in front of the body. Once the gun is posed, PlaceMuzzleFlash does the same sum from where the projectile node is now.
        // FRIK's WeaponPositionAdjuster::fixMuzzleFlashPosition (Fallout 4 VR Body, GPL-3.0) does this for FO4VR, and NVVR's
        // PlaceMuzzleFlash for New Vegas. The layout, from FRIK's MuzzleFlash and from what the placement reads and writes: the flash's
        // node at +0x10, the projectile node at +0x18.
        struct MuzzleFlashNodes
        {
            std::uint64_t   unk00;
            std::uint64_t   unk08;
            RE::NiAVObject* flash;        // 10
            RE::NiAVObject* projectile;   // 18
        };

        template <class F>
        void WithMuzzleFlash(RE::PlayerCharacter* a_player, F&& a_do)
        {
            auto* const process = a_player->currentProcess;
            auto* const data = process ? process->middleHigh : nullptr;
            if (!data) return;
            static const std::uintptr_t s_weaponData = RE::VTABLE::EquippedWeaponData[0].address();
            RE::BSAutoLock lock{ data->equippedItemsLock };
            for (auto& item : data->equippedItems) {
                auto* const itemData = item.data.get();
                if (!itemData || *reinterpret_cast<const std::uintptr_t*>(itemData) != s_weaponData) continue;
                auto* const nodes = reinterpret_cast<MuzzleFlashNodes*>(static_cast<RE::EquippedWeaponData*>(itemData)->muzzleFlash);
                if (nodes && nodes->flash && nodes->projectile) { a_do(*nodes); return; }
            }
        }

        void LogFlashTree(RE::NiAVObject* a_obj, const m::Vec3& a_from, int a_depth)
        {
            if (!a_obj || a_depth > 6) return;
            const m::Vec3 at = ToXform(a_obj->world).t;
            REX::INFO("hands:   {:{}}{} '{}' culled {} {:.1f} units from the projectile node", "", a_depth * 2, a_obj->GetRTTI() ? a_obj->GetRTTI()->GetName() : "?", a_obj->name.c_str(),
                a_obj->GetAppCulled(), m::Length(m::Sub(at, a_from)));
            if (auto* n = a_obj->IsNode())
                for (auto& c : n->children) LogFlashTree(c.get(), a_from, a_depth + 1);
        }

        bool Named(std::string_view a_name, std::string_view a_list)
        {
            for (auto part : std::views::split(a_list, ','))
                if (std::string_view{ part.begin(), part.end() } == a_name && !a_name.empty()) return true;
            return false;
        }
        void CullNamed(RE::NiAVObject* a_object, std::string_view a_list, int a_depth)
        {
            if (!a_object || a_depth > 32) return;
            if (!a_object->GetAppCulled() && Named(a_object->name.c_str(), a_list)) {
                a_object->SetAppCulled(true);
                REX::INFO("hands: '{}' under the weapon left undrawn (sCullNodes)", a_object->name.c_str());
            }
            if (auto* node = a_object->IsNode())
                for (auto& child : node->children) CullNamed(child.get(), a_list, a_depth + 1);
        }

        // simulated in the world, the puffs come where the animation holds the weapon, before the hand moves it
        void LocalParticles(RE::NiAVObject* a_object, int a_depth, int& a_changed)
        {
            if (!a_object || a_depth > 32) return;
            if (auto* ps = netimmerse_cast<RE::NiParticleSystem*>(a_object); ps && ps->worldSpace) {
                ps->worldSpace = false;
                ++a_changed;
                REX::INFO("hands: the weapon's particles '{}' ({}) now move with it, not the world ([Hands] sWeaponParticlesLocal)", a_object->name.c_str(),
                    a_object->GetRTTI() ? a_object->GetRTTI()->GetName() : "?");
            }
            if (auto* node = a_object->IsNode())
                for (auto& child : node->children) LocalParticles(child.get(), a_depth + 1, a_changed);
        }

        // the game lights the first-person gun with the body's copy of its lights, placed at the animation's grip
        struct LightPair { RE::NiPointer<RE::NiAVObject> body, drawn; };
        struct LightPlace { RE::NiPointer<RE::NiAVObject> light; RE::NiPoint3 at; };
        std::mutex              g_lightMutex;
        std::vector<LightPlace> g_lightPlaces;
        void PairLights(RE::NiAVObject* a_body, RE::NiAVObject* a_drawn, int a_depth, std::vector<LightPair>& a_out)
        {
            if (!a_body || !a_drawn || a_depth > 32) return;
            if (netimmerse_cast<RE::NiLight*>(a_body)) { a_out.push_back({ RE::NiPointer<RE::NiAVObject>(a_body), RE::NiPointer<RE::NiAVObject>(a_drawn) }); return; }
            auto* const body = a_body->IsNode();
            auto* const drawn = a_drawn->IsNode();
            if (!body || !drawn) return;
            for (auto& child : body->children) {
                if (!child) continue;
                for (auto& other : drawn->children)
                    if (other && other->name == child->name) { PairLights(child.get(), other.get(), a_depth + 1, a_out); break; }
            }
        }
        bool HasLight(RE::NiAVObject* a_object, int a_depth)
        {
            if (!a_object || a_depth > 32) return false;
            if (netimmerse_cast<RE::NiLight*>(a_object)) return true;
            if (auto* node = a_object->IsNode())
                for (auto& child : node->children) if (HasLight(child.get(), a_depth + 1)) return true;
            return false;
        }

        void PlaceMuzzleFlash(RE::PlayerCharacter* a_player, RE::NiAVObject* a_fireNode, bool a_place, bool a_log)
        {
            WithMuzzleFlash(a_player, [&](MuzzleFlashNodes& a_nodes) {
                auto* const parent = a_nodes.flash->parent;
                if (!parent) return;
                const Xform was = ToXform(a_nodes.flash->world), at = ToXform(a_nodes.projectile->world);
                if (a_log) {
                    REX::INFO("hands: muzzle flash '{}' under '{}', from '{}'{}; the game had it {:.1f} units from that node", a_nodes.flash->name.c_str(), parent->name.c_str(),
                        a_nodes.projectile->name.c_str(), a_nodes.projectile == a_fireNode ? ", the gun's own" : ", NOT the gun's own", m::Length(m::Sub(was.t, at.t)));
                    static RE::NiAVObject* s_treeLogged = nullptr;
                    if (s_treeLogged != a_nodes.flash) { s_treeLogged = a_nodes.flash; LogFlashTree(a_nodes.flash, at.t, 0); }
                }
                if (!a_place) return;
                FromXform(Compose(Inverse(ToXform(parent->world)), at), a_nodes.flash->local);
                RE::NiUpdateData update;
                a_nodes.flash->UpdateDownwardPass(update, 0);
                const m::Vec3 now = ToXform(a_nodes.flash->world).t;
                if (a_log) REX::INFO("hands: muzzle flash placed {:.1f} units from where the game had it, now {:.2f} from the node", m::Length(m::Sub(was.t, now)), m::Length(m::Sub(now, at.t)));
            });
        }

        // beam update 0x140e1e600, vtable 0x14257b2f0 (id 700255) slot 0xCF, shooter handle +0x1A8: it starts beams at the animation's muzzle
        struct LiveBeam
        {
            RE::ObjectRefHandle                   ref;
            std::chrono::steady_clock::time_point seen;
        };
        std::mutex                                                g_beamMutex;
        std::array<LiveBeam, 16>                                  g_beams{};
        REL::THookVFT<void(RE::BeamProjectile*, float)>*         g_beamHook = nullptr;
        std::uint64_t                                             g_beamsMoved = 0;
        m::Vec3                                                   g_beamMuzzle{};
        std::uint64_t                                             g_beamShotsSeen = 0;
        int                                                       g_beamEyeFrames = 0;

        void HookedBeamUpdate(RE::BeamProjectile* a_this, float a_delta)
        {
            (*g_beamHook)(a_this, a_delta);
            if (!a_this || !GetSettings().placeBeams) return;
            auto* const player = RE::PlayerCharacter::GetSingleton();
            if (!player || a_this->shooter.get().get() != player) return;
            const auto now = std::chrono::steady_clock::now();
            const RE::ObjectRefHandle me = a_this->GetHandle();
            std::scoped_lock l(g_beamMutex);
            LiveBeam* slot = &g_beams[0];
            for (auto& b : g_beams) {
                if (b.ref == me) { slot = &b; break; }
                if (!b.ref || b.seen < slot->seen) slot = &b;
            }
            *slot = { me, now };
        }

        // flame update 0x140e2fd30: slot 0xCF of vtable 0x14257d158 (id 407784); the spray needs the gun's turn, not only its move
        REL::THookVFT<void(RE::FlameProjectile*, float)>* g_flameHook = nullptr;
        std::mutex                                         g_flameMutex;
        Xform                                              g_flameGame, g_flameDrawn;
        std::chrono::steady_clock::time_point              g_flameSeen{};
        void HookedFlameUpdate(RE::FlameProjectile* a_this, float a_delta)
        {
            (*g_flameHook)(a_this, a_delta);
            auto* const player = RE::PlayerCharacter::GetSingleton();
            if (!a_this || !player || a_this->shooter.get().get() != player) return;
            auto* const root = a_this->Get3D();
            if (!root || !root->parent) return;
            const auto& s = GetSettings();
            if (!s.cullNodes.empty() && !root->GetAppCulled() && Named(root->name.c_str(), s.cullNodes)) {
                root->SetAppCulled(true);
                REX::INFO("hands: a flame's '{}' left undrawn (sCullNodes)", root->name.c_str());
            }
            Xform game, drawn;
            {
                std::scoped_lock l(g_flameMutex);
                if (std::chrono::steady_clock::now() - g_flameSeen > std::chrono::milliseconds(200)) return;
                game = g_flameGame;
                drawn = g_flameDrawn;
            }
            // the game never sets the root's local again, so moving it each update compounded (28, 52, 74 units off)
            struct Locals { RE::NiTransform game, written; std::uint64_t seen; };
            static std::unordered_map<RE::NiAVObject*, Locals> s_locals;
            static std::uint64_t s_updates = 0;
            ++s_updates;
            const auto same = [](const RE::NiTransform& a, const RE::NiTransform& b) {
                if (a.translate.x != b.translate.x || a.translate.y != b.translate.y || a.translate.z != b.translate.z || a.scale != b.scale) return false;
                for (int r = 0; r < 3; ++r)
                    if (a.rotate.entry[r].x != b.rotate.entry[r].x || a.rotate.entry[r].y != b.rotate.entry[r].y || a.rotate.entry[r].z != b.rotate.entry[r].z) return false;
                return true;
            };
            RE::NiTransform gameLocal = root->local;
            if (const auto it = s_locals.find(root); it != s_locals.end() && same(root->local, it->second.written)) gameLocal = it->second.game;
            const m::Vec3 place{ player->data.location.x, player->data.location.y, player->data.location.z };
            Xform here = Compose(ToXform(root->parent->world), ToXform(gameLocal));
            here.t = m::Sub(here.t, place);
            if (s.logShots) {
                static int s_said = 0;
                if (s_said++ < 8) {
                    const auto degrees = [](const m::Vec3& a, const m::Vec3& b) { return std::acos(std::clamp(m::Dot(a, b) / std::max(m::Length(a) * m::Length(b), 1e-6f), -1.0f, 1.0f)) * 57.29578f; };
                    const m::Vec3 y = m::Column(here.r, 1);
                    REX::INFO("hands: a flame '{}' under '{}' {:.1f} units from the game's muzzle and {:.1f} from the drawn; its y {:.1f} degrees off the game's muzzle's, {:.1f} off the drawn's",
                        root->name.c_str(), root->parent->name.c_str(), m::Length(m::Sub(here.t, game.t)), m::Length(m::Sub(here.t, drawn.t)), degrees(y, m::Column(game.r, 1)), degrees(y, m::Column(drawn.r, 1)));
                }
            }
            if (!s.placeFlames) return;
            // a new flame's first update is at the launch, already the drawn muzzle
            if (m::Length(m::Sub(here.t, game.t)) >= m::Length(m::Sub(here.t, drawn.t))) return;
            Xform moved = Compose(Compose(drawn, Inverse(game)), here);
            // unturned, its y stayed 13 degrees off the drawn muzzle's, the line shots leave along (bAimFromMuzzle)
            moved.r = m::Mul(m::TurnFromTo(m::Column(moved.r, 1), m::Column(drawn.r, 1)), moved.r);
            moved.t = m::Add(moved.t, place);
            FromXform(Compose(Inverse(ToXform(root->parent->world)), moved), root->local);
            s_locals[root] = { gameLocal, root->local, s_updates };
            if (s_locals.size() > 256) std::erase_if(s_locals, [](const auto& a_entry) { return a_entry.second.seen + 600 < s_updates; });
            RE::NiUpdateData update;
            root->UpdateDownwardPass(update, 0);
            if (s.logShots) {
                static int s_said = 0;
                if (s_said++ < 8) {
                    const m::Vec3 y = m::Column(moved.r, 1), want = m::Column(drawn.r, 1);
                    REX::INFO("hands: a flame '{}' moved {:.1f} units with the gun, onto the drawn muzzle's place {:.1f} off, its y {:.1f} degrees off the drawn's", root->name.c_str(),
                        m::Length(m::Sub(moved.t, m::Add(here.t, place))), m::Length(m::Sub(m::Sub(moved.t, place), drawn.t)),
                        std::acos(std::clamp(m::Dot(y, want) / std::max(m::Length(y) * m::Length(want), 1e-6f), -1.0f, 1.0f)) * 57.29578f);
                }
            }
        }

        // the first-person tree's world is the game's less the player's place; a beam's is the game's own
        void PlaceBeams(const RE::PlayerCharacter* a_player, const RE::NiAVObject* a_muzzle, bool a_log)
        {
            std::array<LiveBeam, 16> beams;
            const auto now = std::chrono::steady_clock::now();
            {
                std::scoped_lock l(g_beamMutex);
                for (auto& b : g_beams)
                    if (b.ref && now - b.seen > std::chrono::milliseconds(250)) b = {};
                beams = g_beams;
                g_beamMuzzle = ToXform(a_muzzle->world).t;
            }
            const m::Vec3 muzzle = m::Add(ToXform(a_muzzle->world).t, m::Vec3{ a_player->data.location.x, a_player->data.location.y, a_player->data.location.z });
            for (const auto& b : beams) {
                if (!b.ref) continue;
                const RE::NiPointer<RE::TESObjectREFR> ref = b.ref.get();
                auto* const root = ref ? ref->Get3D() : nullptr;
                if (!root || !root->parent) continue;
                Xform world = ToXform(root->world);
                const m::Vec3 shift = m::Sub(muzzle, world.t);
                const float units = m::Length(shift);
                if (!(units > 0.5f) || units > 300.0f) {
                    if (a_log) REX::INFO("hands: a beam {:.1f} units from the muzzle: left where it is", units);
                    continue;
                }
                world.t = muzzle;
                // turned onto each beam's own hit, as a Beam Splitter's fan out; its angles hold the game's aim
                const m::Vec3 along = m::Normalized(m::Column(ToXform(a_muzzle->world).r, 1));
                const m::Vec3 was = m::Normalized(m::Column(world.r, 1));
                const auto off = [&](const m::Vec3& a_way) { return std::acos(std::clamp(m::Dot(was, m::Normalized(a_way)), -1.0f, 1.0f)) * 57.29578f; };
                const auto offMuzzle = [&](const m::Vec3& a_way) { return std::acos(std::clamp(m::Dot(along, m::Normalized(a_way)), -1.0f, 1.0f)) * 57.29578f; };
                auto* const projectile = static_cast<RE::Projectile*>(ref.get());
                const m::Vec3 moving{ projectile->movementDirection.x, projectile->movementDirection.y, projectile->movementDirection.z };
                const m::Vec3 angled = aim::WayOf(ref->data.angle.z, ref->data.angle.x);
                m::Vec3 own = along;
                const char* ownFrom = "the drawn muzzle's line";
                if (m::Length(moving) > 1.0f) { own = m::Normalized(moving); ownFrom = "the way it's moving"; }
                std::string hitText = "no hit";
                if (!projectile->impacts.empty()) {
                    const auto& at = projectile->impacts[0].location;
                    const m::Vec3 toHit = m::Sub(m::Vec3{ at.x, at.y, at.z }, muzzle);
                    hitText = std::format("its hit {:.0f} units away {:.1f} degrees off the drawn muzzle's line", m::Length(toHit), offMuzzle(toHit));
                    if (m::Length(toHit) > 1.0f) { own = m::Normalized(toHit); ownFrom = "the line to its hit"; }
                }
                const float offDegrees = off(own);
                if (GetSettings().turnBeams) world.r = m::Mul(m::TurnFromTo(was, own), world.r);
                if (a_log || g_beamsMoved < 5)
                    REX::INFO("hands: beam {:x}: {}; its angles {:.1f} degrees off the drawn muzzle's line, moving {:.1f} (length {:.2f}); turned by {:.1f} onto {}",
                        ref->GetFormID(), hitText, offMuzzle(angled), m::Length(moving) > 0.01f ? offMuzzle(moving) : -1.0f, m::Length(moving), offDegrees, ownFrom);
                FromXform(Compose(Inverse(ToXform(root->parent->world)), world), root->local);
                RE::NiUpdateData update;
                root->UpdateDownwardPass(update, 0);
                if (a_log || g_beamsMoved < 5)
                    REX::INFO("hands: a beam '{}' moved {:.1f} units onto the muzzle as drawn; its line {:.1f} degrees off its own{}", root->name.c_str(), units,
                        offDegrees, GetSettings().turnBeams ? ", turned onto it" : "");
                ++g_beamsMoved;
            }
        }

        REL::THook<bool(RE::ProjectileLaunchData*)>* g_prepareHook = nullptr;
        std::atomic<std::uint64_t> g_shots{ 0 };

        std::unordered_map<const RE::BGSAimModel*, float> g_viewKick;

        // game's thread only; a copy with a kick in it is new, even at an old address
        std::unordered_map<const RE::AimModel*, float> g_equippedKick;
        bool EquippedKick(RE::AimModel* a_aim, float& a_degrees)
        {
            if (!a_aim) return false;
            auto& d = a_aim->aimModelData;
            const float own = (d.aimModelRecoilMaxDegPerShot + d.aimModelRecoilMinDegPerShot) * 0.5f;
            if (d.aimModelRecoilMaxDegPerShot != 0 || d.aimModelRecoilMinDegPerShot != 0) {
                g_equippedKick.insert_or_assign(a_aim, own);
                if (GetSettings().logShots) REX::INFO("hands: the equipped gun's aim model copy kicks {:.2f} degrees ({:.2f} to {:.2f}): taken off the view", own, d.aimModelRecoilMinDegPerShot, d.aimModelRecoilMaxDegPerShot);
                d.aimModelRecoilMaxDegPerShot = 0;
                d.aimModelRecoilMinDegPerShot = 0;
            }
            const auto it = g_equippedKick.find(a_aim);
            if (it == g_equippedKick.end()) return false;
            a_degrees = it->second;
            return true;
        }

        // game's thread only; the equipped copy is scaled: the aim model misses equipped guns and NPCs share it
        struct Cone
        {
            float least = 0, most = 0, perShot = 0;
            float wroteLeast = 0, wroteMost = 0, wrotePerShot = 0;
        };
        std::unordered_map<const RE::AimModel*, Cone> g_cones;
        RE::AimModel* PlayersAimModel(RE::PlayerCharacter* a_player, std::uint32_t a_equipIndex)
        {
            auto* const process = a_player->currentProcess;
            auto* const data = process ? process->middleHigh : nullptr;
            if (!data) return nullptr;
            RE::BSAutoLock lock{ data->equippedItemsLock };
            for (auto& item : data->equippedItems) {
                if (!item.item.object || !item.item.object->As<RE::TESObjectWEAP>() || item.equipIndex.index != a_equipIndex || !item.data) continue;
                return static_cast<RE::EquippedWeaponData*>(item.data.get())->aimModel;
            }
            return nullptr;
        }
        void ScaleSpread(RE::PlayerCharacter* a_player, const RE::ProjectileLaunchData* a_data)
        {
            auto* const aim = PlayersAimModel(a_player, a_data->equipIndex.index);
            if (!aim) return;
            auto& d = aim->aimModelData;
            auto it = g_cones.find(aim);
            const bool fresh = it == g_cones.end() || d.aimModelMinConeDegrees != it->second.wroteLeast || d.aimModelMaxConeDegrees != it->second.wroteMost ||
                d.aimModelConeIncreasePerShot != it->second.wrotePerShot;
            if (fresh) it = g_cones.insert_or_assign(aim, Cone{ d.aimModelMinConeDegrees, d.aimModelMaxConeDegrees, d.aimModelConeIncreasePerShot }).first;
            const auto& s = GetSettings();
            const float k = s.spreadAtSights ? std::max(0.0f, d.aimModelConeIronSightsMultiplier) : s.spreadScale;
            if (fresh) {
                REX::INFO("hands: the player's gun has a cone of {:.2f} to {:.2f} degrees, {:.2f} more a shot, {:.2f} now; the player's shots get {:.2f} of it",
                    it->second.least, it->second.most, it->second.perShot, aim->fireConeSize, k);
            }
            d.aimModelMinConeDegrees = it->second.least * k;
            d.aimModelMaxConeDegrees = it->second.most * k;
            d.aimModelConeIncreasePerShot = it->second.perShot * k;
            it->second.wroteLeast = d.aimModelMinConeDegrees;
            it->second.wroteMost = d.aimModelMaxConeDegrees;
            it->second.wrotePerShot = d.aimModelConeIncreasePerShot;
            aim->fireConeSize = std::clamp(aim->fireConeSize, d.aimModelMinConeDegrees, d.aimModelMaxConeDegrees);
        }
        std::atomic<float> g_kickToAdd{ 0.0f };   // from the game's thread to the render thread
        std::atomic<std::uint32_t> g_gunFired{ 0 };   // counted in GunFired, read on the render thread
        std::atomic<float> g_kickScale{ 1.0f };

        // keywords by editor ID, kept at BGSKeyword +0x20 (Fallout4.esm's WeaponType ones)
        recoil::Family FamilyOf(const RE::ProjectileLaunchData* a_data, const RE::TESObjectWEAP::InstanceData* a_instance, std::string& a_names)
        {
            const RE::BGSKeywordForm* form = a_instance && a_instance->keywords ? a_instance->keywords : nullptr;
            if (!form) if (auto* weapon = a_data->fromWeapon.object ? a_data->fromWeapon.object->As<RE::TESObjectWEAP>() : nullptr) form = weapon;
            recoil::Seen seen;
            if (form) form->ForEachKeyword([&](RE::BGSKeyword* a_keyword) {
                if (!a_keyword) return RE::BSContainer::ForEachResult::kContinue;
                const std::string_view name = a_keyword->formEditorID.c_str();
                seen.Add(name);
                if (name.starts_with("WeaponType")) a_names.append(a_names.empty() ? "" : " ").append(name.substr(10));
                return RE::BSContainer::ForEachResult::kContinue;
            });
            if (a_names.empty()) a_names = "none";
            a_names.append(a_instance && form == a_instance->keywords ? ", the instance's" : ", the weapon's");
            return seen.Of();
        }

        // id 2219554 at 0x140994b80, called only from 2233116 +0x12d; one pick serves the prompt, the activate button and loot menus
        using PickFn = void(void*, void*, const RE::NiPoint3*, const RE::NiPoint3*, std::int32_t);
        REL::THook<PickFn>* g_pickHook = nullptr;

        std::atomic<int>  g_pickSide{ -1 };
        std::atomic<bool> g_pickFound{ false };
        std::atomic<bool> g_pickMetRef{ false };
        std::atomic<std::uint32_t> g_pickRef{ 0 };
        int ConfiguredPickSide(const Settings& a_s) { return a_s.pickHandAt == "right" ? 1 : a_s.pickHandAt == "left" ? 0 : -1; }   // sHand, swapped left-handed with bHandSwaps
        int CurrentPickSide(const Settings& a_s)
        {
            const int configured = ConfiguredPickSide(a_s);
            if (configured < 0 || !a_s.pickEitherHand) return configured;
            const int side = g_pickSide.load();
            return side >= 0 ? side : configured;
        }

        struct EasedLines
        {
            std::mutex   mutex;
            RE::NiPoint3 origin[2];
            m::Vec3      along[2]{};
            std::chrono::steady_clock::time_point at[2]{};
        } g_eased;
        bool EasedLine(int a_side, RE::NiPoint3& a_origin, m::Vec3& a_along)
        {
            if (a_side < 0 || a_side > 1) return false;
            std::scoped_lock l(g_eased.mutex);
            if (std::chrono::steady_clock::now() - g_eased.at[a_side] > std::chrono::milliseconds(250) || m::Length(g_eased.along[a_side]) < 0.5f) return false;
            a_origin = g_eased.origin[a_side];
            a_along = g_eased.along[a_side];
            return true;
        }

        float TargetReach(const Settings& a_s)
        {
            if (a_s.handHudTargetReach >= 0) return a_s.handHudTargetReach;
            static float s_reach = -1;
            if (s_reach < 0) {
                auto* const setting = RE::GetINISetting("fActivatePickLength:Interface");   // its name in Fallout4.exe's strings
                if (setting && setting->GetType() == RE::Setting::SETTING_TYPE::kFloat && setting->GetFloat() > 0) {
                    s_reach = setting->GetFloat();
                    REX::INFO("hands: a target piece's point is kept within {:.0f} units of the pick's start, the game's fActivatePickLength ([HandHud] fTargetReachUnits -1)", s_reach);
                }
            }
            return std::max(s_reach, 0.0f);
        }

        // as 2233116 +0x132 reads it: getter 2219548 (0x140994460) copies a 0x24-byte result, handle first, under its lock
        std::uint32_t PickHandle(void* a_caster)
        {
            using Get_t = void*(void*, void*);
            static REL::Relocation<Get_t*> s_get{ REL::ID{ 2219548 } };
            alignas(16) std::byte out[0x40]{};
            s_get(a_caster, out);
            auto handle = *reinterpret_cast<RE::BSPointerHandle<RE::TESObjectREFR>*>(out);
            return handle.get() ? handle.get_handle() : 0u;
        }

        std::atomic<std::uint32_t> g_otherRef{ 0 };
        std::atomic<std::int64_t>  g_otherRefAt{ 0 };
        std::atomic<std::uint32_t> g_gameRef{ 0 };
        std::atomic<int>           g_gameRefSide{ -1 };
        std::atomic<std::int64_t>  g_gameRefAt{ 0 };
        std::int64_t NowMs() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
        void GameMet(std::uint32_t a_handle, int a_side)
        {
            g_gameRef = a_handle;
            g_gameRefSide = a_side;
            g_gameRefAt = NowMs();
        }

        // called from Update before g_active is set, past everything g_active stands for: hence a_inUpdate
        bool PickRay(const Frame& a_frame, RE::NiPoint3& a_origin, m::Vec3& a_along, bool a_inUpdate = false, int a_side = -2)
        {
            const auto& s = GetSettings();
            const int side = a_side > -2 ? a_side : CurrentPickSide(s);
            auto* cam = RE::PlayerCamera::GetSingleton();
            auto* root = cam ? cam->cameraRoot.get() : nullptr;
            const Frame& frame = a_frame;
            if (side < 0 || !(g_active || a_inUpdate) || !root || !frame.head.valid || !frame.hand[side].tracked) return false;
            const int gun = s.gunHand, off = 1 - gun;
            Grip grip = GunGripDefault();
            m::Vec3 wrist{};
            if (side == gun && g_gunDrawn) { std::scoped_lock l(g_gripMutex); grip = g_heldGrip; wrist = g_gunWrist; }
            const Xform controller = ControllerNow(frame.hand[side], frame.head, { 0, 0, 0 }, PlayYaw(), PlayHeading());
            Xform aim = GunOn(controller, side, grip, wrist);
            if (side == gun && g_gunDrawn && frame.hand[off].tracked) {
                TwoHand two;
                Carry carry;
                { std::scoped_lock l(g_gripMutex); two = g_twoHand; carry = g_carry; }
                const Xform offController = ControllerNow(frame.hand[off], frame.head, { 0, 0, 0 }, PlayYaw(), PlayHeading());
                aim = CarriedGun(HeldByTwo(aim, two, PalmOn(offController, off), TwoHandPivot(side, wrist)), offController, carry);
            }
            if (side == gun && g_gunDrawn) {
                std::scoped_lock l(g_gripMutex);
                aim = Compose(aim, g_bipodDelta);
                aim.t = m::Add(aim.t, g_gunPush);
            }
            a_along = m::Column(aim.r, 1);
            // the pick threads saw the game's own root half the time, 3.79 units off, so a still hand's pick flipped
            RE::NiPoint3 base = root->world.translate;
            if (float rootOff[3]; s.pickFromHeadsetRoot && HeadsetRootOffPlayer(rootOff))
                if (auto* const player = RE::PlayerCharacter::GetSingleton())
                    base = { player->data.location.x + rootOff[0], player->data.location.y + rootOff[1], player->data.location.z + rootOff[2] };
            a_origin = { base.x + aim.t.x, base.y + aim.t.y, base.z + aim.t.z };
            return true;
        }

        bool PickLine(const Frame& a_frame, int a_side, RE::NiPoint3& origin, m::Vec3& along);

        bool PickAlong(void* a_caster, void* a_what, const RE::NiPoint3* a_origin, const RE::NiPoint3* a_direction, std::int32_t a_layer, const Frame& a_frame, int a_side)
        {
            const auto& s = GetSettings();
            RE::NiPoint3 origin;
            m::Vec3 along;
            if (!PickLine(a_frame, a_side, origin, along)) return false;
            const RE::NiPoint3 direction{ along.x, along.y, along.z };
            if (s.logShots) {
                static int s_logged = 0;
                if (s_logged++ % 600 == 0) REX::INFO("hands: the pick goes from ({:.1f} {:.1f} {:.1f}) along ({:.2f} {:.2f} {:.2f}); the game's from ({:.1f} {:.1f} {:.1f}) along ({:.2f} {:.2f} {:.2f})", origin.x, origin.y, origin.z, along.x, along.y, along.z, a_origin->x, a_origin->y, a_origin->z, a_direction->x, a_direction->y, a_direction->z);
            }
            (*g_pickHook)(a_caster, a_what, &origin, &direction, a_layer);
            if (s.logPickFlips && a_side >= 0 && a_side <= 1) {
                struct Cast { std::uint32_t met = 0; RE::NiPoint3 origin; m::Vec3 along; void* what = nullptr; std::int32_t layer = 0; std::uint32_t thread = 0; };
                static Cast s_last[2];
                static std::mutex s_mutex;
                static int s_said = 0;
                const Cast now{ PickHandle(a_caster), origin, along, a_what, a_layer, REX::W32::GetCurrentThreadId() };
                std::scoped_lock l(s_mutex);
                Cast& was = s_last[a_side];
                if (now.met != was.met && s_said < 400) {
                    ++s_said;
                    const float moved = std::sqrt((origin.x - was.origin.x) * (origin.x - was.origin.x) + (origin.y - was.origin.y) * (origin.y - was.origin.y) +
                                                  (origin.z - was.origin.z) * (origin.z - was.origin.z));
                    const float turned = std::acos(std::clamp(m::Dot(along, was.along), -1.0f, 1.0f)) * 57.29578f;
                    REX::INFO("hands: pick flip, {} hand: {:08X} to {:08X}; the line's start moved {:.4f} units, turned {:.4f} deg; thread {} (was {}), query {} (was {}), group {} (was {}) ([Debug] bLogPickFlips)",
                        a_side == 1 ? "right" : "left", was.met, now.met, moved, turned, now.thread, was.thread, now.what, was.what, now.layer, was.layer);
                }
                was = now;
            }
            return true;
        }

        std::uint32_t OwnRayRef(const Frame& a_frame, int a_side)
        {
            RE::NiPoint3 origin;
            m::Vec3 along;
            if (!PickLine(a_frame, a_side, origin, along)) return 0u;
            static float s_reach = -1;
            if (s_reach <= 0) {
                auto* const setting = RE::GetINISetting("fActivatePickLength:Interface");
                s_reach = setting && setting->GetType() == RE::Setting::SETTING_TYPE::kFloat && setting->GetFloat() > 0 ? setting->GetFloat() : -1.0f;
            }
            const float reach = s_reach > 0 ? s_reach : 150.0f;
            static float s_radius = -1;
            if (s_radius < 0) {
                auto* const setting = RE::GetINISetting("fActivatePickRadius:Interface");
                if (setting && setting->GetType() == RE::Setting::SETTING_TYPE::kFloat) {
                    s_radius = std::max(0.0f, setting->GetFloat());
                    if (GetSettings().logActivate)
                        REX::INFO("hands: the game's pick is {:.1f} units wide each side of its line (fActivatePickRadius), {:.0f} long ([Activate] sBothPromptsRings)", s_radius, reach);
                }
            }
            const float radius = s_radius > 0 ? s_radius : 0.0f;
            const m::Vec3 start{ origin.x, origin.y, origin.z };
            const auto begun = std::chrono::steady_clock::now();
            int casts = 0;
            // a static under or behind a small thing (a table under a can) mustn't stop the rings
            const auto activatable = [](RE::TESObjectREFR* a_ref) {
                if (!a_ref || a_ref->IsPlayerRef() || a_ref->IsDisabled() || a_ref->IsDeleted()) return false;
                const auto* const base = a_ref->GetObjectReference();
                if (!base) return false;
                using T = RE::ENUM_FORM_ID;
                switch (base->GetFormType()) {
                case T::kACTI: case T::kALCH: case T::kAMMO: case T::kARMO: case T::kBOOK: case T::kCONT: case T::kDOOR: case T::kFLOR:
                case T::kFURN: case T::kINGR: case T::kKEYM: case T::kLIGH: case T::kMISC: case T::kNOTE: case T::kNPC_: case T::kTERM:
                case T::kWEAP: case T::kCMPO:
                    return true;
                default:
                    return false;
                }
            };
            const auto refAlong = [&](const m::Vec3& a_from) -> RE::TESObjectREFR* {
                ++casts;
                const auto ray = rays::Cast(a_from, m::Add(a_from, m::Scale(along, reach)), static_cast<std::uint32_t>(std::clamp(GetSettings().pickBothRayLayer, 0, 127)));
                auto* const ref = ray.hit && ray.object ? RE::TESObjectREFR::FindReferenceFor3D(ray.object) : nullptr;
                return activatable(ref) ? ref : nullptr;
            };
            auto* ref = refAlong(start);
            // the game's pick is wide (fActivatePickRadius); a centre ray alone missed a tin can beside the line
            const auto& s = GetSettings();
            float found = 0;
            if (!ref && radius > 0 && !s.pickBothRings.empty()) {
                m::Vec3 across = m::Cross(along, m::Vec3{ 0, 0, 1 });
                if (m::Length(across) < 1e-3f) across = { 1, 0, 0 };
                across = m::Normalized(across);
                const m::Vec3 up = m::Normalized(m::Cross(across, along));
                for (const float part : s.pickBothRings) {
                    for (int k = 0; k < 8 && !ref; ++k) {
                        const float t = k * 3.14159265f / 4.0f;
                        const m::Vec3 off = m::Add(m::Scale(across, std::cos(t)), m::Scale(up, std::sin(t)));
                        ref = refAlong(m::Add(start, m::Scale(off, part * radius)));
                    }
                    if (ref) {
                        found = part;
                        break;
                    }
                }
            }
            static std::uint32_t s_lastRef = 0;
            if (const std::uint32_t id = ref ? ref->GetFormID() : 0u; id != s_lastRef) {
                s_lastRef = id;
                if (s.logActivate && ref)
                    REX::INFO("hands: the other hand's own ray meets {:08X}{} ([Activate] sBothPromptsRings)", id,
                        found > 0 ? std::format(" by the ring {:.2f} of the width, {:.1f} units off the line", found, found * radius) : std::string(" on the line"));
            }
            static double s_ms = 0, s_worst = 0;
            static int s_calls = 0, s_rays = 0;
            static auto s_since = std::chrono::steady_clock::now();
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begun).count();
            s_ms += ms;
            s_worst = std::max(s_worst, ms);
            ++s_calls;
            s_rays += casts;
            if (const auto now = std::chrono::steady_clock::now(); now - s_since >= std::chrono::seconds(10)) {
                if (s.logActivate && s_calls)
                    REX::INFO("hands: the other hand's own ray: {} looks in 10 s, {} rays, {:.3f} ms each on average, the longest {:.3f} ms ([Activate] bBothPromptsOwnRay)",
                        s_calls, s_rays, s_ms / s_calls, s_worst);
                s_since = now;
                s_ms = s_worst = 0;
                s_calls = s_rays = 0;
            }
            return ref ? ref->GetHandle().get_handle() : 0u;
        }

        bool PickLine(const Frame& a_frame, int a_side, RE::NiPoint3& origin, m::Vec3& along)
        {
            const auto& s = GetSettings();
            if (!PickRay(a_frame, origin, along, false, a_side)) return false;
            // one eased line per hand, shared by the game's pick threads
            if (s.pickSmoothSeconds > 0) {
                auto& s_origin = g_eased.origin;
                auto& s_along = g_eased.along;
                auto& s_at = g_eased.at;
                const int k2 = a_side > -2 ? std::clamp(a_side, 0, 1) : std::clamp(CurrentPickSide(s), 0, 1);
                std::scoped_lock l(g_eased.mutex);
                const auto now = std::chrono::steady_clock::now();
                const float dt = std::chrono::duration<float>(now - s_at[k2]).count();
                s_at[k2] = now;
                auto& so = s_origin[k2];
                auto& sa = s_along[k2];
                // a jump eased would sweep the line across the cell, and the pick would meet things metres off
                const float jump = std::sqrt((origin.x - so.x) * (origin.x - so.x) + (origin.y - so.y) * (origin.y - so.y) + (origin.z - so.z) * (origin.z - so.z));
                if (dt > 0.5f || m::Length(sa) < 0.5f || (s.pickSmoothSnap > 0 && jump > s.pickSmoothSnap)) { so = origin; sa = along; }
                else {
                    const float k = 1.0f - std::exp(-dt / s.pickSmoothSeconds);
                    so = { so.x + (origin.x - so.x) * k, so.y + (origin.y - so.y) * k, so.z + (origin.z - so.z) * k };
                    const m::Vec3 mixed = m::Add(sa, m::Scale(m::Sub(along, sa), k));
                    const float len = m::Length(mixed);
                    if (len > 1e-4f) sa = m::Scale(mixed, 1.0f / len);
                }
                origin = so;
                along = sa;
            }
            return true;
        }

        void HookedPick(void* a_caster, void* a_what, const RE::NiPoint3* a_origin, const RE::NiPoint3* a_direction, std::int32_t a_layer)
        {
            const auto& s = GetSettings();
            if (g_pickLayer.exchange(a_layer) != a_layer) REX::INFO("hands: the game's pick goes with group word {}", a_layer);
            const Frame frame = GetLatestFrame();
            const int configured = ConfiguredPickSide(s);
            if (!s.pickEitherHand || configured < 0) {
                if (!PickAlong(a_caster, a_what, a_origin, a_direction, a_layer, frame, configured)) (*g_pickHook)(a_caster, a_what, a_origin, a_direction, a_layer);
                const std::uint32_t ref = PickHandle(a_caster);
                if (s.handHudTargetOnlyWhilePicked) g_pickMetRef = ref != 0;
                g_pickRef = ref;
                if (s.pickCardPrompt || s.pickCardBenches) GameMet(ref, configured);
                return;
            }
            // the pick casts at once (0x140994b80's query is on its stack), so each try's result is readable before the next
            const int first = configured, second = 1 - first;
            // the other hand's line first, so the game's pick, prompt and Activate end on sHand's
            if (s.pickBothPrompts) {
                const std::uint32_t other = s.pickBothOwnRay ? OwnRayRef(frame, second)
                                            : PickAlong(a_caster, a_what, a_origin, a_direction, a_layer, frame, second) ? PickHandle(a_caster) : 0u;
                if (static std::uint32_t s_said = ~0u; s.logActivate && other != s_said) {
                    s_said = other;
                    RE::ObjectRefHandle h;
                    std::memcpy(&h, &other, sizeof other);
                    const auto ref = h.get();
                    REX::INFO("hands: the {} hand's own line meets {:08X}, by {} ([Activate] bBothPrompts)", second == 1 ? "right" : "left", ref ? ref->GetFormID() : 0u,
                        s.pickBothOwnRay ? "NGVR's own ray (bBothPromptsOwnRay)" : "the game's pick");
                }
                g_otherRef = other;
                g_otherRefAt = NowMs();
            }
            bool cast = false;
            for (const int side : { first, second }) {
                if (!PickAlong(a_caster, a_what, a_origin, a_direction, a_layer, frame, side)) continue;
                cast = true;
                const std::uint32_t ref = PickHandle(a_caster);
                if (!ref) continue;
                if (s.pickCardPrompt || s.pickCardBenches) GameMet(ref, side);
                g_pickFound = true;
                g_pickMetRef = true;
                g_pickRef = ref;
                if (g_pickSide.exchange(side) != side && s.logActivate)
                    REX::INFO("hands: the pick's on the {} hand: it meets something to activate ([Activate] bEitherHand)", side == 1 ? "right" : "left");
                return;
            }
            if (!cast) (*g_pickHook)(a_caster, a_what, a_origin, a_direction, a_layer);
            const std::uint32_t ref = !cast ? PickHandle(a_caster) : 0u;
            if (s.pickCardPrompt || s.pickCardBenches) GameMet(ref, -1);
            g_pickFound = false;
            g_pickMetRef = s.handHudTargetOnlyWhilePicked && ref != 0;
            g_pickRef = ref;
            if (g_pickSide.exchange(-1) != -1 && s.logActivate) REX::INFO("hands: neither hand's line meets anything to activate ([Activate] bEitherHand)");
        }

        void GunFired(const RE::ProjectileLaunchData* a_data)
        {
            const auto& s = GetSettings();
            g_gunFired.fetch_add(1);
            float degrees = s.recoilReference;
            const char* from = "fRecoilReferenceDegrees";
            auto* instance = a_data->fromWeapon.instanceData ? static_cast<RE::TESObjectWEAP::InstanceData*>(a_data->fromWeapon.instanceData.get()) : nullptr;
            auto* const shooter = RE::PlayerCharacter::GetSingleton();
            if (!s.viewRecoil && s.viewRecoilEquipped) {
                float own = 0;
                if (shooter && EquippedKick(PlayersAimModel(shooter, a_data->equipIndex.index), own) && own > 0) { degrees = own; from = "the equipped copy"; }
            } else if (auto* aim = instance ? instance->aimModel : nullptr) {
                auto& data = aim->aimModelData;
                const auto known = g_viewKick.find(aim);
                const float own = (data.aimModelRecoilMaxDegPerShot + data.aimModelRecoilMinDegPerShot) * 0.5f;
                if (known != g_viewKick.end()) { degrees = known->second; from = "the aim model as loaded"; }
                else if (own > 0) { degrees = own; from = "a modded aim model"; }
                if (!s.viewRecoil) { data.aimModelRecoilMaxDegPerShot = 0; data.aimModelRecoilMinDegPerShot = 0; }
            }
            const float strength = s.recoilByWeapon && s.recoilReference > 0 ? std::clamp(degrees / s.recoilReference, 0.25f, 3.0f) : 1.0f;
            // the kick is scaled where it's drawn, so its ceiling and decay stay as they were
            float scale = 1.0f;
            if (s.recoilProfiles) {
                auto* const me = RE::PlayerCharacter::GetSingleton();
                std::string names;
                const recoil::Family family = FamilyOf(a_data, instance, names);
                const bool armor = me && RE::PowerArmor::ActorInPowerArmor(*me);
                const bool two = g_twoHandsOn.load();
                scale = recoil::ScaleFor(s.recoilProfile, family, two, armor);
                if (s.logShots) REX::INFO("hands: recoil profile: {} (WeaponType {}), {}{}, scale {:.2f}", recoil::Name(family), names, two ? "two hands" : "one hand", armor ? ", in power armour" : "", scale);
            }
            g_kickScale = scale;
            if (s.logShots) REX::INFO("hands: fired; the game's kick {:.2f} degrees, from {}, in the hand {:.2f}; the player's pitch {:.3f} heading {:.3f} degrees", degrees, from, strength,
                shooter ? shooter->data.angle.x * 57.29578f : 0.0f, shooter ? shooter->data.angle.z * 57.29578f : 0.0f);
            float expected = g_kickToAdd.load();
            while (!g_kickToAdd.compare_exchange_weak(expected, expected + strength)) {}
        }

        struct MuzzleLine
        {
            m::Vec3          from, along, rootAt;
            Xform            gunFrame;
            RE::NiAVObject*  muzzle = nullptr;
        };
        bool LineFromMuzzle(RE::PlayerCharacter* a_player, MuzzleLine& a_line, const char*& a_why)
        {
            const auto& s = GetSettings();
            auto* fp = a_player->firstPerson3D.get();
            auto* tree = fp ? RE::BSUtilities::GetFlattenedBoneTree(fp) : nullptr;
            auto* cam = RE::PlayerCamera::GetSingleton();
            auto* root = cam ? cam->cameraRoot.get() : nullptr;
            if (!tree || !root || !cam->currentState || cam->currentState->id.get() != RE::CameraState::kFirstPerson) { a_why = "the game's: not the first person's camera"; return false; }
            const int weaponBone = FindBone(tree, "Weapon");   // shots come on the game thread, which must not rebuild the render thread's bone table
            auto* muzzle = FireNode(tree, weaponBone);
            auto* weapon = weaponBone >= 0 ? tree->bone[weaponBone].node.get() : nullptr;
            const Frame frame = GetLatestFrame();
            const int gunSide = s.gunHand, offSide = 1 - gunSide;
            const auto& hand = frame.hand[gunSide];
            if (!muzzle || !weapon || !hand.tracked || !frame.head.valid) { a_why = "the game's: no muzzle, gun node or tracked hand"; return false; }

            const Xform controller = ControllerNow(hand, frame.head, { 0, 0, 0 }, PlayYaw(), PlayHeading());
            Grip held;
            TwoHand two;
            Carry carry;
            m::Vec3 push;
            Xform bipod;
            m::Vec3 wrist;
            { std::scoped_lock l(g_gripMutex); held = g_heldGrip; two = g_twoHand; carry = g_carry; push = g_gunPush; bipod = g_bipodDelta; wrist = g_gunWrist; }
            Xform at = GunOn(controller, gunSide, held, wrist);
            if (frame.hand[offSide].tracked) {
                const Xform offController = ControllerNow(frame.hand[offSide], frame.head, { 0, 0, 0 }, PlayYaw(), PlayHeading());
                at = CarriedGun(HeldByTwo(at, two, PalmOn(offController, offSide), TwoHandPivot(gunSide, wrist)), offController, carry);
            }
            at = Compose(at, bipod);
            at.t = m::Add(at.t, push);
            a_line.gunFrame = at;
            Xform chain;
            for (RE::NiAVObject* n = muzzle; n && n != weapon; n = n->parent) chain = Compose(ToXform(n->local), chain);
            at = Compose(at, chain);
            a_line.rootAt = { root->world.translate.x, root->world.translate.y, root->world.translate.z };
            a_line.from = m::Add(a_line.rootAt, at.t);
            // as the laser has it: without this the M82a3's shots went straight up
            a_line.along = ShotAlong(at, a_line.gunFrame);
            a_line.muzzle = muzzle;
            return true;
        }

        bool HookedPrepareLaunch(RE::ProjectileLaunchData* a_data)
        {
            const auto& s = GetSettings();
            auto* player = RE::PlayerCharacter::GetSingleton();
            const bool ok = (*g_prepareHook)(a_data);
            if (ok && a_data && player && a_data->shooter == player && throwing::TakeLaunch(a_data)) return ok;
            // the spread is added after this, at the launch
            if (ok && a_data && player && a_data->shooter == player && (s.spreadScale != 1.0f || s.spreadAtSights || !g_cones.empty())) ScaleSpread(player, a_data);
            static int s_calls = 0;
            if (s.logShots || s_calls < 5) REX::INFO("hands: prepare launch {}: result {}, shooter {} player {}, active {}", s_calls, ok, a_data ? static_cast<const void*>(a_data->shooter) : nullptr, static_cast<const void*>(player), g_active.load());
            ++s_calls;
            if (ok && a_data && a_data->shooter == player) GunFired(a_data);
            const auto gameAims = [&](const char* a_why) {
                if (s.logAim && ok && a_data && a_data->shooter == player) {
                    const m::Vec3 origin{ a_data->origin.x, a_data->origin.y, a_data->origin.z };
                    aimlog::Fired(PlayersAimModel(player, a_data->equipIndex.index), origin, aim::WayOf(a_data->zAngle, a_data->xAngle), nullptr, nullptr, a_why);
                }
                return ok;
            };
            if (!ok || !a_data || a_data->shooter != player) return ok;
            if (!s.aimFromMuzzle) return gameAims("the game's: [Hands] bAimFromMuzzle off");
            if (!g_active) return gameAims("the game's: the hands not on");
            // in VATS the game aims for itself (0x140e42fc4 in 1.11.240)
            MuzzleLine line;
            const char* why = "";
            if (!LineFromMuzzle(player, line, why)) return gameAims(why);
            const Xform& gunFrame = line.gunFrame;
            const m::Vec3& rootAt = line.rootAt;
            const m::Vec3& from = line.from;
            const m::Vec3& along = line.along;
            auto* const muzzle = line.muzzle;
            if (s.logAim) {
                m::Vec3 eyeOnGun;
                if (scope::EyepieceOnGun(eyeOnGun)) {
                    const m::Vec3 eye = m::Add(rootAt, Apply(gunFrame, eyeOnGun));
                    const m::Vec3 eyeWay = m::Column(gunFrame.r, 1);
                    aimlog::Fired(PlayersAimModel(player, a_data->equipIndex.index), from, along, &eye, &eyeWay, "NGVR's, from the muzzle");
                } else {
                    aimlog::Fired(PlayersAimModel(player, a_data->equipIndex.index), from, along, nullptr, nullptr, "NGVR's, from the muzzle");
                }
            }
            const auto angles = AnglesFor(along);
            if (s.logShots) {
                const auto& w = muzzle->world;
                const m::Vec3 drawn{ w.translate.x + player->data.location.x, w.translate.y + player->data.location.y, w.translate.z + player->data.location.z };
                const m::Vec3 drawnAlong{ w.rotate.entry[1].x, w.rotate.entry[1].y, w.rotate.entry[1].z };
                const auto da = AnglesFor(drawnAlong);
                REX::INFO("hands: shot {}: drawn muzzle ({:.1f} {:.1f} {:.1f}) heading {:.1f} pitch {:.1f}", g_shots.load(), drawn.x, drawn.y, drawn.z, m::Deg(da.z), m::Deg(da.x));
            }
            if (s.logShots || g_shots < 3) {
                REX::INFO("hands: shot {}: game's origin ({:.1f} {:.1f} {:.1f}) heading {:.1f} pitch {:.1f}; from the muzzle ({:.1f} {:.1f} {:.1f}) heading {:.1f} pitch {:.1f}", g_shots.load(),
                    a_data->origin.x, a_data->origin.y, a_data->origin.z, m::Deg(a_data->zAngle), m::Deg(a_data->xAngle), from.x, from.y, from.z, m::Deg(angles.z), m::Deg(angles.x));
            }
            ++g_shots;
            a_data->origin = { from.x, from.y, from.z };
            a_data->zAngle = angles.z;
            a_data->xAngle = angles.x;
            return ok;
        }

        // the flame update (id 2236729, 0x140e2fd30) re-prepares its launch each frame at +0x240 (id 2236960), aimed as the game aims
        REL::THook<bool(RE::ProjectileLaunchData*)>* g_flameLaunchHook = nullptr;
        bool HookedFlameLaunch(RE::ProjectileLaunchData* a_data)
        {
            const bool ok = (*g_flameLaunchHook)(a_data);
            const auto& s = GetSettings();
            auto* const player = RE::PlayerCharacter::GetSingleton();
            if (!ok || !a_data || !player || a_data->shooter != player || !s.aimFlames || !s.aimFromMuzzle || !g_active) return ok;
            MuzzleLine line;
            const char* why = "";
            if (!LineFromMuzzle(player, line, why)) return ok;
            const auto angles = AnglesFor(line.along);
            if (s.logShots) {
                static int s_said = 0;
                if (s_said < 12) {
                    ++s_said;
                    REX::INFO("hands: a flame's own aim: the game's origin ({:.1f} {:.1f} {:.1f}) heading {:.1f} pitch {:.1f}; from the muzzle ({:.1f} {:.1f} {:.1f}) heading {:.1f} pitch {:.1f} ([Hands] bAimFlames){}",
                        a_data->origin.x, a_data->origin.y, a_data->origin.z, m::Deg(a_data->zAngle), m::Deg(a_data->xAngle), line.from.x, line.from.y, line.from.z, m::Deg(angles.z),
                        m::Deg(angles.x), s_said == 12 ? " (said 12 times, no more)" : "");
                }
            }
            a_data->origin = { line.from.x, line.from.y, line.from.z };
            a_data->zAngle = angles.z;
            a_data->xAngle = angles.x;
            return ok;
        }
    }

    bool Adjusting() { return g_blockPad; }
    std::uint32_t ShotsFired() { return g_gunFired.load(); }
    void AskToAdjust() { g_adjustAsked = true; }

    namespace
    {
        // restored around the game's prefs write so NGVR's in-memory values never reach Fallout4Prefs.ini; the value is Setting +0x08, 8 bytes
        struct Kept
        {
            RE::Setting*  setting;
            std::uint64_t before;
        };
        std::mutex                 g_keptMutex;
        std::vector<Kept>          g_kept;
        REL::THookVFT<bool(void*)>* g_writePrefsHook = nullptr;
        std::uint64_t& Raw(RE::Setting* a_setting) { return *reinterpret_cast<std::uint64_t*>(reinterpret_cast<std::byte*>(a_setting) + 0x08); }
        bool HookedWritePrefs(void* a_self)
        {
            std::scoped_lock l(g_keptMutex);
            std::vector<std::uint64_t> ours;
            ours.reserve(g_kept.size());
            for (const auto& k : g_kept) {
                ours.push_back(Raw(k.setting));
                Raw(k.setting) = k.before;
            }
            const bool result = (*g_writePrefsHook)(a_self);
            for (std::size_t i = 0; i < g_kept.size(); ++i) Raw(g_kept[i].setting) = ours[i];
            REX::INFO("camera: the game wrote its prefs, with {} settings back as they were before NGVR changed them", g_kept.size());
            return result;
        }
    }

    // slot 8 of SettingCollection is WriteSettings; in at plugin load, as the game can write prefs before GameDataReady
    void InstallPrefsGuard()
    {
        static REL::THookVFT<bool(void*)> hook{ "INIPrefSettingCollection::WriteSettings", REL::Offset{ RE::VTABLE::INIPrefSettingCollection[0].offset() }, 8, &HookedWritePrefs };
        if (g_writePrefsHook) return;
        g_writePrefsHook = &hook;
        hook.Init();
        REX::INFO("camera: prefs write hook {}", hook.Enable() ? "installed" : "FAILED");
    }

    std::string FormKey(const RE::TESForm* a_form)
    {
        auto* const file = a_form ? a_form->GetFile(0) : nullptr;
        if (!file) return {};
        const std::uint32_t id = a_form->GetFormID();
        return WeaponKey(file->GetFilename(), file->IsLight() ? (id & 0xFFF) : (id & 0xFFFFFF));
    }

    void KeepOutOfPrefs(RE::Setting* a_setting)
    {
        if (!a_setting) return;
        std::scoped_lock l(g_keptMutex);
        for (const auto& k : g_kept) if (k.setting == a_setting) return;   // the first change keeps what it was
        g_kept.push_back({ a_setting, Raw(a_setting) });
    }

    void OnGameData()
    {
        // form IDs from ROCK's table (WeaponCollisionInternal.h), a second source checked against the editor IDs
        {
            static constexpr std::pair<RE::TESFormID, const char*> kTypes[]{ { 0x0004A0A0, "WeaponTypePistol" }, { 0x0004A0A1, "WeaponTypeRifle" },
                { 0x00226454, "WeaponTypeShotgun" }, { 0x0004A0A3, "WeaponTypeHeavyGun" }, { 0x00092A84, "WeaponTypeLaser" },
                { 0x00226452, "WeaponTypeLaserMusket" }, { 0x0022575E, "WeaponTypeGatlingLaser" } };
            int agree = 0;
            for (const auto& [id, name] : kTypes) {
                auto* const keyword = RE::TESForm::GetFormByID<RE::BGSKeyword>(id);
                const char* const has = keyword ? keyword->formEditorID.c_str() : "nothing";
                if (keyword && std::string_view(has) == name) ++agree;
                else REX::WARN("hands: recoil keyword {:08X} is {}, not {}", id, has ? has : "unnamed", name);
            }
            REX::INFO("hands: recoil's WeaponType keywords: {} of {} have the editor IDs ROCK's form IDs give", agree, std::size(kTypes));
        }
        if (const float near3 = GetSettings().nearUnits; near3 > 0) {
            if (auto* setting = RE::GetINISetting("fNearDistance:Display")) {
                REX::INFO("camera: the near plane from {} to {} units", setting->GetFloat(), near3);
                KeepOutOfPrefs(setting);
                setting->SetFloat(near3);
            } else REX::WARN("camera: fNearDistance:Display not found");
        }
        const auto turnOff = [](const char* a_name) {
            if (auto* setting = RE::GetINISetting(a_name)) {
                REX::INFO("camera: {} was {}, now off", a_name, setting->GetBinary());
                KeepOutOfPrefs(setting);
                setting->SetBinary(false);
            } else REX::WARN("camera: {} not found", a_name);
        };
        if (!GetSettings().depthOfField) turnOff("bDoDepthOfField:ImageSpace");
        if (!GetSettings().motionBlur) turnOff("bMBEnable:ImageSpace");
        if (!GetSettings().radialBlur) turnOff("bDoRadialBlur:Imagespace");
        if (!GetSettings().godRays) turnOff("bVolumetricLightingEnable:Display");
        if (REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 }) {
            if (!GetSettings().zPrePass) turnOff("bZPrePass:Display");   // the G-buffer writes depth instead (Stereo.cpp)
            // filled from bScreenSpaceReflections:LightingShader at startup, already past; ToggleScreenSpaceReflections (0x1405e6a00) flips it and the SAO effect
            static REL::Relocation<bool*> reflections{ REL::Offset{ 0x3e5dfc1 } };
            if (!GetSettings().screenSpaceReflections && *reflections) {
                *reflections = false;
                if (auto* manager = RE::ImageSpaceManager::GetSingleton()) {
                    if (auto* sao = static_cast<RE::ImageSpaceEffectScalableAmbientObscuranceCS*>(manager->GetEffect(RE::ImageSpaceManager::ImageSpaceEffectEnum::EFFECT_SAO_CS))) {
                        sao->saoEnabled = false;
                        sao->isActive = sao->saoToggleState;
                    }
                }
                REX::INFO("camera: screen-space reflections off");
            }
            // with AO and SSR both off the game's rain turns wet surfaces white, flat too; WetAo.cpp supplies an AO picture
            if (!GetSettings().ambientOcclusion && GetSettings().aoForRain && !GetSettings().screenSpaceReflections) wetao::Watch();
            if (!GetSettings().ambientOcclusion) {
                if (auto* manager = RE::ImageSpaceManager::GetSingleton()) {
                    if (auto* sao = static_cast<RE::ImageSpaceEffectScalableAmbientObscuranceCS*>(manager->GetEffect(RE::ImageSpaceManager::ImageSpaceEffectEnum::EFFECT_SAO_CS))) {
                        sao->saoToggleState = false;
                        sao->isActive = false;
                    }
                }
                REX::INFO("camera: ambient occlusion off");
            }
        }
        LoadGrips();
        const auto& s = GetSettings();
        auto* handler = RE::TESDataHandler::GetSingleton();
        if (!handler || s.viewRecoil) return;
        if (s.viewRecoilEquipped) { REX::INFO("hands: the game's kick to the view comes off each equipped gun's copy as it fires ([Hands] bViewRecoilEquipped)"); return; }
        auto& forms = handler->GetFormArray<RE::BGSAimModel>();
        for (auto* aim : forms) {
            if (!aim) continue;
            auto& data = aim->aimModelData;
            g_viewKick[aim] = (data.aimModelRecoilMaxDegPerShot + data.aimModelRecoilMinDegPerShot) * 0.5f;
            data.aimModelRecoilMaxDegPerShot = 0;
            data.aimModelRecoilMinDegPerShot = 0;
        }
        REX::INFO("hands: the game's kick to the view is off, on {} aim models", g_viewKick.size());
    }

    void InstallHooks()
    {
        if (!GetSettings().handsEnabled) return;
        if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) {
            REX::WARN("hands: the launch call site is only known for 1.11.240; shots leave from the camera");
            return;
        }
        // id 2198960 +0x285, the call at 0x140479c35 to 0x140e42ea0, prepares the launch data Fire takes its cone's angles from
        static REL::THook<bool(RE::ProjectileLaunchData*)> hook{ "TESObjectWEAP::Fire prepare launch", REL::ID{ 2198960 }, 0x285, &HookedPrepareLaunch };
        if (GetSettings().pickHand != "head") {
            const auto site = REL::Relocation<std::uintptr_t>{ REL::ID{ 2233116 } }.address() + 0x12d;
            const auto target = REL::Relocation<std::uintptr_t>{ REL::ID{ 2219554 } }.address();
            if (!callsite::Is(site, target)) {
                REX::WARN("hands: the pick's call isn't where expected ({:#x} calls {:#x}, not {:#x}); the game keeps its own", site, callsite::Target(site), target);
            } else {
                static REL::THook<PickFn> pick{ "the view caster's pick", REL::ID{ 2233116 }, 0x12d, &HookedPick };
                g_pickHook = &pick;
                pick.Init();
                REX::INFO("hands: the pick follows the {} hand: {}", GetSettings().pickHand, pick.Enable() ? "installed" : "FAILED");
            }
        }
        // id 2236960 is the launch preparation; shots, the kick and [Throw] all go through it
        if (!callsite::CallsTo(2198960, 0x285, 2236960)) {
            REX::WARN("hands: the fire's launch preparation isn't where expected; shots leave as the game has them, with no kick in the hand");
        } else {
            g_prepareHook = &hook;
            hook.Init();
            REX::INFO("hands: launch hook {}", hook.Enable() ? "installed" : "FAILED");
        }
        if (GetSettings().placeBeams) {
            static REL::THookVFT<void(RE::BeamProjectile*, float)> beam{ "BeamProjectile::UpdateImpl", REL::Offset{ RE::VTABLE::BeamProjectile[0].offset() }, 0xCF, &HookedBeamUpdate };
            g_beamHook = &beam;
            beam.Init();
            REX::INFO("hands: beams onto the drawn muzzle (bPlaceBeams): {}", beam.Enable() ? "installed" : "FAILED");
        }
        if ((GetSettings().placeFlames || !GetSettings().cullNodes.empty()) && REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 }) {
            static REL::THookVFT<void(RE::FlameProjectile*, float)> flame{ "FlameProjectile::UpdateImpl", REL::Offset{ RE::VTABLE::FlameProjectile[0].offset() }, 0xCF, &HookedFlameUpdate };
            g_flameHook = &flame;
            flame.Init();
            REX::INFO("hands: flames{} (bPlaceFlames, sCullNodes): {}", GetSettings().placeFlames ? " moved with the gun" : " seen", flame.Enable() ? "installed" : "FAILED");
        }
        if (GetSettings().aimFlames && GetSettings().aimFromMuzzle) {
            if (!callsite::CallsTo(2236729, 0x240, 2236960)) {
                REX::WARN("hands: a flame's update doesn't prepare its launch where expected; flames aim as the game has them ([Hands] bAimFlames)");
            } else {
                static REL::THook<bool(RE::ProjectileLaunchData*)> flameLaunch{ "FlameProjectile::UpdateImpl prepare launch", REL::ID{ 2236729 }, 0x240, &HookedFlameLaunch };
                g_flameLaunchHook = &flameLaunch;
                flameLaunch.Init();
                REX::INFO("hands: flames aimed from the drawn muzzle (bAimFlames): {}", flameLaunch.Enable() ? "installed" : "FAILED");
            }
        }
    }

    void SteadyHands(Frame& a_frame)
    {
        const auto& s = GetSettings();
        static arm::Damped s_damped[2];
        static auto s_last = std::chrono::steady_clock::now();
        const auto now = std::chrono::steady_clock::now();
        const float dt = std::chrono::duration<float>(now - s_last).count();
        s_last = now;
        // no damping through a scope, so the sight goes where the hand puts it (FRIK's default)
        static const RE::BSFixedString& s_scope = Forever<RE::BSFixedString>("ScopeMenu");
        auto* const ui = RE::UI::GetSingleton();
        const bool scoped = s.handDamping && ui && menus::IsOpen(ui, s_scope);
        const int gunSide = s.gunHand;
        const Pose raw = a_frame.hand[gunSide].pose;
        for (int i = 0; i < 2; ++i) {
            auto& hand = a_frame.hand[i];
            auto& damped = s_damped[i];
            std::memcpy(hand.rawPos, hand.pose.pos, sizeof hand.rawPos);   // [Grab] bFlickUndamped reads it
            if (!s.handDamping || scoped || !hand.tracked || !hand.pose.valid) {
                damped.seeded = false;
                continue;
            }
            m::Mat3 rot;
            std::memcpy(rot.m, hand.pose.rot, sizeof rot.m);
            arm::Damp(damped, { hand.pose.pos[0], hand.pose.pos[1], hand.pose.pos[2] }, rot, s.handDampingRotation, s.handDampingTranslation, dt);
            for (int c = 0; c < 3; ++c) hand.pose.pos[c] = (&damped.at.x)[c];
            std::memcpy(hand.pose.rot, damped.rot.m, sizeof hand.pose.rot);
        }
        if (s.logHandDamping) {
            static float s_was[3]{};
            static int s_left = 0;
            const float jump = std::sqrt((raw.pos[0] - s_was[0]) * (raw.pos[0] - s_was[0]) + (raw.pos[1] - s_was[1]) * (raw.pos[1] - s_was[1]) + (raw.pos[2] - s_was[2]) * (raw.pos[2] - s_was[2]));
            std::memcpy(s_was, raw.pos, sizeof s_was);
            if (jump > 0.05f && a_frame.hand[gunSide].tracked) { s_left = 45; g_dampLogStart = 45; }
            if (s_left > 0) {
                --s_left;
                const auto& out = a_frame.hand[gunSide].pose;
                REX::INFO("hands: damping: dt {:.4f}, the right controller ({:.4f} {:.4f} {:.4f}) x ({:.4f} {:.4f} {:.4f}), steadied ({:.4f} {:.4f} {:.4f}) x ({:.4f} {:.4f} {:.4f}){}",
                    dt, raw.pos[0], raw.pos[1], raw.pos[2], raw.rot[0][0], raw.rot[1][0], raw.rot[2][0], out.pos[0], out.pos[1], out.pos[2], out.rot[0][0], out.rot[1][0], out.rot[2][0],
                    scoped ? ", scoped" : "");
            }
        }
    }

    namespace
    {
        void FindShapes(RE::NiAVObject* a_node, const std::vector<std::string>& a_words, int a_depth, std::vector<RE::NiAVObject*>& a_out)
        {
            auto* node = a_node ? a_node->IsNode() : nullptr;
            if (!node || a_depth > 64) return;
            for (auto& child : node->children) {
                if (!child) continue;
                if (child->IsGeometry()) { if (body::NameHasAny(child->name.c_str(), a_words)) a_out.push_back(child.get()); continue; }
                if (_stricmp(child->name.c_str(), "Weapon") == 0) continue;
                FindShapes(child.get(), a_words, a_depth + 1, a_out);
            }
        }

        // held by reference: out of the armor the pieces leave the player's trees; reshown a second against stale flag writes
        struct TwoHandHide
        {
            std::vector<RE::NiPointer<RE::NiAVObject>> ours;
            int  reshown = 0;
            int  reshownLogs = 0;
            std::chrono::steady_clock::time_point reshownSaid{};
            bool hidden = false;
            std::chrono::steady_clock::time_point next{}, settleUntil{};
        };
        // called for [Body]'s third-person root too: its forearm plates stayed in view with the first person's hidden
        void ArmorArmsForTwoHands(TwoHandHide& a_state, RE::NiAVObject* a_root, bool a_hide, std::string_view a_whose)
        {
            const auto& words = GetSettings().handsArmorTwoHandHide;
            if (words.empty()) return;
            const auto now = std::chrono::steady_clock::now();
            if (a_hide != a_state.hidden) {
                a_state.hidden = a_hide;
                a_state.next = {};
                if (!a_hide) a_state.settleUntil = now + std::chrono::seconds(1);
            }
            if (!a_hide && a_state.ours.empty()) return;
            if (now < a_state.next) return;
            a_state.next = now + std::chrono::milliseconds(100);
            std::string named;
            if (a_hide) {
                if (!a_root) return;
                std::vector<RE::NiAVObject*> found;
                FindShapes(a_root, words, 1, found);
                for (auto* object : found) {
                    const bool ours = std::ranges::any_of(a_state.ours, [&](const auto& a_p) { return a_p.get() == object; });
                    if (!ours && object->GetAppCulled()) continue;
                    if (!ours) { a_state.ours.emplace_back(object); named += std::format(" '{}'", object->name.c_str()); }
                    else if (!object->GetAppCulled()) ++a_state.reshown;
                    if (!object->GetAppCulled()) object->SetAppCulled(true);
                }
                if (a_state.reshown > 0 && a_state.reshownLogs < 20 && now - a_state.reshownSaid > std::chrono::seconds(1)) {
                    ++a_state.reshownLogs;
                    a_state.reshownSaid = now;
                    REX::INFO("hands: in power armor, two hands on the gun: the {}'s pieces found shown again {} times; hidden again", a_whose, a_state.reshown);
                    a_state.reshown = 0;
                }
            } else {
                for (const auto& object : a_state.ours) {
                    if (!object || !object->GetAppCulled()) continue;
                    object->SetAppCulled(false);
                    named += std::format(" '{}'", object->name.c_str());
                }
            }
            if (!named.empty()) REX::INFO("hands: in power armor, two hands on the gun or a reload in hand: the {}'s {} ([Hands] sPowerArmorTwoHandHide):{}", a_whose, a_hide ? "hidden" : "shown again", named);
            if (!a_hide && now >= a_state.settleUntil) a_state.ours.clear();
        }

        template <class F>
        void EachDrawnMesh(RE::NiAVObject* a_root, F&& a_each, int a_depth = 0)
        {
            if (!a_root || a_depth > 16 || a_root->GetAppCulled()) return;
            if (auto* const node = a_root->IsNode()) {
                for (auto& child : node->children) EachDrawnMesh(child.get(), a_each, a_depth + 1);
                return;
            }
            auto* const shape = a_root->IsTriShape();
            if (!shape || shape->skinInstance || netimmerse_cast<RE::BSEffectShaderProperty*>(shape->properties[1].get())) return;
            const auto* const rd = static_cast<const RE::BSGraphics::TriShape*>(shape->rendererData);
            const auto* const vb = rd ? rd->vertexBuffer : nullptr;
            const auto layout = shape::LayoutOf(shape->vertexDesc.desc);
            if (!vb || !vb->data || vb->invalidCpuData || !layout.valid || static_cast<std::size_t>(shape->numVertices) * layout.stride > vb->dataSize) return;
            a_each(shape, *rd);
        }
        std::uint32_t DrawnPoints(RE::NiAVObject* a_root)
        {
            std::uint32_t points = 0;
            EachDrawnMesh(a_root, [&](RE::BSTriShape* a_shape, const RE::BSGraphics::TriShape&) { points += a_shape->numVertices; });
            return points;
        }
    }

    void Update(const Frame& a_frame)
    {
        g_active = false;
        g_exit = "returned early";
        g_targets = {};
        // any early return draws no sight or markers, else out of first person a beam hangs where it was
        struct Unpublished
        {
            bool done = false;
            bool scoped = false;   // scope::Update ran: else [Scope] bGameReticle's menu is told no scope is drawn, so it closes in time
            ~Unpublished()
            {
                if (!scoped) gamereticle::Want(-1);
                if (done) return;
                sight::Set(false, {}, {}, false);
                const bool none[2]{ false, false };
                const m::Vec3 nowhere[2]{};
                sight::SetMarks(none, nowhere);
                sight::SetSlotRings(nullptr, 0);
            }
        } unpublished;
        if (g_gameLoading) { g_exit = "not placed: loading"; return; }
        const auto& s = GetSettings();
        if (!s.handsEnabled || !a_frame.head.valid) { g_exit = "not placed: off, or no head pose"; return; }
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* cam = RE::PlayerCamera::GetSingleton();
        auto* root = cam ? cam->cameraRoot.get() : nullptr;
        if (s.logShots && player) {
            static int s_gun = -1, s_weapon = -1;
            const int gun = static_cast<int>(player->gunState), weapon = static_cast<int>(player->weaponState);
            if (gun != s_gun || weapon != s_weapon) { REX::INFO("hands: gun state {}, weapon state {}", gun, weapon); s_gun = gun; s_weapon = weapon; }
        }
        if (!player || !root || !cam->currentState || cam->currentState->id.get() != RE::CameraState::kFirstPerson) { g_exit = "not placed: the camera isn't first person"; return; }
        auto* fp = player->firstPerson3D.get();
        auto* tree = fp ? RE::BSUtilities::GetFlattenedBoneTree(fp) : nullptr;
        if (!tree) { g_exit = "not placed: no first-person skeleton"; return; }
        auto& bones = BonesOf(tree);
        if (bones.camera < 0) { g_exit = "not placed: no camera bone"; return; }
        // read here, before anything below moves the weapon's node
        const bool haveGameWeapon = bones.weapon >= 0 && tree->bone[bones.weapon].node;
        const Xform gameWeapon = haveGameWeapon ? ToXform(tree->bone[bones.weapon].node->world) : Xform{};

        // left-handed, the weapon's local may still be what NGVR wrote last frame, not the animation's
        if (bones.weapon >= 0) {
            const Xform now = LocalOf(tree, bones.weapon);
            const auto apart = [](const Xform& a, const Xform& b) {
                float d = m::Length(m::Sub(a.t, b.t));
                for (int c = 0; c < 3; ++c) d = std::max(d, m::Length(m::Sub(m::Column(a.r, c), m::Column(b.r, c))));
                return d;
            };
            // reset per model: a weapon held beyond fGunHoldMostUnits would keep another weapon's near hold for good
            auto* const node = tree->bone[bones.weapon].node.get();
            RE::NiAVObject* const inHand = node && !node->children.empty() ? node->children[0].get() : nullptr;
            static RE::NiPointer<RE::NiAVObject>& s_keptFor = Forever<RE::NiPointer<RE::NiAVObject>>();   // held, so a new model can't come at its address unseen
            if (inHand != s_keptFor.get()) { s_keptFor = inHand; g_keptHold = {}; }
            // while kept for a shot, read every frame: the animation may return to the very hold written
            if (!g_wroteWeapon || g_wroteForShot || apart(now, g_weaponWrote) > 1e-4f) {
                static auto s_lastHold = std::chrono::steady_clock::now();
                const auto nowHold = std::chrono::steady_clock::now();
                const float holdDt = std::min(std::chrono::duration<float>(nowHold - s_lastHold).count(), 0.1f);   // a pause isn't time going over
                s_lastHold = nowHold;
                const bool keep = s.reloadHammerHoldStill && reload::SinceHammerFell() < s.reloadHammerHoldStillSeconds;
                static bool s_keptSaid = false;
                if (keep != s_keptSaid && s.reloadLog) {
                    REX::INFO("hands: the gun's hold {}, {:.2f} units from the animation's", keep ? "kept as before the shot" : "going back over to the animation's",
                        m::Length(m::Sub(g_keptHold.hold.t, now.t)));
                    s_keptSaid = keep;
                }
                g_animWeapon = NearHold(now, g_keptHold, s.gunHoldMost, s.gunHoldEaseSeconds, holdDt, keep);
                if (inHand && inHand == g_gunHandPlaceFor) {
                    Xform back;
                    back.t = m::Scale(g_gunHandPlaceInHold, -1.0f);
                    g_animWeapon = Compose(g_animWeapon, back);
                }
                if (keep) g_holdForShot = true;
                else if (g_keptHold.over >= 1 || (s.gunHoldMost > 0 && m::Length(now.t) > s.gunHoldMost)) g_holdForShot = false;
                g_holdLive = m::Length(now.t);
                g_animLive = now;
                g_holdUsed = m::Length(g_animWeapon.t);
            }
        }

        // the game's left-hand hold, read before the skeleton is laid under the head
        g_support = {};
        if (bones.weapon >= 0 && bones.arm[0].hand >= 0) {
            const int weaponParent = tree->bone[bones.weapon].parent;
            const Xform weaponModel = g_wroteWeapon && weaponParent >= 0 ? Compose(ModelOf(tree, weaponParent), g_animWeapon) : ModelOf(tree, bones.weapon);
            const Xform leftModel = ModelOf(tree, bones.arm[0].hand);
            if (weaponModel.s > 1e-4f) {
                g_support.inWeapon = Compose(Inverse(weaponModel), leftModel);
                g_support.ok = std::isfinite(g_support.inWeapon.t.x) && std::isfinite(g_support.inWeapon.t.y) && std::isfinite(g_support.inWeapon.t.z);
            }
            for (int f = 0; f < 5; ++f)
                for (int j = 0; j < 3; ++j)
                    if (const int bone = bones.finger[0][f][j]; bone >= 0) { g_support.finger[f][j] = LocalOf(tree, bone).r; g_support.fingerOk[f][j] = true; }
        }
        if (s.leftHanded && (s.mirrorByShape || s.mirrorGunFingers) && s.fingers) {
            for (int f = 0; f < 5; ++f)
                for (int j = 0; j < 3; ++j) {
                    const int bone = bones.finger[1][f][j];
                    if (bone < 0) continue;
                    const m::Mat3 now = LocalOf(tree, bone).r;
                    float apart = 0;
                    for (int c = 0; c < 3; ++c) apart = std::max(apart, m::Length(m::Sub(m::Column(now, c), m::Column(g_animFingers.wrote[f][j], c))));
                    if (g_animFingers.posed && apart < 1e-4f) continue;
                    g_animFingers.turn[f][j] = now;
                    g_animFingers.have = true;
                }
        }
        if (s.logGrip) {
            static int s_said = 0;
            if (++s_said % 120 == 0 && g_support.ok) {
                const auto apart = [](const Xform& a, const Xform& b) {
                    float d = m::Length(m::Sub(a.t, b.t));
                    for (int c = 0; c < 3; ++c) d = std::max(d, m::Length(m::Sub(m::Column(a.r, c), m::Column(b.r, c))));
                    return d;
                };
                const int index = bones.finger[0][1][0];
                const float handApart = g_leftWrote ? apart(LocalOf(tree, bones.arm[0].hand), g_leftHandWrote) : -1;
                const float fingerApart = g_leftWrote && index >= 0 ? apart(LocalOf(tree, index), g_leftFingerWrote) : -1;
                const auto& w = g_support.inWeapon;
                REX::INFO("hands: the animation's left hand against the weapon ({:.2f} {:.2f} {:.2f}), its x ({:.2f} {:.2f} {:.2f}); the hand {:.4f} and index {:.4f} from what was last written here",
                    w.t.x, w.t.y, w.t.z, w.r.m[0][0], w.r.m[1][0], w.r.m[2][0], handApart, fingerApart);
            }
        }

        const m::Vec3 headAt{ root->world.translate.x - player->data.location.x, root->world.translate.y - player->data.location.y, root->world.translate.z - player->data.location.z };
        const float yaw = PlayYaw(), heading = PlayHeading();

        const m::Mat3 body = m::RotZ(-heading);
        Xform skeleton;
        skeleton.r = body;
        skeleton.t = m::Sub(headAt, m::Mul(body, LocalOf(tree, bones.camera).t));
        Xform local = skeleton;
        if (fp->parent) local = Compose(Inverse(ToXform(fp->parent->world)), skeleton);
        FromXform(local, fp->local);
        const bool fold = s.bodyEnabled && s.bodyArms && s.bodyFoldFirstPersonArm && (s.bodyPowerArmor || !RE::PowerArmor::PlayerInPowerArmor());
        g_armBody = body;
        g_armFold = fold;
        for (const auto& arm : bones.arm) UnfoldArm(tree, arm);
        RE::NiUpdateData data;
        fp->UpdateDownwardPass(data, 0);

        auto* muzzle = FireNode(tree, bones.weapon);
        // something swung stays in the hand: laid along a barrel's line it would bend the wrist a quarter turn
        auto* weaponNode = bones.weapon >= 0 ? tree->bone[bones.weapon].node.get() : nullptr;
        const bool drawn = player->GetWeaponMagicDrawn();
        const bool gun = muzzle && drawn;
        g_gunDrawn = gun;
        if (s.logShots) {
            static RE::NiAVObject* s_loggedChild = nullptr;
            RE::NiAVObject* child = drawn && weaponNode && !weaponNode->children.empty() ? weaponNode->children[0].get() : nullptr;
            if (child != s_loggedChild) {
                s_loggedChild = child;
                if (child) {
                    const auto w = LocalOf(tree, bones.weapon);
                    REX::INFO("hands: in the hand: '{}', its node's local ({:.2f} {:.2f} {:.2f}); {}", child->name.c_str(), w.t.x, w.t.y, w.t.z, muzzle ? "a muzzle" : "no muzzle");
                    REX::INFO("hands:   the node's axes in the hand: x ({:.2f} {:.2f} {:.2f}) y ({:.2f} {:.2f} {:.2f}) z ({:.2f} {:.2f} {:.2f})", w.r.m[0][0], w.r.m[1][0], w.r.m[2][0], w.r.m[0][1], w.r.m[1][1], w.r.m[2][1], w.r.m[0][2], w.r.m[1][2], w.r.m[2][2]);
                    if (muzzle) {
                        Xform chain;
                        for (RE::NiAVObject* n = muzzle; n && n != weaponNode; n = n->parent) chain = Compose(ToXform(n->local), chain);
                        REX::INFO("hands:   the muzzle on the node: ({:.2f} {:.2f} {:.2f}), along ({:.2f} {:.2f} {:.2f})", chain.t.x, chain.t.y, chain.t.z, chain.r.m[0][1], chain.r.m[1][1], chain.r.m[2][1]);
                    }
                }
            }
        }
        // also when put away: the game hides a weapon on its bone, but a stray one stayed on the floor
        if (s.strayWeaponInHand) {
            const auto equippedWeapon = equipped::First(player);
            const std::uint32_t equippedId = equippedWeapon ? equippedWeapon.form->GetFormID() : 0;
            if (weaponNode) RehangStrayWeapon(fp, weaponNode, equippedId, "first-person");
            RehangStrayWeapon(player->Get3D(false), nullptr, equippedId, "body's");
        }
        RE::NiAVObject* held = drawn && weaponNode && !weaponNode->children.empty() ? weaponNode->children[0].get() : nullptr;
        g_swungDrawn = held && !muzzle;
        if (const bool fists = drawn && !held && !muzzle; fists != g_fistsDrawn.exchange(fists)) REX::INFO("hands: bare fists {}", fists ? "out" : "put away");
        static RE::NiPointer<RE::NiAVObject>& s_heldWas = Forever<RE::NiPointer<RE::NiAVObject>>();   // held, so a new model can't come at its address unseen
        static std::string s_heldKey, s_heldName;
        static RE::TESForm* s_heldForm = nullptr;
        static bool s_heldFirst = true;
        if (held != s_heldWas.get() || s_heldFirst) {
            s_heldFirst = false;
            s_heldWas = held;
            s_heldKey = KeyOfWeapon(held, s_heldName, s_heldForm);
            Grip grip = held && !muzzle ? SwungGripDefault() : GunGripDefault();   // nothing in the hand: it still points, for the pick
            if (const auto saved = g_savedGrips.find(s_heldKey); saved != g_savedGrips.end()) {
                grip = saved->second;
                REX::INFO("hands: {} has a saved grip: {}", s_heldKey, GripText(grip));
            } else if (Grip patched; GripFromText(api::WeaponValue(s_heldKey, "sGrip"), patched)) {
                grip = patched;
                REX::INFO("hands: {} has a grip from a compatibility patch: {}", s_heldKey, GripText(grip));
            }
            g_gunHandPlaceFor = nullptr;
            g_gunHandPlaceSwapped = false;
            if (m::Vec3 a, b, offA, offB; held && muzzle && !s_heldKey.empty() && reload::PlaceOf(s.gunHandPlaces, s_heldKey, a, b)
                && (!s.leftHanded || (s.leftHandedSwapsPlaces && reload::PlaceOf(s.twoHandGrips, s_heldKey, offA, offB)))) {
                g_gunHandPlaceSwapped = s.leftHanded;
                g_gunHandPlace = s.leftHanded ? m::Scale(m::Add(offA, offB), 0.5f) : a;
                g_gunHandPlaceInHold = s.leftHanded ? m::Vec3{ -g_gunHandPlace.x, g_gunHandPlace.y, g_gunHandPlace.z } : g_gunHandPlace;
                g_gunHandPlaceFor = held;
                REX::INFO("hands: {} is held at ({:.1f} {:.1f} {:.1f}) on it, not at its origin ([Hands] sGunHandPlaces{})", s_heldKey, g_gunHandPlace.x, g_gunHandPlace.y, g_gunHandPlace.z,
                    s.leftHanded ? ", bLeftHandedSwapsPlaces" : "");
            }
            HeldHolds magazine, round;
            if (s.reloadLearnedHolds) {
                const auto other = g_savedOther.find(s_heldKey);
                const WeaponHolds holds = HoldsFromLines(api::WithPatchLines(s_heldKey, other != g_savedOther.end() ? other->second : std::vector<std::string>{}));
                const std::vector<std::string> fitted = holds.magazineByMod.empty() ? std::vector<std::string>{} : FittedModKeys(s_heldForm);
                magazine.set = MagazineSetFor(holds, fitted, magazine.mod);
                if (!holds.magazineByMod.empty())
                    REX::INFO("hands: {} has {} mods fitted and holds for {} magazine mods; the magazine's are {}", s_heldKey, fitted.size(), holds.magazineByMod.size(),
                        magazine.mod.empty() ? std::string{ "the gun's" } : magazine.mod + "'s");
                if (const auto saved = g_savedMagazines.find(s_heldKey); saved != g_savedMagazines.end() && magazine.mod.empty())
                    magazine.set.side[0] = { true, saved->second, magazine.set.side[0].hasFingers, magazine.set.side[0].fingers };
                else if (Grip patched; magazine.mod.empty() && GripFromText(api::WeaponValue(s_heldKey, "sMagazine"), patched))
                    magazine.set.side[0] = { true, patched, magazine.set.side[0].hasFingers, magazine.set.side[0].fingers };
                round.set = holds.round;
                if (const auto saved = g_savedRounds.find(s_heldKey); saved != g_savedRounds.end())
                    round.set.side[0] = { true, saved->second, round.set.side[0].hasFingers, round.set.side[0].fingers };
                else if (Grip patched; GripFromText(api::WeaponValue(s_heldKey, "sRound"), patched))
                    round.set.side[0] = { true, patched, round.set.side[0].hasFingers, round.set.side[0].fingers };
                const int side = 1 - s.gunHand;
                for (const auto* kind : { &magazine, &round }) {
                    const bool isRound = kind == &round;
                    const ShownHold shown = HoldFor(kind->set, side);
                    if (shown.from == HoldFrom::kNone) continue;
                    REX::INFO("hands: {} has a saved {} hold: {} (the {} hand's, {}{})", s_heldKey, isRound ? "round" : "magazine", GripText(shown.grip),
                        side == 1 ? "right" : "left", ShownHoldKey(kind->set, side, isRound, kind->mod), shown.from == HoldFrom::kLeftMirrored ? ", mirrored" : "");
                }
            }
            g_swungSavedOn = false;
            if (held && !muzzle && s.swungHolds) {
                std::string text;
                float f[6]{};
                if (SavedWeaponValue(s_heldKey, "sSwungHold", text) && std::sscanf(text.c_str(), "%f,%f,%f,%f,%f,%f", &f[0], &f[1], &f[2], &f[3], &f[4], &f[5]) == 6) {
                    g_swungSaved.t = { f[0], f[1], f[2] };
                    g_swungSaved.r = FromEulerDegrees(f[3], f[4], f[5]);
                    g_swungSavedOn = true;
                    REX::INFO("hands: {} has a saved hold in the hand: {}, {:.1f} units from it ([Hands] bSwungHolds, sSwungHold)", s_heldKey, text, m::Length(g_swungSaved.t));
                }
            }
            std::scoped_lock l(g_gripMutex);
            g_heldGrip = grip;
            g_heldMagazine = magazine;
            g_heldRound = round;
        }
        auto* const heldWeapon = s_heldForm ? s_heldForm->As<RE::TESObjectWEAP>() : nullptr;
        const bool worn = heldWeapon && heldWeapon->weaponData.type.get() == RE::WEAPON_TYPE::kHandToHand;
        const bool swungTurnOn = !worn && (s.swungTurnPitch != 0 || s.swungTurnYaw != 0 || s.swungTurnRoll != 0);
        // two-handed by 0.3 s at this rest, not by type (boards and bats hold steady) nor hold length (the Pip-Boy's)
        constexpr m::Vec3 kTwoHandedRest{ 4.511f, -2.634f, 31.748f };   // the five holds measured 17 November (swh2)
        constexpr float kTwoHandedNearUnits = 3;
        static Xform s_twoHold;
        static bool s_twoHoldOn = false;
        static std::string s_twoHoldKey;
        static auto s_longSince = std::chrono::steady_clock::time_point{};
        // remembered per session so the next draw holds it from the first frame, not on the blade for 0.3 s
        static std::set<std::string> s_twoKeys;
        const bool twoHoldWanted = !s.swungHoldTwoHanded.empty() && !g_swungSavedOn && !worn && held && !muzzle && bones.weapon >= 0;
        if (s_twoHoldKey != s_heldKey || !twoHoldWanted) {
            s_twoHoldOn = false;
            s_twoHoldKey = s_heldKey;
            s_longSince = {};
        }
        if (twoHoldWanted && !s_twoHoldOn) {
            const auto nowTwo = std::chrono::steady_clock::now();
            if (m::Length(m::Sub(g_animLive.t, kTwoHandedRest)) > kTwoHandedNearUnits) s_longSince = {};
            else if (s_longSince == std::chrono::steady_clock::time_point{}) s_longSince = nowTwo;
            const bool atRest = s_longSince != std::chrono::steady_clock::time_point{} && nowTwo - s_longSince >= std::chrono::milliseconds(300);
            const bool known = s_twoKeys.contains(s_heldKey);
            float f[6]{};
            if ((known || atRest) && std::sscanf(s.swungHoldTwoHanded.c_str(), "%f,%f,%f,%f,%f,%f", &f[0], &f[1], &f[2], &f[3], &f[4], &f[5]) == 6) {
                s_twoHold.t = { f[0], f[1], f[2] };
                s_twoHold.r = FromEulerDegrees(f[3], f[4], f[5]);
                s_twoHold.s = 1;
                s_twoHoldOn = true;
                if (!known) {
                    s_twoKeys.insert(s_heldKey);
                    REX::INFO("hands: {} (the animation's two-handed hold, {:.1f} units up it) held at {} in the hand, and from each draw after "
                              "([Hands] sSwungHoldTwoHanded)", s_heldKey, g_animLive.t.z, s.swungHoldTwoHanded);
                }
            }
        }
        const bool swungSteady = twoHoldWanted && s_twoHoldOn;
        const bool swungSaved = (g_swungSavedOn || swungTurnOn || swungSteady) && held && !muzzle && bones.weapon >= 0 && (s.weaponLineMost <= 0 || g_holdLive <= s.weaponLineMost);
        if (static bool s_swungSaid = false; swungSaved != s_swungSaid) {
            s_swungSaid = swungSaved;
            if (g_swungSavedOn) REX::INFO("hands: the saved hold in the hand {} (the animation's {:.1f} units from it)", swungSaved ? "in" : "out", g_holdLive);
        }
        if (swungSaved) {
            g_swungPlace = g_swungSavedOn ? g_swungSaved : swungSteady ? s_twoHold : s.leftHanded ? g_animWeapon : g_animLive;
            if (swungTurnOn) {
                Grip onController;
                { std::scoped_lock l(g_gripMutex); onController = g_heldGrip; }
                const m::Mat3 axes = Inverse(Compose(GunOnController(1, onController), HandOnGun(1))).r;
                const GripHold turned = TurnedInHand(GripHold{ g_swungPlace.r, g_swungPlace.t }, axes, s.swungTurnPitch, s.swungTurnYaw, s.swungTurnRoll, kFistOnHand);
                g_swungPlace.r = turned.r;
                g_swungPlace.t = turned.t;
            }
        }
        // found again as more meshes become readable: the Shishkebab's arrive half a second apart
        mirror::Plane swungPlane;
        bool swungPlaneNew = false;
        if (s.leftHanded && s.mirrorByShape && held && !muzzle && weaponNode) {
            struct Found { mirror::Plane plane; std::uint32_t points = 0; };
            static std::map<std::string, Found> s_planes;
            static RE::NiPointer<RE::NiAVObject>& s_planeOf = Forever<RE::NiPointer<RE::NiAVObject>>();
            static int s_lookIn = 0, s_fewer = 0, s_none = 0;
            Found& found = s_planes[s_heldKey];
            if (held != s_planeOf.get()) { s_planeOf = held; s_lookIn = s_fewer = s_none = 0; }
            if (--s_lookIn < 0) {
                s_lookIn = 10;
                // fewer points for a couple of seconds means another fit of the weapon; briefer, its meshes are still coming
                const std::uint32_t points = DrawnPoints(held);
                s_fewer = points > 0 && points < found.points ? s_fewer + 1 : 0;
                if (points == 0 && found.points == 0 && ++s_none == 15)
                    REX::WARN("hands: {} in the left hand: none of its meshes can be read, so it's mirrored in its x ([Hands] bMirrorByShape)", s_heldKey);
                if (points > found.points || s_fewer > 20) {
                    s_fewer = 0;
                    const auto began = std::chrono::steady_clock::now();
                    int meshes = 0;
                    found.plane = MirrorPlaneOf(held, weaponNode, meshes);
                    found.points = points;
                    swungPlaneNew = true;
                    REX::INFO("hands: {} in the left hand is mirrored in its own plane, ({:.3f} {:.3f} {:.3f}) at {:.2f}, {:.2f} units from the same either side of it: "
                              "{} meshes, {} points, {:.1f} ms ([Hands] bMirrorByShape)", s_heldKey, found.plane.n.x, found.plane.n.y, found.plane.n.z, found.plane.d,
                        found.plane.off, meshes, points, std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - began).count());
                }
            }
            swungPlane = found.plane;
        }
        static std::string s_turnSaidFor;
        if (static float s_turnSaid[3]{}; swungSaved && swungTurnOn && (s_turnSaidFor != s_heldKey || s_turnSaid[0] != s.swungTurnPitch || s_turnSaid[1] != s.swungTurnYaw || s_turnSaid[2] != s.swungTurnRoll)) {
            s_turnSaidFor = s_heldKey;
            s_turnSaid[0] = s.swungTurnPitch;
            s_turnSaid[1] = s.swungTurnYaw;
            s_turnSaid[2] = s.swungTurnRoll;
            float tp, ty, tr;
            ToEulerDegrees(g_swungPlace.r, tp, ty, tr);
            REX::INFO("hands: {} turned in the hand by pitch {:.0f}, yaw {:.0f}, roll {:.0f}: on the hand at {:.3f},{:.3f},{:.3f},{:.2f},{:.2f},{:.2f}, from {} ([Hands] fSwungTurn*Degrees)",
                s_heldKey, s.swungTurnPitch, s.swungTurnYaw, s.swungTurnRoll, g_swungPlace.t.x, g_swungPlace.t.y, g_swungPlace.t.z, tp, ty, tr,
                g_swungSavedOn ? "its sSwungHold" : "the animation's hold");
        }
        if (held && !muzzle && bones.weapon >= 0 && !s_heldKey.empty() && (s.weaponLineMost <= 0 || g_holdLive <= s.weaponLineMost)) {
            static std::map<std::string, m::Vec3> s_animSaid;
            static m::Vec3 s_animAt{};
            static std::string s_animKey;
            static auto s_animSince = std::chrono::steady_clock::now();
            const auto nowAnim = std::chrono::steady_clock::now();
            // a new weapon's model comes before its animation, so the last weapon's hold lingers a moment
            if (m::Length(m::Sub(g_animLive.t, s_animAt)) > 0.5f || s_animKey != s_heldKey) { s_animAt = g_animLive.t; s_animSince = nowAnim; s_animKey = s_heldKey; }
            const auto said = s_animSaid.find(s_heldKey);
            if (nowAnim - s_animSince >= std::chrono::seconds(1) && (said == s_animSaid.end() || m::Length(m::Sub(said->second, g_animLive.t)) > 0.5f)) {
                s_animSaid[s_heldKey] = g_animLive.t;
                float p, y, r;
                ToEulerDegrees(g_animLive.r, p, y, r);
                const float kept = m::Length(m::Sub(g_animWeapon.t, g_animLive.t));
                REX::INFO("hands: {} '{}': the animation holds it at {:.3f},{:.3f},{:.3f},{:.3f},{:.3f},{:.3f} on the hand, scale {:.3f} (as [Hands] sSwungHold would){}",
                    s_heldKey, s_heldName, g_animLive.t.x, g_animLive.t.y, g_animLive.t.z, p, y, r, g_animLive.s,
                    kept > 0.5f ? std::format("; NGVR's kept hold is {:.1f} units from it, at ({:.2f} {:.2f} {:.2f}) ([Hands] fGunHoldMostUnits)", kept, g_animWeapon.t.x, g_animWeapon.t.y, g_animWeapon.t.z) : std::string{});
            }
        }
        // kept per gun, so shot and reload clips move the hand not the gun; 20 units, not the Pip-Boy's 200
        m::Vec3 gunWrist{};
        {
            static std::map<std::string, m::Vec3> s_wristOf;
            static std::string s_wristKey;
            static Xform s_wristHold;
            static float s_wristStill = 0;
            static m::Vec3 s_wristTo{}, s_wristUsed{};
            static auto s_wristLast = std::chrono::steady_clock::now();
            const auto nowWrist = std::chrono::steady_clock::now();
            const float dt = std::min(std::chrono::duration<float>(nowWrist - s_wristLast).count(), 0.1f);
            s_wristLast = nowWrist;
            if (!s.turnsAtWrist || !gun || !held || bones.weapon < 0) {
                s_wristUsed = s_wristTo = {};
                s_wristStill = 0;
                s_wristKey.clear();
            } else {
                if (s_wristKey != s_heldKey) {
                    s_wristKey = s_heldKey;
                    s_wristStill = 0;
                    const auto known = s_wristOf.find(s_heldKey);
                    s_wristUsed = s_wristTo = known != s_wristOf.end() ? known->second : m::Vec3{};
                }
                Xform hold = g_animWeapon;
                if (held == g_gunHandPlaceFor) {
                    Xform forward;
                    forward.t = g_gunHandPlaceInHold;
                    hold = Compose(hold, forward);
                }
                float moved = m::Length(m::Sub(hold.t, s_wristHold.t));
                for (int c = 0; c < 3; ++c) moved = std::max(moved, 10.0f * m::Length(m::Sub(m::Column(hold.r, c), m::Column(s_wristHold.r, c))));
                s_wristHold = hold;
                s_wristStill = moved < 0.05f ? s_wristStill + dt : 0.0f;
                // only these gun states are a hold's own: not a shot, reload, throw or wall
                const auto gunState = player->gunState;
                const bool steady = gunState == RE::GUN_STATE::kDrawn || gunState == RE::GUN_STATE::kRelaxed || gunState == RE::GUN_STATE::kAlert || gunState == RE::GUN_STATE::kSighted;
                static std::string s_farSaid;
                if (s_wristStill >= 0.5f && steady && m::Length(hold.t) > 20.0f && s_farSaid != s_heldKey && player->weaponState == RE::WEAPON_STATE::kDrawn) {
                    s_farSaid = s_heldKey;
                    REX::INFO("hands: {} '{}': its animation holds it {:.1f} units from the hand, past 20: not moved to put the hand on its controller ([Hands] bTurnsAtWrist)",
                        s_heldKey, s_heldName, m::Length(hold.t));
                }
                if (s_wristStill >= 0.5f && steady && m::Length(hold.t) <= 20.0f && !g_holdForShot && player->weaponState == RE::WEAPON_STATE::kDrawn) {
                    const int side = s.gunHand;
                    const bool mirrored = s.leftHanded && bones.arm[1].hand >= 0 && tree->bone[bones.weapon].parent == bones.arm[1].hand;   // as leftGun
                    const Xform drawnHand = mirrored ? MirrorHandOnGun(Inverse(hold)) : Inverse(hold);
                    m::Vec3 to = WristMove(HandOnGun(side), drawnHand);
                    const m::Vec3 all = to;
                    if (s.wristMoveAlongBarrel) to = m::Vec3{ 0, to.y, 0 };
                    if (m::Length(m::Sub(to, s_wristTo)) > 0.3f || !s_wristOf.contains(s_heldKey)) {
                        REX::INFO("hands: {} '{}': its animation draws the hand {:.1f} units from where its controller has it, ({:.1f} {:.1f} {:.1f}) on the gun's "
                                  "axes; the gun moved ({:.1f} {:.1f} {:.1f}){} ([Hands] bTurnsAtWrist)", s_heldKey, s_heldName, m::Length(all), all.x, all.y, all.z,
                            to.x, to.y, to.z, s.wristMoveAlongBarrel ? ", along its barrel only (bWristMoveAlongBarrel)" : "");
                        s_wristTo = to;
                        s_wristOf[s_heldKey] = to;
                    }
                }
                // about a fifth of a second: the AUG's 14 units at once would jump
                const m::Vec3 left = m::Sub(s_wristTo, s_wristUsed);
                const float most = 70.0f * dt;
                s_wristUsed = m::Length(left) <= most ? s_wristTo : m::Add(s_wristUsed, m::Scale(m::Normalized(left), most));
            }
            gunWrist = s_wristUsed;
            if (gun && held && held == g_gunHandPlaceFor) gunWrist = m::Sub(gunWrist, g_gunHandPlace);
        }
        Grip heldGrip;
        { std::scoped_lock l(g_gripMutex); heldGrip = g_heldGrip; g_gunWrist = gunWrist; }

        static auto s_lastAdjust = std::chrono::steady_clock::now();
        const auto nowAdjust = std::chrono::steady_clock::now();
        const float adjustDt = std::chrono::duration<float>(nowAdjust - s_lastAdjust).count();
        s_lastAdjust = nowAdjust;
        {
            static menu::Hold s_chord;
            static Grip s_before;
            static HeldHolds s_magazineBefore;
            static std::string s_magazineKey;   // whose hold it was, so another weapon drawn meanwhile doesn't get it back
            static bool s_holdIsRound = false;
            static bool s_chordLetGo = false;   // [Reload] bLearnByHand: both sticks have been let go since it started, so pressing them ends it
            static bool s_objectAdjust = false;
            static Grip s_objectGrip, s_objectBefore;
            static std::string s_objectName;
            const bool holdingRound = reload::HoldingRound();
            const bool holdingSomething = reload::HoldingMagazine() || holdingRound;
            HeldHolds& heldHolds = s_holdIsRound ? g_heldRound : g_heldMagazine;   // under g_gripMutex
            const int holdSide = 1 - s.gunHand;
            const char* const HoldName = s_holdIsRound ? "Round" : "Magazine";
            static std::uint32_t s_buttonsWas[2]{};
            static float s_sinceTold = 0;
            const auto& l = a_frame.hand[0];
            const auto& r = a_frame.hand[1];
            const bool toggled = menu::StepHold(s_chord, (l.buttons & kStickClick) && (r.buttons & kStickClick), adjustDt, s.adjustHoldSeconds);
            const bool asked = g_adjustAsked.exchange(false);
            const auto pressed = [&](const Controller& a_h, int a_i, std::uint32_t a_bit) { return (a_h.buttons & a_bit) && !(s_buttonsWas[a_i] & a_bit); };
            // a held magazine takes the chord from the menu: opening it would make Reload let the magazine go
            const bool magazineHold = held && muzzle && holdingSomething && !menu::IsOpen();
            // a held thing takes it too, as the menu would make the hand let go
            const int objectSide = s.grabSavedHolds && !g_adjusting && !menu::IsOpen() ? grab::HoldingSide() : -1;
            if (!g_adjusting && toggled && s.menuEnabled && !magazineHold && objectSide < 0) {
                menu::Toggle();
            } else if (!g_adjusting && toggled && objectSide >= 0) {
                if (grab::BeginAdjust(objectSide, s_objectGrip, s_objectName)) {
                    s_objectBefore = s_objectGrip;
                    s_objectAdjust = true;
                    g_adjusting = true;
                    TellPlayer(std::format("Adjusting how you hold {}. Let go of the grip, it stays. Sticks move it, right grip for roll and back. A saves, B cancels", s_objectName));
                }
            } else if (!g_adjusting && (toggled || asked)) {
                if (!held || s_heldKey.empty()) TellPlayer("Draw a weapon to adjust its grip");
                else if (muzzle && holdingSomething) {
                    s_holdIsRound = holdingRound;
                    { std::scoped_lock g(g_gripMutex); s_magazineBefore = s_holdIsRound ? g_heldRound : g_heldMagazine; }
                    s_magazineKey = s_heldKey;
                    g_adjustingMagazine = true;
                    g_adjusting = true;
                    // learning by hand moves from where bHeldInGrip puts the magazine, so needs it
                    g_learningByHand = s.reloadLearnByHand && s.reloadHeldInGrip && !s_holdIsRound;
                    g_learnGunHidden = false;
                    s_chordLetGo = false;
                    if (g_learningByHand)
                        TellPlayer(std::format("Teaching the magazine's hold for {}. {} hides the gun, so the other hand can place it. Both sticks save", s_heldName, s.reloadLearnGunAt));
                    else
                        TellPlayer(std::format("Adjusting the {} for {}. Sticks move it, right grip for roll and back. A saves, B cancels", s_holdIsRound ? "round" : "magazine", s_heldName));
                } else {
                    s_before = heldGrip;
                    g_adjusting = true;
                    TellPlayer(std::format("Adjusting {}. Sticks move it, right grip for roll and back. A saves, B cancels", s_heldName));
                }
            } else if (g_adjusting && s_objectAdjust) {
                const bool still = grab::AdjustStillHeld();
                if (toggled || pressed(r, 1, kB) || !still) {
                    grab::CancelAdjust();
                    g_adjusting = s_objectAdjust = false;
                    TellPlayer(still ? std::string("Hold unchanged") : std::format("{} gone: its hold unchanged", s_objectName));
                } else if (pressed(r, 1, kA)) {
                    const std::string key = grab::SaveAdjust();
                    g_adjusting = s_objectAdjust = false;
                    TellPlayer(key.empty() ? std::format("{} gone: its hold unchanged", s_objectName) : std::format("Hold saved for {}", s_objectName));
                } else {
                    const Grip from = pressed(l, 0, kA) ? s_objectBefore : s_objectGrip;
                    const Grip next = TurnedGrip(from, AdjustGrip(Grip{}, l.stickX, l.stickY, r.stickX, r.stickY, (r.buttons & kGrip) != 0, adjustDt, s.adjustDegreesPerSecond, s.adjustMetresPerSecond));
                    s_objectGrip = next;
                    grab::SetAdjust(next);
                    s_sinceTold += adjustDt;
                    if (s_sinceTold > 1.0f && (l.stickX != 0 || l.stickY != 0 || r.stickX != 0 || r.stickY != 0)) { s_sinceTold = 0; REX::INFO("hands: {}'s hold now {}", s_objectName, GripText(next)); }
                }
            } else if (g_adjusting && g_adjustingMagazine && g_learningByHand) {
                const bool bothSticks = (l.buttons & kStickClick) && (r.buttons & kStickClick);
                if (!bothSticks) s_chordLetGo = true;
                reload::Button gunButton, resetA, resetB;
                const bool haveGun = reload::ButtonFrom(s.reloadLearnGunAt, gunButton);
                const bool haveReset = reload::ButtonPairFrom(s.reloadLearnReset, resetA, resetB);
                const auto& handOf = [&](const reload::Button& a_b) -> const Controller& { return a_b.hand == 0 ? l : r; };
                const auto down = [&](const reload::Button& a_b) { return (handOf(a_b).buttons & a_b.bit) != 0; };
                const auto pressedNow = [&](const reload::Button& a_b) { return pressed(handOf(a_b), a_b.hand, a_b.bit); };
                const auto end = [&] { g_adjusting = g_adjustingMagazine = g_learningByHand = g_learnGunHidden = false; };
                if (!held || s_heldKey != s_magazineKey) {
                    if (s_heldKey == s_magazineKey) { std::scoped_lock g(g_gripMutex); g_heldMagazine = s_magazineBefore; }
                    end();
                    TellPlayer("Magazine hold unchanged");
                } else if (bothSticks && s_chordLetGo) {
                    HeldHolds taught;
                    { std::scoped_lock g(g_gripMutex); taught = g_heldMagazine; }
                    const std::string saved = SaveHeldHold(false, s_heldKey, taught, holdSide);
                    g_savedNames[s_heldKey] = s_heldName;
                    SaveGrips();
                    end();
                    s_chord.fired = true;   // the sticks still in mustn't start it, or open the menu, after fAdjustHoldSeconds
                    REX::INFO("hands: {} ({}): {}, taught by hand", s_heldKey, s_heldName, saved);
                    TellPlayer(std::format("Magazine hold saved for {}", s_heldName));
                } else {
                    if (haveGun && pressedNow(gunButton)) {
                        g_learnGunHidden = !g_learnGunHidden;
                        TellPlayer(g_learnGunHidden ? "Gun hidden: take the magazine with the gun hand's grip and place it" : "Gun shown: try the magazine in it");
                    }
                    if (haveReset && down(resetA) && down(resetB) && (pressedNow(resetA) || pressedNow(resetB))) {
                        { std::scoped_lock g(g_gripMutex); SetStoredHold(g_heldMagazine.set, holdSide, Grip{}); }
                        TellPlayer("Magazine hold back to none");
                    }
                }
            } else if (g_adjusting && g_adjustingMagazine) {
                Grip hold;
                HeldHolds holds;
                { std::scoped_lock g(g_gripMutex); holds = heldHolds; hold = StoredHold(holds.set, holdSide); }
                const bool stillHeld = s_holdIsRound ? holdingRound : reload::HoldingMagazine();
                if (toggled || !held || pressed(r, 1, kB) || !stillHeld) {
                    if (s_heldKey == s_magazineKey) { std::scoped_lock g(g_gripMutex); heldHolds = s_magazineBefore; }
                    g_adjusting = g_adjustingMagazine = false;
                    TellPlayer(stillHeld || !held ? std::format("{} hold unchanged", HoldName) : std::format("{} gone: its hold unchanged", HoldName));
                } else if (pressed(r, 1, kA)) {
                    const std::string saved = SaveHeldHold(s_holdIsRound, s_heldKey, holds, holdSide);
                    g_savedNames[s_heldKey] = s_heldName;
                    SaveGrips();
                    g_adjusting = g_adjustingMagazine = false;
                    REX::INFO("hands: {} ({}): {}", s_heldKey, s_heldName, saved);
                    TellPlayer(std::format("{} hold saved for {}", HoldName, s_heldName));
                } else {
                    Grip next = pressed(l, 0, kA) ? Grip{} : hold;
                    next = AdjustGrip(next, l.stickX, l.stickY, r.stickX, r.stickY, (r.buttons & kGrip) != 0, adjustDt, s.adjustDegreesPerSecond, s.adjustMetresPerSecond);
                    { std::scoped_lock g(g_gripMutex); SetStoredHold(heldHolds.set, holdSide, next); }
                    s_sinceTold += adjustDt;
                    if (s_sinceTold > 1.0f && (l.stickX != 0 || l.stickY != 0 || r.stickX != 0 || r.stickY != 0)) { s_sinceTold = 0; REX::INFO("hands: {} hold now {}", s_holdIsRound ? "round" : "magazine", GripText(next)); }
                }
            } else if (g_adjusting) {
                if (toggled || !held || pressed(r, 1, kB)) {
                    { std::scoped_lock g(g_gripMutex); g_heldGrip = s_before; }
                    heldGrip = s_before;
                    g_adjusting = false;
                    TellPlayer("Grip unchanged");
                } else if (pressed(r, 1, kA)) {
                    g_savedGrips[s_heldKey] = heldGrip;
                    g_savedNames[s_heldKey] = s_heldName;
                    SaveGrips();
                    g_adjusting = false;
                    TellPlayer(std::format("Grip saved for {}", s_heldName));
                } else {
                    Grip next = pressed(l, 0, kA) ? (muzzle ? GunGripDefault() : SwungGripDefault()) : heldGrip;
                    next = AdjustGrip(next, l.stickX, l.stickY, r.stickX, r.stickY, (r.buttons & kGrip) != 0, adjustDt, s.adjustDegreesPerSecond, s.adjustMetresPerSecond);
                    { std::scoped_lock g(g_gripMutex); g_heldGrip = next; }
                    heldGrip = next;
                    s_sinceTold += adjustDt;
                    if (s_sinceTold > 1.0f && (l.stickX != 0 || l.stickY != 0 || r.stickX != 0 || r.stickY != 0)) { s_sinceTold = 0; REX::INFO("hands: grip now {}", GripText(next)); }
                }
            }
            s_buttonsWas[0] = l.buttons;
            s_buttonsWas[1] = r.buttons;
            if (g_adjusting || menu::IsOpen()) g_blockPad = true;
            else if (!AnyPressed(l.buttons, r.buttons)) g_blockPad = false;   // a finger resting on a control isn't a press
        }

        static float s_kick = 0;
        static auto s_lastKick = std::chrono::steady_clock::now();
        const auto nowKick = std::chrono::steady_clock::now();
        const float kickDt = std::chrono::duration<float>(nowKick - s_lastKick).count();
        s_lastKick = nowKick;
        const float added = g_kickToAdd.exchange(0.0f);
        s_kick = StepKick(s_kick, added, 3.0f, kickDt, s.recoilReturnSeconds);
        const float kickScale = g_kickScale.load();
        if (added > 0 && s.logShots) {
            const Xform k = KickOf(s_kick * kickScale, s.recoilPitchDegrees, s.recoilBack);
            REX::INFO("hands: kick drawn: {:.2f} times {:.2f}, the gun turned up {:.2f} degrees and back {:.2f} units", s_kick, kickScale, s.recoilPitchDegrees * s_kick * kickScale, -k.t.y);
        }
        if (added > 0 && s.hapticSeconds > 0) { if (auto* hs = GetHeadset()) hs->Haptic(s.gunHand, s.hapticSeconds, std::clamp(added * s.hapticStrength, 0.0f, 1.0f)); }
        // at the head's place here, the shots' at the origin, which doesn't change where the hands are to each other
        static TwoHand s_two;
        bool leftOnGun = false;
        m::Vec3 palm{};
        float barrel = 0;
        if (gun) {
            Xform chain;
            for (RE::NiAVObject* n = muzzle; n && n != weaponNode; n = n->parent) chain = Compose(ToXform(n->local), chain);
            barrel = chain.t.y;
        }
        // the last on-gun hold is kept, so a reload or swap taking the animation's hand away doesn't take it off
        static Support s_hold;
        static RE::NiPointer<RE::NiAVObject>& s_holdFor = Forever<RE::NiPointer<RE::NiAVObject>>();   // held, so a new model can't come at its address unseen
        if (held != s_holdFor.get()) { s_hold = {}; s_holdFor = held; }
        // a reload's left hand can go to a part still on the gun: the Junk Jet's lid, 11.7 units off
        const bool gameReloading = player && player->gunState == RE::GUN_STATE::kReloading;
        const bool keepHold = s.twoHandGripKeptInReload && gameReloading && s_hold.ok;
        static std::string s_placeKey = "-";
        static bool s_placed = false;
        static GripPlace s_place{};
        static bool s_placeSwapped = false;
        if (s_heldKey != s_placeKey || s_placeSwapped != g_gunHandPlaceSwapped) {
            s_placeKey = s_heldKey;
            s_placeSwapped = g_gunHandPlaceSwapped;
            s_placed = !s_heldKey.empty() && reload::PlaceOf(s.twoHandGrips, s_heldKey, s_place.a, s_place.b);
            if (m::Vec3 a, b; s_placed && s_placeSwapped && reload::PlaceOf(s.gunHandPlaces, s_heldKey, a, b)) {
                const m::Vec3 across = m::Sub(a, m::Scale(m::Add(s_place.a, s_place.b), 0.5f));
                s_place.a = m::Add(s_place.a, across);
                s_place.b = m::Add(s_place.b, across);
            }
            if (s_placed) REX::INFO("hands: {} has its own place for the off hand, ({:.1f} {:.1f} {:.1f}) to ({:.1f} {:.1f} {:.1f}) on it ([Hands] sTwoHandGrips)", s_heldKey,
                s_place.a.x, s_place.a.y, s_place.a.z, s_place.b.x, s_place.b.y, s_place.b.z);
        }
        const bool placed = gun && s_placed;
        // after a shot the game's action takes its left hand off the fore-end (the Remington's bolt); the drawn one followed
        constexpr float kHoldBackUnits = 2.0f;
        static std::uint32_t s_firedSeen = 0;
        static std::chrono::steady_clock::time_point s_holdAfterShotUntil{};
        static bool s_holdLeft = false;
        if (const std::uint32_t fired = g_gunFired.load(); fired != s_firedSeen) {
            s_firedSeen = fired;
            if (s.twoHandHoldAfterShotSeconds > 0 && s_hold.ok && (reload::HandWorksAction() || reload::HammerGunInHand())) {
                s_holdAfterShotUntil = nowKick + std::chrono::milliseconds(static_cast<int>(s.twoHandHoldAfterShotSeconds * 1000));
                s_holdLeft = false;
                if (s.logGrip) REX::INFO("hands: a shot: the left hand's hold on the gun kept at ({:.1f} {:.1f} {:.1f}) for up to {:.1f} s ([Hands] fTwoHandHoldAfterShotSeconds)",
                    s_hold.inWeapon.t.x, s_hold.inWeapon.t.y, s_hold.inWeapon.t.z, s.twoHandHoldAfterShotSeconds);
            }
        }
        bool afterShot = false;
        if (nowKick < s_holdAfterShotUntil && s_hold.ok) {
            const bool there = g_support.ok && m::Length(m::Sub(g_support.inWeapon.t, s_hold.inWeapon.t)) <= kHoldBackUnits;
            if (!there) s_holdLeft = true;
            if (there && s_holdLeft) {
                s_holdAfterShotUntil = {};
                if (s.logGrip) REX::INFO("hands: the animation's left hand back at the kept hold after the shot");
            } else afterShot = true;
        }
        if (placed) s_hold = {};
        else if (gun && g_support.ok && !keepHold && !afterShot && OnTheGun(g_support.inWeapon, barrel, s.twoHandAnimationGripMost)) s_hold = g_support;
        if (static bool s_reloadSaid = false; gameReloading != s_reloadSaid && (s.logShots || s.logGrip)) {
            s_reloadSaid = gameReloading;
            if (gameReloading)
                REX::INFO("hands: the game's reload started: the left hand's hold on the gun {}", keepHold ? std::format("kept at ({:.1f} {:.1f} {:.1f}) through it ([Hands] bTwoHandGripKeptInReload)",
                    s_hold.inWeapon.t.x, s_hold.inWeapon.t.y, s_hold.inWeapon.t.z) : std::string("taken from its animation"));
            else REX::INFO("hands: the game's reload over");
        }
        const int gunSide = s.gunHand, offSide = 1 - gunSide;
        static Carry s_carry;
        Xform offController;
        if (gun && s.twoHand && a_frame.hand[offSide].tracked && a_frame.hand[gunSide].tracked) {
            offController = ControllerNow(a_frame.hand[offSide], a_frame.head, headAt, yaw, heading);
            palm = PalmOn(offController, offSide);
            const Xform heldNow = GunOn(ControllerNow(a_frame.hand[gunSide], a_frame.head, headAt, yaw, heading), gunSide, heldGrip, gunWrist);
            const Xform gunNow = s_carry.on ? CarriedGun(heldNow, offController, s_carry) : heldNow;
            HeldBounds box;
            const bool boxed = s.twoHandReachBox && HeldBox(box.lo, box.hi);
            const bool wasOn = s_two.on;
            const bool offGrip = (input::PlayButtons(offSide, a_frame.hand[offSide].buttons) & kGrip) != 0 && !reload::OwnsOffHand() && !throwing::Active();
            const bool offPressed = offGrip && !s_two.gripWas && !wasOn;
            StepTwoHand(s_two, offGrip, gunNow, barrel, palm, kickDt, s.twoHandSettings, boxed ? &box : nullptr, placed ? &s_place : nullptr);
            if (placed && offPressed) {
                const m::Vec3 palmOnGun = m::Mul(m::Transpose(gunNow.r), m::Sub(palm, gunNow.t));   // as StepTwoHand has it
                const PlacePoint at = OnPlace(s_place, palmOnGun);
                REX::INFO("hands: the off hand's grip pressed {:.1f} units from the weapon's own place, at ({:.1f} {:.1f} {:.1f}) on it (reach {:.1f}): {}", at.away,
                    palmOnGun.x, palmOnGun.y, palmOnGun.z, s.twoHandSettings.reach, !s_two.on ? "not taken" : s_two.atPlace ? std::format("taken there, at ({:.1f} {:.1f} {:.1f})", s_two.held.x, s_two.held.y, s_two.held.z) : "taken elsewhere on the gun");
            }
            leftOnGun = s_two.on || OnBarrel(gunNow, barrel, palm).away <= s.twoHandSettings.reach || (boxed && OffBox(gunNow, box, palm) <= s.twoHandSettings.reach);
            if (s_two.on && !wasOn && s.logShots) {
                TwoHand full = s_two;
                full.weight = 1;
                const Xform turned = HeldByTwo(gunNow, full, palm, TwoHandPivot(gunSide, gunWrist));
                const m::Quat rel = m::QuatOf(m::Mul(m::Transpose(gunNow.r), turned.r));
                const m::Vec3 palmOnGun = m::Mul(m::Transpose(gunNow.r), m::Sub(palm, gunNow.t));
                REX::INFO("hands: two hands took hold {}: held at ({:.1f} {:.1f} {:.1f}) on the gun, the palm at ({:.1f} {:.1f} {:.1f}); that turns it {:.1f} degrees at once",
                    s_two.atPlace ? "at the weapon's own place" : (s_two.held.x == 0 && s_two.held.z == 0) ? "on the barrel's line" : "by the box round the gun",
                    s_two.held.x, s_two.held.y, s_two.held.z, palmOnGun.x, palmOnGun.y, palmOnGun.z, m::Deg(2 * std::acos(std::clamp(std::fabs(rel.w), 0.0f, 1.0f))));
            }
            if (s_two.on && !wasOn && s.logShots && (s_two.held.x != 0 || s_two.held.z != 0))
                REX::INFO("hands: two hands on by the box round the gun ([Hands] bTwoHandReachBox): held at ({:.1f} {:.1f} {:.1f}) on it, the box ({:.1f} {:.1f} {:.1f}) to ({:.1f} {:.1f} {:.1f})",
                    s_two.held.x, s_two.held.y, s_two.held.z, box.lo.x, box.lo.y, box.lo.z, box.hi.x, box.hi.y, box.hi.z);
            const m::Vec3 gripOnGun = Apply(HandOnHeldGun(gunSide, gunWrist), m::Vec3{ s.twoHandPalm, 0, 0 });
            const m::Vec3 gunPalm = Apply(Compose(heldNow, HandOnHeldGun(gunSide, gunWrist)), m::Vec3{ s.twoHandPalm, 0, 0 });
            const Xform gunDrawn = CarriedGun(HeldByTwo(heldNow, s_two, palm, TwoHandPivot(gunSide, gunWrist)), offController, s_carry);
            const bool inRetake = s_carry.on && InRetake(gunDrawn, gripOnGun, gunPalm, s.carryRetakeReach, s.carryRetakeRadius);
            g_inRetake = inRetake;
            const CarryStep carry = StepCarry(s_carry, s.offHandCarries, s_two.on, (input::PlayButtons(gunSide, a_frame.hand[gunSide].buttons) & kGrip) != 0 && !input::HammerHasGunGrip(), inRetake, kickDt, s.twoHandSettings.seconds);
            if (carry != CarryStep::kNone && carry != CarryStep::kHeld) {
                const m::Vec3 x = m::Normalized(m::Column(gunDrawn.r, 0));
                const m::Vec3 to = m::Sub(gunPalm, Apply(gunDrawn, gripOnGun));
                const float along = m::Dot(to, x);
                if (carry == CarryStep::kTaken) {
                    s_carry.gunInOff = Compose(Inverse(offController), gunDrawn);
                    if (auto* hs = GetHeadset()) hs->Haptic(gunSide, 0.05f, 0.3f);
                }
                REX::INFO("hands: {}; the gun hand's palm {:.1f} units from the gun's grip, {:.1f} along its sideways line and {:.1f} off it",
                    carry == CarryStep::kTaken ? "the gun hand let go, the other carries the gun" : carry == CarryStep::kRetaken ? "the gun hand took the gun back" : "the other hand let go of the carried gun, it's back in the gun hand",
                    m::Length(to), along, m::Length(m::Sub(to, m::Scale(x, along))));
            }
            // from where it was as they took hold, since the palm needn't be on the barrel's line
            static bool s_wasOn = false;
            static float s_wristAt = 0, s_reachAt = 0;
            if (s_two.on && !s_carry.on) {
                const m::Vec3 d = Apply(Inverse(gunNow), palm);
                const float wrist = std::atan2(d.z, d.y) * 57.29578f;
                // distance, not place along the barrel, so the wrist's turn doesn't count
                const float reach = m::Length(d);
                if (!s_wasOn) { s_wristAt = wrist; s_reachAt = reach; }
                g_wristDown = wrist - s_wristAt;
                g_palmBack = s_reachAt - reach;
            }
            s_wasOn = s_two.on;
            if (s.logShots) {
                static bool s_said = false;
                if (s_two.on != s_said) {
                    s_said = s_two.on;
                    const auto point = OnBarrel(gunNow, barrel, palm);
                    REX::INFO("hands: two hands {}: palm {:.1f} from a barrel {:.1f} long, {:.1f} along it", s_two.on ? "on" : "off", point.away, barrel, point.along);
                }
            }
        } else {
            if (s_carry.on) REX::INFO("hands: a hand untracked or the gun gone, so the carried gun's back in the gun hand");
            s_two = {};
            s_carry = {};
            g_inRetake = false;
        }
        {
            const bool reloading = s.handsArmorHideOnReload && (reload::HoldingMagazine() || reload::HoldingRound());
            const bool hideArms = (s_two.on || reloading) && RE::PowerArmor::PlayerInPowerArmor();
            static TwoHandHide& s_firstArms = Forever<TwoHandHide>();
            static TwoHandHide& s_thirdArms = Forever<TwoHandHide>();
            ArmorArmsForTwoHands(s_firstArms, fp, hideArms, "first person");
            auto* const me = RE::PlayerCharacter::GetSingleton();
            ArmorArmsForTwoHands(s_thirdArms, me ? me->Get3D(false) : nullptr, hideArms, "body");
        }
        static TwoHand s_twoMelee;
        static RE::NiPointer<RE::NiAVObject>& s_twoMeleeFor = Forever<RE::NiPointer<RE::NiAVObject>>();   // held, so a new model can't come at its address unseen
        if (held != s_twoMeleeFor.get()) { s_twoMelee = {}; s_twoMeleeFor = held; }
        WeaponLine meleeLine;
        if (!gun && held && s.twoHandMelee) { std::scoped_lock l(g_gripMutex); meleeLine = g_weaponLine; }
        if (meleeLine.any && a_frame.hand[offSide].tracked && a_frame.hand[gunSide].tracked) {
            offController = ControllerNow(a_frame.hand[offSide], a_frame.head, headAt, yaw, heading);
            palm = PalmOn(offController, offSide);
            const Xform frameNow = Compose(ControllerNow(a_frame.hand[gunSide], a_frame.head, headAt, yaw, heading), GunOnController(gunSide, heldGrip));
            StepTwoHandOnLine(s_twoMelee, (input::PlayButtons(offSide, a_frame.hand[offSide].buttons) & kGrip) != 0, frameNow, meleeLine.a, meleeLine.b, palm, s.twoHandMeleeLeast, kickDt, s.twoHandSettings);
            const LinePoint point = OnLine(frameNow, meleeLine.a, meleeLine.b, palm);
            leftOnGun = s_twoMelee.on || point.away <= s.twoHandSettings.reach;
            static int s_every = 0;
            if (s.logShots && ++s_every % 60 == 0)
                REX::INFO("hands: the off palm {:.1f} from what's swung's line, at ({:.1f} {:.1f} {:.1f}) on its frame; two hands {:.2f}", point.away, point.on.x, point.on.y, point.on.z, s_twoMelee.weight);
            static bool s_said = false;
            if (s_twoMelee.on != s_said) {
                s_said = s_twoMelee.on;
                REX::INFO("hands: two hands {} what's swung: the palm {:.1f} from its line, at ({:.1f} {:.1f} {:.1f}) on its frame, {:.1f} from the main hand", s_twoMelee.on ? "on" : "off",
                    point.away, point.on.x, point.on.y, point.on.z, m::Length(point.on));
            }
        } else s_twoMelee = {};
        g_leftGripOnGun = leftOnGun;
        g_twoHandsOn = s_two.on;
        g_carried = s_carry.on;

        // from where the controllers have it, not where it was last drawn, so it doesn't feed on itself
        static m::Vec3 s_push{};
        {
            m::Vec3 wanted{};
            WeaponLine swungLine;
            if (!gun && held && s.meleeStopsAtWalls) { std::scoped_lock l(g_gripMutex); swungLine = g_weaponLine; }
            if (((gun && s.gunStopsAtWalls) || swungLine.any) && a_frame.hand[gunSide].tracked) {
                const m::Vec3 world{ player->data.location.x, player->data.location.y, player->data.location.z };
                Xform free = GunOn(ControllerNow(a_frame.hand[gunSide], a_frame.head, headAt, yaw, heading), gunSide, heldGrip, gun ? gunWrist : m::Vec3{});
                if (gun && a_frame.hand[offSide].tracked) free = CarriedGun(HeldByTwo(free, s_two, palm, TwoHandPivot(gunSide, gunWrist)), offController, s_carry);
                if (!gun && s_twoMelee.weight > 0) free = HeldByTwo(free, s_twoMelee, palm, TurnPivot(gunSide));
                Xform chain;
                if (gun) for (RE::NiAVObject* n = muzzle; n && n != weaponNode; n = n->parent) chain = Compose(ToXform(n->local), chain);
                else chain.t = swungLine.b;
                const auto comeBack = [&](const m::Vec3& a_from, const m::Vec3& a_to) {
                    const auto hit = rays::Cast(m::Add(a_from, world), m::Add(physics::Beyond(a_from, a_to, s.gunWallMargin), world), static_cast<std::uint32_t>(s.gunRayLayer));
                    const bool stops = hit.hit && std::ranges::find(s.gunStopLayers, static_cast<int>(hit.layer)) != s.gunStopLayers.end();
                    return physics::ComeBack(a_from, a_to, s.gunWallMargin, stops ? hit.fraction : 1.0f);
                };
                wanted = comeBack(headAt, free.t);
                wanted = m::Add(wanted, comeBack(m::Add(free.t, wanted), m::Add(Apply(free, chain.t), wanted)));
            }
            s_push = physics::StepPush(s_push, wanted, kickDt, s.gunPushSeconds);
            if (s.physicsLog) {
                static float s_said = 0;
                const float amount = m::Length(s_push);
                if (std::fabs(amount - s_said) > 2) { s_said = amount; REX::INFO("hands: the {} back {:.1f} units from what's in the way", gun ? "gun's" : "swung weapon's", amount); }
            }
        }
        // handed on as a delta in the controllers' gun frame: other places' frames differ only by a move
        static bipod::Rest s_rest;
        static Xform s_bipodDelta;
        static float s_bipodBack = -1;
        static Xform s_backFrom;
        static RE::NiPointer<RE::NiAVObject>& s_restFor = Forever<RE::NiPointer<RE::NiAVObject>>();   // held, so a new model can't come at its address unseen
        static bool s_touchWas = false;
        constexpr float kBipodLeast = 0.25f;  // units: a palm nearer the point it rests on than this gives no aim (ROCK's)
        {
            int clicks = g_bipodClicks.exchange(0);
            const m::Vec3 world{ player->data.location.x, player->data.location.y, player->data.location.z };
            bool touching = false;
            const auto release = [&](const std::string& a_why) {
                if (!s_rest.latched) return;
                s_rest = {};
                s_backFrom = s_bipodDelta;
                s_bipodBack = 0;
                REX::INFO("hands: the bipod let go: {}", a_why);
                if (auto* hs = GetHeadset()) hs->Haptic(gunSide, 0.04f, 0.3f);
            };
            if (s.bipod && gun && a_frame.hand[gunSide].tracked) {
                Xform free = GunOn(ControllerNow(a_frame.hand[gunSide], a_frame.head, headAt, yaw, heading), gunSide, heldGrip, gunWrist);
                if (a_frame.hand[offSide].tracked) free = CarriedGun(HeldByTwo(free, s_two, palm, TwoHandPivot(gunSide, gunWrist)), offController, s_carry);
                Xform freeWorld = free;
                freeWorld.t = m::Add(free.t, world);
                Xform drawnWorld = freeWorld;
                drawnWorld.t = m::Add(drawnWorld.t, s_push);
                const m::Vec3 grip = Apply(HandOnHeldGun(gunSide, gunWrist), m::Vec3{ s.twoHandPalm, 0, 0 });
                Xform chain;
                for (RE::NiAVObject* n = muzzle; n && n != weaponNode; n = n->parent) chain = Compose(ToXform(n->local), chain);
                if (s_rest.latched) {
                    const Xform rested = bipod::Rested(s_rest, freeWorld, kBipodLeast);
                    const float off = bipod::PulledOff(s_rest, freeWorld, rested);
                    if (clicks > 0) { release("the stick clicked again"); clicks = 0; }
                    else if (held != s_restFor.get()) release("the gun changed");
                    else if (off > s.bipodBreak) release(std::format("the palm {:.1f} units from the rested gun's", off));
                    else {
                        s_bipodDelta = bipod::DeltaOf(freeWorld, rested);
                        if (s.physicsLog) {
                            static int s_said = 0;
                            if (++s_said % 30 == 0) {
                                const m::Vec3 rests = Apply(rested, s_rest.support), muzzleAt = Apply(rested, chain.t);
                                const auto along = m::Column(rested.r, 1);
                                REX::INFO("hands: the bipod rests at ({:.1f} {:.1f} {:.1f}), {:.2f} from where it latched; heading {:.1f} pitch {:.1f}; the palm {:.1f} off; muzzle ({:.1f} {:.1f} {:.1f})",
                                    rests.x, rests.y, rests.z, m::Length(m::Sub(rests, s_rest.anchor)), m::Deg(m::HeadingOf(along)), m::Deg(m::PitchOf(along)), off,
                                    muzzleAt.x, muzzleAt.y, muzzleAt.z);
                            }
                        }
                    }
                }
                if (!s_rest.latched) {
                    bipod::Under under[5];
                    const float radius = s.physicsWeaponRadius;
                    for (int i = 0; i < 5; ++i) {
                        const m::Vec3 p = Apply(drawnWorld, m::Scale(chain.t, (i + 1) / 5.0f));
                        const float length = 2 * radius + s.bipodReach;
                        const auto hit = rays::Cast(m::Add(p, m::Vec3{ 0, 0, radius }), m::Sub(p, m::Vec3{ 0, 0, radius + s.bipodReach }), static_cast<std::uint32_t>(s.gunRayLayer));
                        if (hit.hit && std::ranges::find(s.gunStopLayers, static_cast<int>(hit.layer)) != s.gunStopLayers.end())
                            under[i] = { true, hit.fraction * length - 2 * radius, hit.point };
                    }
                    const int at = bipod::RestsOn(under, -radius, s.bipodReach);
                    touching = at >= 0 && s_bipodBack < 0;
                    if (s.physicsLog) {
                        static int s_said = 0;
                        if (++s_said % 45 == 0) {
                            const m::Vec3 from = drawnWorld.t, to = Apply(drawnWorld, chain.t);
                            std::string gaps;
                            for (const auto& u : under) gaps += u.hit ? std::format(" {:.1f}", u.gap) : " -";
                            REX::INFO("hands: the barrel from ({:.1f} {:.1f} {:.1f}) to ({:.1f} {:.1f} {:.1f}), pitch {:.1f}; under it, grip to muzzle:{}", from.x, from.y, from.z, to.x, to.y, to.z,
                                m::Deg(m::PitchOf(m::Sub(to, from))), gaps);
                        }
                    }
                    if (touching != s_touchWas) {
                        if (touching) REX::INFO("hands: the barrel rests on something {:.1f} units under it, {}/5 of the way to the muzzle", under[at].gap, at + 1);
                        else REX::INFO("hands: the barrel rests on nothing");
                    }
                    s_touchWas = touching;
                    if (clicks > 0 && touching) {
                        // after this the push is in what's handed on, and the push itself is 0
                        if (bipod::Latch(s_rest, freeWorld, s_push, under[at].point, grip, kBipodLeast)) {
                            s_restFor = held;
                            s_bipodDelta = bipod::DeltaOf(freeWorld, drawnWorld);
                            const float along = m::Length(m::Scale(chain.t, (at + 1) / 5.0f));
                            REX::INFO("hands: the bipod latched at ({:.1f} {:.1f} {:.1f}), {:.1f} units along the barrel, {:.1f} under it", under[at].point.x, under[at].point.y, under[at].point.z, along, under[at].gap);
                            if (auto* hs = GetHeadset()) hs->Haptic(gunSide, 0.06f, 0.5f);
                            touching = false;
                        }
                    } else if (clicks > 0) REX::INFO("hands: the stick clicked for the bipod with nothing under the barrel");
                }
                if (!s_rest.latched) {
                    if (s_bipodBack >= 0) {
                        s_bipodBack += kickDt;
                        const float share = s.bipodReturnSeconds > 0 ? s_bipodBack / s.bipodReturnSeconds : 1.0f;
                        s_bipodDelta = bipod::EaseOff(s_backFrom, share);
                        if (share >= 1) {
                            REX::INFO("hands: the gun's back in the hand after {:.2f} s", s_bipodBack);
                            s_bipodBack = -1;
                            s_bipodDelta = {};
                        }
                    } else {
                        s_bipodDelta = {};
                    }
                }
            } else {
                if (s_rest.latched) REX::INFO("hands: the bipod let go: {}", !s.bipod ? "bBipod is off" : !gun ? "the gun's away" : "the gun hand isn't tracked");
                s_rest = {};
                s_bipodBack = -1;
                s_bipodDelta = {};
                s_touchWas = false;
            }
            g_bipodOwnsClick = s.bipod && gun && (touching || s_rest.latched);
        }
        // rested or on the way back, the wall's push is in the delta already
        const m::Vec3 pushOut = s_rest.latched || s_bipodBack >= 0 ? m::Vec3{} : s_push;
        const float restKick = s_rest.latched ? s.bipodRecoil : 1.0f;
        if (added > 0 && s_rest.latched) REX::INFO("hands: a kick while the bipod rests: {:.2f} of it, the gun turned up {:.2f} degrees", restKick, s.recoilPitchDegrees * s_kick * kickScale * restKick);
        // pinned where the weapon's drawn, as Melee.cpp's DrawnShift: WorldWeapon holds the game's camera root without [Physics] bHandsAtView, 8.5 units off
        static stab::Pin s_pin;
        static RE::NiPointer<RE::NiAVObject>& s_into = Forever<RE::NiPointer<RE::NiAVObject>>();
        static RE::NiPointer<RE::NiAVObject>& s_stuckWith = Forever<RE::NiPointer<RE::NiAVObject>>();   // held, so a new model can't come at its address unseen
        static Xform s_stabDelta, s_stabFrom;
        static float s_stabBack = -1;
        {
            {
                std::scoped_lock l(g_stabMutex);
                if (g_newStab.fresh) {
                    s_pin = g_newStab.pin;
                    s_into = g_newStab.into;
                    s_stuckWith = held;
                    s_stabBack = -1;
                    g_newStab = {};
                }
            }
            bool holding = false;
            if (s_into) {
                std::string why;
                if (!held || gun || held != s_stuckWith.get()) why = "the blade's put away or changed";
                else if (!s_into->parent) why = "what it was in is gone";
                else if (!a_frame.hand[gunSide].tracked) why = "the hand isn't tracked";
                else {
                    Xform free = Compose(ControllerNow(a_frame.hand[gunSide], a_frame.head, headAt, yaw, heading), GunOnController(gunSide, heldGrip));
                    if (s_twoMelee.weight > 0) free = HeldByTwo(free, s_twoMelee, palm, TurnPivot(gunSide));
                    if (s.meleeStopsAtWalls) free.t = m::Add(free.t, pushOut);
                    Xform freeWorld = free;
                    freeWorld.t = m::Add(m::Add(free.t, m::Vec3{ player->data.location.x, player->data.location.y, player->data.location.z }), ViewShift());
                    const stab::Held h = stab::HeldAt(s_pin, ToXform(s_into->world), freeWorld, s.stabPullUnits);
                    if (stab::Out(h, s.stabBreakUnits, s.stabPullUnits)) {
                        why = stab::PulledOut(h, s.stabPullUnits) ?
                            std::format("pulled back out: the hand's tip {:.1f} units in, the blade's {:.1f}, the hand {:.1f} units off it", h.depth, h.blade, h.off) :
                            std::format("the hand {:.1f} units from where it holds it (the hand's tip {:.1f} units in, the blade's {:.1f})", h.off, h.depth, h.blade);
                    } else {
                        stab::Reach(s_pin, h);
                        s_stabDelta = bipod::DeltaOf(freeWorld, h.weapon);
                        holding = true;
                        g_bladeShare = s_pin.most > 1e-4f ? h.blade / s_pin.most : 1.0f;
                        static int s_said = 0;
                        if (s.meleeLog && ++s_said % 15 == 0) {
                            const m::Vec3 tip = Apply(h.weapon, s_pin.tip);
                            REX::INFO("hands: the blade's {:.1f} units in '{}' (the hand's tip {:.1f}), its tip at ({:.1f} {:.1f} {:.1f}); the hand {:.1f} units from where it holds it",
                                h.blade, s_into->name.c_str(), h.depth, tip.x, tip.y, tip.z, h.off);
                        }
                    }
                }
                if (!holding) {
                    REX::INFO("hands: the blade came out: {}", why);
                    s_into.reset();
                    s_stabFrom = s_stabDelta;
                    s_stabBack = 0;
                    if (s.stabOutHapticStrength > 0) { if (auto* hs = GetHeadset()) hs->Haptic(gunSide, s.meleeHapticSeconds, s.stabOutHapticStrength); }
                }
            }
            if (!holding) {
                g_bladeShare = -1.0f;
                if (s_stabBack >= 0) {
                    s_stabBack += kickDt;
                    const float share = s.stabReturnSeconds > 0 ? s_stabBack / s.stabReturnSeconds : 1.0f;
                    s_stabDelta = bipod::EaseOff(s_stabFrom, share);
                    if (share >= 1) { s_stabBack = -1; s_stabDelta = {}; }
                } else {
                    s_stabDelta = {};
                }
            }
            std::scoped_lock l(g_stabMutex);
            g_bladeStuck = holding || s_stabBack >= 0 || g_newStab.fresh;
        }
        { std::scoped_lock l(g_gripMutex); g_twoHand = s_two; g_twoMelee = s_twoMelee; g_carry = s_carry; g_gunPush = pushOut; g_bipodDelta = s_bipodDelta; g_stabDelta = s_stabDelta; }

        // left-handed the gun's node still hangs off the right hand bone, so it's moved once both hands are posed
        const bool leftGun = s.leftHanded && held && bones.weapon >= 0 && bones.arm[1].hand >= 0 && tree->bone[bones.weapon].parent == bones.arm[1].hand;
        if (s.leftHanded && held && bones.weapon >= 0 && !leftGun) {
            static bool s_said = false;
            if (!s_said) { s_said = true; REX::WARN("hands: left-handed, but the weapon's node doesn't hang off the right hand bone here; it stays in the right hand"); }
        }
        Xform rightGun;
        bool haveRightGun = false;
        Xform swungAt;
        bool haveSwungAt = false;
        Xform gunHeld, gunHandAt, weaponAt;
        bool haveGunHeld = false;
        // the gun's node hangs off the gun hand, so with the lever it's put back on the gun below
        const float stroke = gun && held ? reload::LeverStroke() : 0.0f;
        const float ride = s.reloadHandOnLever ? stroke : 0.0f;
        bool rodeRight = false;
        for (const int i : { gunSide, offSide }) {
            Controller hanging;
            const auto& hand = HandShown(a_frame, i, hanging);
            const auto& arm = bones.arm[i];
            if (!hand.tracked || arm.upper < 0) continue;
            const bool gunHand = i == gunSide;
            const Xform controller = ControllerNow(hand, a_frame.head, headAt, yaw, heading);
            Xform gunAt = GunOn(controller, i, gunHand && held ? heldGrip : GunGripDefault(), gunHand && gun ? gunWrist : m::Vec3{});
            const Xform alone = gunAt;
            if (gunHand && !gun && s_twoMelee.weight > 0) gunAt = HeldByTwo(gunAt, s_twoMelee, palm, TurnPivot(i));
            if (gunHand && !gun && held && s.meleeStopsAtWalls) gunAt.t = m::Add(gunAt.t, pushOut);
            if (gunHand && !gun && held) gunAt = Compose(gunAt, s_stabDelta);
            if (gunHand && gun) { gunAt = Compose(CarriedGun(HeldByTwo(gunAt, s_two, palm, TwoHandPivot(i, gunWrist)), offController, s_carry), s_bipodDelta); gunAt.t = m::Add(gunAt.t, pushOut); }
            if (gunHand && gun && s_kick > 1e-3f) gunAt = Compose(gunAt, KickAbout(KickOf(s_kick * kickScale * restKick, s.recoilPitchDegrees, s.recoilBack), TurnPivot(i, gunWrist)));
            if (gunHand && gun) { rightGun = gunAt; haveRightGun = true; }
            if (gunHand && !gun && held) { swungAt = gunAt; haveSwungAt = true; }
            const bool freeHand = gunHand && gun && s_carry.on;
            Xform handAt;
            if (freeHand) handAt = Compose(Compose(controller, GunOnController(i, GunGripDefault())), HandOnGun(i));
            // the animation's hold against the gun, not what NGVR last wrote there
            else if (gunHand && gun && !s.leftHanded) handAt = Compose(gunAt, Inverse(g_animWeapon));
            else if (gunHand && gun && leftGun) handAt = Compose(gunAt, MirrorHandOnGun(Inverse(g_animWeapon)));
            else handAt = Compose(gunAt, HandOnGun(i));
            if (gunHand && held && s.logGrip) {
                static auto s_wristSaid = std::chrono::steady_clock::now();
                if (const auto nowWrist = std::chrono::steady_clock::now(); nowWrist - s_wristSaid >= std::chrono::milliseconds(500)) {
                    s_wristSaid = nowWrist;
                    const m::Vec3 onController = Apply(alone, HandOnHeldGun(i, gun ? gunWrist : m::Vec3{}).t);
                    const m::Quat rel = m::QuatOf(m::Mul(m::Transpose(alone.r), gunAt.r));
                    const auto degreesOff = [&](const Xform& a_x) { const m::Quat q = m::QuatOf(m::Mul(m::Transpose(alone.r), a_x.r)); return m::Deg(2 * std::acos(std::clamp(std::fabs(q.w), 0.0f, 1.0f))); };
                    if (gun && s_two.weight > 0)
                        REX::INFO("hands:   of that, two hands {:.1f} (held at {:.1f} {:.1f} {:.1f}, the palm at {}, turned about ({:.1f} {:.1f} {:.1f}), {}), the bipod {:.1f}, carried {}",
                            degreesOff(HeldByTwo(alone, s_two, palm, TwoHandPivot(i, gunWrist))), s_two.held.x, s_two.held.y, s_two.held.z,
                            [&] { const m::Vec3 p = m::Mul(m::Transpose(alone.r), m::Sub(palm, alone.t)); return std::format("{:.1f} {:.1f} {:.1f}", p.x, p.y, p.z); }(),
                            TwoHandPivot(i, gunWrist).x, TwoHandPivot(i, gunWrist).y, TwoHandPivot(i, gunWrist).z,
                            s.twoHandTurnsAtGrip ? "the grip's point ([Hands] bTwoHandTurnsAtGrip)" : s.turnsAtWrist ? "the wrist" : "the gun's origin",
                            degreesOff(Compose(alone, s_bipodDelta)), s_carry.on);
                    REX::INFO("hands: the {} hand's wrist {:.1f} units from where its controller has it; the {} turned {:.1f} degrees off its controller, "
                              "about its wrist {}; the animation's hold {:.1f} units from the hand{}", i == 1 ? "right" : "left", m::Length(m::Sub(handAt.t, onController)),
                        gun ? "gun" : "weapon", m::Deg(2 * std::acos(std::clamp(std::fabs(rel.w), 0.0f, 1.0f))), s.turnsAtWrist ? "on" : "off ([Hands] bTurnsAtWrist)",
                        m::Length(g_animWeapon.t), gun && s_two.weight > 0 ? std::format(", two hands {:.2f}", s_two.weight) : !gun && s_twoMelee.weight > 0 ? std::format(", two hands {:.2f}", s_twoMelee.weight) : std::string{});
                }
            }
            if (gunHand && gun && ride > 0) {
                handAt = Blend(handAt, Compose(alone, Compose(Inverse(gunAt), handAt)), ride);
                if (!s.leftHanded && bones.weapon >= 0 && i == 1) { rodeRight = true; weaponAt = gunAt; }
            }
            if (freeHand && !s.leftHanded && bones.weapon >= 0 && i == 1) { rodeRight = true; weaponAt = gunAt; }
            if (gunHand && leftGun) {
                gunHeld = gunAt;
                gunHandAt = handAt;
                weaponAt = gun ? gunAt : Compose(handAt, mirror::OtherHand(swungSaved ? g_swungPlace : g_animWeapon, swungPlane));
                haveGunHeld = true;
            }
            const float onGun = !gunHand && haveRightGun && s.twoHandAnimationGrip && s_hold.ok ? s_two.weight : 0.0f;
            if (!gunHand && !s_two.on && s_two.weight <= 0) g_twoHandSlideTaken = false;
            if (onGun > 0) {
                Xform hold = Compose(rightGun, s.leftHanded ? MirrorHandOnGun(s_hold.inWeapon) : s_hold.inWeapon);
                bool& s_slideTaken = g_twoHandSlideTaken;
                static float s_slideHandY = 0;
                if (s.twoHandSlide > 0) {
                    const m::Vec3 palmOn{ s.reloadPalm, 0, 0 };
                    const Xform toGun = Inverse(rightGun);
                    const float holdY = Apply(toGun, Apply(hold, palmOn)).y;
                    float handY = Apply(toGun, Apply(handAt, palmOn)).y;
                    if (!s.twoHandSlideFollows) {
                        if (!s_slideTaken) {
                            s_slideTaken = true;
                            s_slideHandY = handY;
                            if (s.logGrip)
                                REX::INFO("hands: two hands: the hand took the barrel {:.1f} units along it, the animation's hold at {:.1f}; kept there while held "
                                          "([Hands] bTwoHandSlideFollows 0)", handY, holdY);
                        }
                        handY = s_slideHandY;
                    }
                    const float y = std::clamp(handY, std::min(holdY, std::max(holdY - s.twoHandSlide, s.twoHandSlideNearest)), holdY);
                    if (y < holdY) {
                        hold.t = m::Add(hold.t, m::Sub(Apply(rightGun, m::Vec3{ 0, y, 0 }), Apply(rightGun, m::Vec3{ 0, holdY, 0 })));
                        static bool s_slideSaid = false;
                        if (s.logGrip && !s_slideSaid && onGun >= 1.0f) {
                            s_slideSaid = true;
                            REX::INFO("hands: two hands: the animation's hold slid back {:.1f} units along the barrel to the hand, {:.1f} from the grip ([Hands] fTwoHandSlideMetres)", holdY - y, y);
                        }
                    }
                }
                const float share = std::clamp(s.twoHandAnimationTurn, 0.0f, 1.0f);
                static bool s_turnSaid = false;
                if (s.logGrip && !s_turnSaid && onGun >= 1.0f) {
                    s_turnSaid = true;
                    const m::Quat rel = m::QuatOf(m::Mul(m::Transpose(handAt.r), hold.r));
                    REX::INFO("hands: two hands on by the animation's hold: it's turned {:.0f} degrees from the controller's; the hand takes {:.0f}% of that "
                              "([Hands] fTwoHandAnimationTurn)", m::Deg(2 * std::acos(std::clamp(std::fabs(rel.w), 0.0f, 1.0f))), share * 100);
                }
                if (onGun < 1.0f) s_turnSaid = false;
                if (share < 1.0f) {
                    const m::Vec3 palmOn{ s.reloadPalm, 0, 0 };
                    const m::Vec3 holdPalm = Apply(hold, palmOn);
                    hold.r = m::MatOf(m::Slerp(m::QuatOf(handAt.r), m::QuatOf(hold.r), share));
                    hold.t = m::Sub(holdPalm, m::Mul(hold.r, palmOn));
                }
                handAt = Blend(handAt, hold, onGun);
            }
            const float onPlace = !gunHand && haveRightGun && placed && s.twoHandAnimationGrip && s_two.atPlace ? s_two.weight : 0.0f;
            if (onPlace > 0) {
                const m::Vec3 palmOn{ s.twoHandPalm, 0, 0 };
                Xform kept = handAt;
                kept.t = m::Add(handAt.t, m::Sub(Apply(rightGun, s_two.held), Apply(handAt, palmOn)));
                if (static bool s_said = false; s.logGrip && !s_said && onPlace >= 1.0f) {
                    s_said = true;
                    REX::INFO("hands: two hands on the weapon's own place: the off hand kept on it, {:.1f} units from its controller ([Hands] bTwoHandAnimationGrip)",
                        m::Length(m::Sub(kept.t, handAt.t)));
                }
                handAt = Blend(handAt, kept, onPlace);
            }
            const float onSwung = !gunHand && haveSwungAt && s.twoHandMeleeHandStays ? s_twoMelee.weight : 0.0f;
            if (onSwung > 0) {
                const m::Vec3 palmOn{ s.twoHandPalm, 0, 0 };
                Xform kept = handAt;
                kept.t = m::Add(handAt.t, m::Sub(Apply(swungAt, s_twoMelee.held), Apply(handAt, palmOn)));
                if (static int s_every = 0; s.logGrip && onSwung >= 1.0f && s_every++ % 30 == 0) {
                    const m::Vec3 on = Apply(Inverse(swungAt), Apply(kept, palmOn));
                    REX::INFO("hands: two hands on what's swung: the off hand kept where it took it, at ({:.1f} {:.1f} {:.1f}) on its frame, {:.1f} units from its "
                              "controller ([Hands] bTwoHandMeleeHandStays)", on.x, on.y, on.z, m::Length(m::Sub(kept.t, handAt.t)));
                }
                handAt = Blend(handAt, kept, onSwung);
            }
            if (gunHand == s_carry.on) {
                static bool s_onBolt = false;
                static m::Vec3 s_palmInBolt{};
                Xform boltInGun;
                if (s.reloadHandOnBolt && haveRightGun && reload::BoltHeld(boltInGun)) {
                    const Xform boltAt = Compose(rightGun, boltInGun);
                    const m::Vec3 palmAt = Apply(handAt, m::Vec3{ s.reloadPalm, 0, 0 });
                    if (!s_onBolt) { s_palmInBolt = Apply(Inverse(boltAt), palmAt); s_onBolt = true; }
                    handAt.t = m::Add(handAt.t, m::Sub(Apply(boltAt, s_palmInBolt), palmAt));
                } else s_onBolt = false;
            }
            static ArmIk s_ik[2];
            const float w = std::clamp(onGun, 0.0f, 1.0f);
            const auto within = [w](float a_most) { return 180.0f + (a_most - 180.0f) * w; };
            const arm::wrist::Limit wrist{ within(s.twoHandWristBackMost), within(s.twoHandWristInMost), within(s.twoHandWristSideMost) };
            PoseArm(tree, arm, i, handAt, body, fold, nullptr, nullptr, &s_ik[i], 0, wrist);
            g_targets.wrist[i] = wrist;   // and again as the forearm's laid along the body's (LayArmsOnBody)
            if (s.fingers && !(gunHand && held && !s.leftHanded && !freeHand)) PoseFingers(tree, bones, i, hand, kickDt);
            const bool mirrorFingers = s.fingers && gunHand && leftGun && i == 0 && g_animFingers.have && !throwing::Active();
            const bool swungFingers = mirrorFingers && !gun && s.mirrorByShape;
            const bool gunFingers = mirrorFingers && gun && s.mirrorGunFingers && !freeHand;
            if (static bool s_fingersSaid = false; gunHand && swungFingers != s_fingersSaid) {
                s_fingersSaid = swungFingers;
                REX::INFO("hands: the left hand's fingers on what's swung {} ([Hands] bMirrorByShape)", swungFingers ? "the animation's right hand's, mirrored" : "its controller's again");
            }
            if (static bool s_gunFingersSaid = false; gunHand && gunFingers != s_gunFingersSaid) {
                s_gunFingersSaid = gunFingers;
                REX::INFO("hands: the left hand's fingers on the gun {} ([Hands] bMirrorGunFingers)", gunFingers ? "the animation's right hand's, mirrored" : "its controller's again");
            }
            if (swungFingers || gunFingers)
                for (int f = 0; f < 5; ++f)
                    for (int j = 0; j < 3; ++j)
                        if (const int bone = bones.finger[0][f][j]; bone >= 0) {
                            Xform finger = LocalOf(tree, bone);
                            finger.r = mirror::OtherFinger(g_animFingers.turn[f][j]);
                            PutLocal(tree, bone, finger);
                        }
            if (gunHand) {
                static Xform s_thumb[3]{};
                static bool  s_thumbKept = false;
                const bool afterFire = held && s.reloadHammerThumbStill && reload::HammerFireThumbHeld();
                const bool still = held && s.reloadHammerThumbStill && (reload::HammerDownByHand() || afterFire);
                static Xform s_atShot[3]{};
                static float s_animMost = 0, s_drawnMost = 0;
                static bool  s_watching = false, s_byFireOnly = false;
                const float sinceFire = reload::SinceHammerGunFired();
                const auto turnOf = [](const Xform& a_from, const Xform& a_to) {
                    const m::Quat q = m::QuatOf(m::Mul(m::Transpose(a_from.r), a_to.r));
                    return m::Deg(2 * std::acos(std::clamp(std::fabs(q.w), 0.0f, 1.0f)));
                };
                if (s_watching && (sinceFire > 2.5f || !held)) {
                    s_watching = false;
                    if (s.reloadLog)
                        REX::INFO("hands: the thumb in the 2.5 s after the shot: the animation's turned up to {:.0f} degrees from where it was at the shot, drawn up "
                                  "to {:.0f}{} ([Reload] bHammerThumbStill, fHammerThumbStillSeconds)", s_animMost, s_drawnMost,
                            s_byFireOnly ? "; held by the shot's time with the hammer not seen down" : "");
                }
                const bool watchStart = held && s.reloadLog && sinceFire < 0.05f && !s_watching;
                if (!held) s_thumbKept = false;
                else {
                    for (int j = 0; j < 3; ++j) {
                        const int bone = bones.finger[i][0][j];
                        if (bone < 0) continue;
                        const Xform anim = LocalOf(tree, bone);
                        if (watchStart) s_atShot[j] = still && s_thumbKept ? s_thumb[j] : anim;
                        if (s_watching) s_animMost = std::max(s_animMost, turnOf(s_atShot[j], anim));
                        if (!still) s_thumb[j] = anim;
                        else if (s_thumbKept) PutLocal(tree, bone, s_thumb[j]);
                    }
                    if (!still) s_thumbKept = true;
                }
                if (watchStart) { s_watching = true; s_animMost = s_drawnMost = 0; s_byFireOnly = false; }
                if (s_watching && still && afterFire && !reload::HammerDownByHand()) s_byFireOnly = true;
                // measured from handAt and the thumb's locals: the bones' worlds are the game's last pose, 58 units off
                float thumbStroke = 0;
                m::Vec3 spurOnGun{};
                const int thChain[3] = { bones.finger[i][0][0], bones.finger[i][0][1], bones.finger[i][0][2] };
                static float s_strokeMost = 0;
                if (held && haveRightGun && thChain[0] >= 0 && thChain[1] >= 0 && thChain[2] >= 0 && reload::ThumbStrokeNow(thumbStroke, spurOnGun) && thumbStroke > 0) {
                    const Xform thHandModel = Inverse(ModelOf(tree, arm.hand));
                    Xform thWorld[3], thLocal[3];
                    for (int tk = 0; tk < 3; ++tk) {
                        thWorld[tk] = Compose(handAt, Compose(thHandModel, ModelOf(tree, thChain[tk])));
                        thLocal[tk] = LocalOf(tree, thChain[tk]);
                    }
                    const m::Vec3 thSpur = Apply(rightGun, spurOnGun);
                    const m::Vec3 thTipBefore = m::Add(thWorld[2].t, m::Scale(m::Sub(thWorld[2].t, thWorld[1].t), 0.7f));
                    m::Vec3 thTip = thTipBefore;
                    const auto thTurns = ReachTurns({ thWorld[0].t, thWorld[1].t, thWorld[2].t }, thTip, thSpur, 6, 45);
                    m::Mat3 thParent = m::Mul(thWorld[0].r, m::Transpose(thLocal[0].r));
                    float thDegrees[3]{};
                    for (int tk = 0; tk < 3; ++tk) {
                        const m::Mat3 thNow = m::Mul(thTurns[tk], thWorld[tk].r);
                        Xform thL = thLocal[tk];
                        const m::Quat thReached = m::QuatOf(m::Mul(m::Transpose(thParent), thNow));
                        thL.r = m::MatOf(m::Slerp(m::QuatOf(thLocal[tk].r), thReached, thumbStroke));
                        PutLocal(tree, thChain[tk], thL);
                        const m::Quat thOwn = m::QuatOf(m::Mul(m::Transpose(thLocal[tk].r), m::MatOf(thReached)));
                        thDegrees[tk] = m::Deg(2 * std::acos(std::clamp(std::fabs(thOwn.w), 0.0f, 1.0f)));
                        thParent = thNow;
                    }
                    if (thumbStroke >= 0.999f && s_strokeMost < 0.999f && s.reloadLog)
                        REX::INFO("hands: the thumb on the hammer's spur: its joints bent {:.0f}, {:.0f} and {:.0f} degrees, its tip {:.1f} units from the spur, "
                                  "{:.1f} before; its reach {:.1f} units from its base, the spur {:.1f} ([Reload] bHammerThumbStroke)", thDegrees[0], thDegrees[1], thDegrees[2],
                            m::Length(m::Sub(thTip, thSpur)), m::Length(m::Sub(thTipBefore, thSpur)),
                            m::Length(m::Sub(thWorld[1].t, thWorld[0].t)) + m::Length(m::Sub(thWorld[2].t, thWorld[1].t)) + m::Length(m::Sub(thTipBefore, thWorld[2].t)),
                            m::Length(m::Sub(thSpur, thWorld[0].t)));
                    s_strokeMost = std::max(s_strokeMost, thumbStroke);
                } else {
                    s_strokeMost = 0;
                    if (s_watching && held)
                        for (int j = 0; j < 3; ++j)
                            if (bones.finger[i][0][j] >= 0) s_drawnMost = std::max(s_drawnMost, turnOf(s_atShot[j], LocalOf(tree, bones.finger[i][0][j])));
                }
            }
            if (onGun > 0 && (!s.leftHanded || s.mirrorGunFingers)) {
                for (int f = 0; f < 5; ++f)
                    for (int j = 0; j < 3; ++j) {
                        const int bone = bones.finger[i][f][j];
                        if (bone < 0 || !s_hold.fingerOk[f][j]) continue;
                        Xform finger = LocalOf(tree, bone);
                        const m::Mat3 turn = s.leftHanded ? mirror::OtherFinger(s_hold.finger[f][j]) : s_hold.finger[f][j];
                        finger.r = m::MatOf(m::Slerp(m::QuatOf(finger.r), m::QuatOf(turn), onGun));
                        PutLocal(tree, bone, finger);
                    }
            }
            if (i == 0) {
                g_leftHandWrote = LocalOf(tree, arm.hand);
                if (const int index = bones.finger[0][1][0]; index >= 0) g_leftFingerWrote = LocalOf(tree, index);
                g_leftWrote = true;
            }
            if (!gunHand && s.logGrip && s_two.on) {
                static int s_said = 0;
                if (++s_said % 120 == 0)
                    REX::INFO("hands: two hands: the other hand {:.1f} units from its controller's place, {} the game's hold (weight {:.2f})",
                        m::Length(m::Sub(handAt.t, Compose(gunAt, HandOnGun(i)).t)), onGun > 0 ? "at" : "not at", onGun);
            }
            g_targets.tracked[i] = true;
            g_targets.hand[i] = handAt;
        }
        // from where the right hand was put, not the bones' worlds, which the update below hasn't made yet
        g_wroteWeapon = false;
        g_wroteForShot = false;
        // put back after a ride: the animation may skip frames, and the ride's would pass for the animation's
        static bool s_rodeRightWas = false, s_swungWroteWas = false, s_placeWroteWas = false;
        bool swungWrote = false, placeWrote = false;
        if (s_rodeRightWas && !rodeRight && !leftGun && bones.weapon >= 0) PutLocal(tree, bones.weapon, g_animWeapon);
        s_rodeRightWas = rodeRight;
        if ((leftGun && haveGunHeld) || rodeRight) {
            const Xform rightHand = g_targets.tracked[1] ? g_targets.hand[1] : WorldOf(tree, bones.arm[1].hand);
            const Xform onRight = Compose(Inverse(rightHand), weaponAt);
            PutLocal(tree, bones.weapon, onRight);
            g_weaponWrote = onRight;
            g_wroteWeapon = true;
            if (s.logGrip) {
                static int s_said = 0;
                if (++s_said % 120 == 1)
                    REX::INFO("hands: left-handed: the weapon's node put {:.1f} units from the left hand and {:.1f} from the right; the frame {:.1f} from the gun",
                        m::Length(m::Sub(weaponAt.t, gunHandAt.t)), m::Length(m::Sub(weaponAt.t, rightHand.t)), m::Length(m::Sub(weaponAt.t, gunHeld.t)));
            }
        } else if (g_holdForShot && gun && !leftGun && bones.weapon >= 0) {
            // the hand is put from the kept hold; without this the gun would follow the fire animation instead
            PutLocal(tree, bones.weapon, g_animWeapon);
            g_weaponWrote = g_animWeapon;
            g_wroteWeapon = true;
            g_wroteForShot = true;
        } else if (gun && !leftGun && held && held == g_gunHandPlaceFor && bones.weapon >= 0) {
            PutLocal(tree, bones.weapon, g_animWeapon);
            g_weaponWrote = g_animWeapon;
            g_wroteWeapon = true;
            placeWrote = true;
        } else if (swungSaved && !s.leftHanded) {
            PutLocal(tree, bones.weapon, g_swungPlace);
            g_weaponWrote = g_swungPlace;
            g_wroteWeapon = true;
            swungWrote = true;
        }
        if (s_swungWroteWas && !swungWrote && !g_wroteWeapon && bones.weapon >= 0) PutLocal(tree, bones.weapon, g_animLive);   // not NearHold's kept copy
        s_swungWroteWas = swungWrote;
        if (s_placeWroteWas && !placeWrote && !g_wroteWeapon && bones.weapon >= 0) PutLocal(tree, bones.weapon, g_animLive);
        s_placeWroteWas = placeWrote;
        if (bones.pipboy >= 0) {
            static Xform s_before;
            static bool s_have = false, s_holding = false;
            static std::int64_t s_ended = 0;
            static float s_most = 0, s_homeSince = -1, s_said = -1;
            std::int64_t load = 0;
            const float since = holotape::SinceLoad(load);
            const Xform anim = LocalOf(tree, bones.pipboy);
            float off = 0;
            {
                float trace = 0;
                for (int r = 0; r < 3; ++r)
                    for (int c = 0; c < 3; ++c) trace += s_before.r.m[r][c] * anim.r.m[r][c];
                off = m::Deg(std::acos(std::clamp((trace - 1) * 0.5f, -1.0f, 1.0f)));
            }
            bool hold = s.pipboyTapeHoldsPipboy && s_have && load != 0 && load != s_ended && since >= 0 && since < s.pipboyTapeHoldSeconds;
            if (hold) {
                if (!s_holding) { s_holding = true; s_most = 0; s_homeSince = -1; s_said = -1; }
                s_most = std::max(s_most, off);
                if (off < 1.0f && s_most > 5.0f) { if (s_homeSince < 0) s_homeSince = since; }
                else s_homeSince = -1;
                if (s.pipboyTapeLog && since - s_said >= 0.25f) {
                    s_said = since;
                    REX::INFO("hands: {:.2f} s into the tape's load, the animation has the Pip-Boy turned {:.0f} degrees and {:.2f} units off its place before; held there ([Pipboy] bTapeHoldsPipboy)",
                        since, off, m::Length(m::Sub(anim.t, s_before.t)));
                }
                if (s_homeSince >= 0 && since - s_homeSince >= 0.2f) hold = false;
                else PutLocal(tree, bones.pipboy, s_before);
            }
            if (!hold) {
                if (s_holding) {
                    s_holding = false;
                    s_ended = load;
                    REX::INFO("hands: the Pip-Boy let go to the animation {:.2f} s into the tape's load, {}; the animation turned it {:.0f} degrees at most ([Pipboy] bTapeHoldsPipboy)",
                        since, since >= s.pipboyTapeHoldSeconds ? "at fTapeHoldSeconds" : "back in its place", s_most);
                }
                s_before = anim;
                s_have = true;
            }
        }
        fp->UpdateDownwardPass(data, 0);
        if (weaponNode && drawn) {
            const auto& w = weaponNode->world.translate;
            std::scoped_lock l(g_gripMutex);
            g_drawnWeaponAt = { w.x + player->data.location.x, w.y + player->data.location.y, w.z + player->data.location.z };
            g_drawnWeaponKnown = true;
        } else { std::scoped_lock l(g_gripMutex); g_drawnWeaponKnown = false; }
        if (s.reloadLog && gun && weaponNode && bones.arm[gunSide].hand >= 0) {
            static float s_lastSince = 1e9f, s_said = 0;
            static Xform s_atShot;
            const float since = reload::SinceHammerFell();
            const Xform handInGun = Compose(Inverse(ToXform(weaponNode->world)), WorldOf(tree, bones.arm[gunSide].hand));
            if (since < s_lastSince) { s_atShot = handInGun; s_said = since; }
            else if (since < 2.0f && since - s_said >= 0.1f) {
                s_said = since;
                const m::Vec3 moved = m::Sub(handInGun.t, s_atShot.t);
                REX::INFO("hands: {:.2f} s after the hammer fell, the gun hand as drawn {:.2f} units from its place on the gun at the shot ({:.2f} {:.2f} {:.2f}){}", since,
                    m::Length(moved), moved.x, moved.y, moved.z, g_holdForShot ? ", the hold kept" : "");
            }
            s_lastSince = since;
        }
        if (s.reloadLog && s.reloadWorkLever && gun && weaponNode && bones.arm[gunSide].hand >= 0 && bones.arm[offSide].hand >= 0) {
            static Xform s_restInGun;
            static bool s_haveRest = false, s_wasRiding = false;
            static float s_since = 0;
            const Xform gunWorld = ToXform(weaponNode->world);
            const Xform handInGun = Compose(Inverse(gunWorld), WorldOf(tree, bones.arm[gunSide].hand));
            const Xform gunInOff = Compose(Inverse(WorldOf(tree, bones.arm[offSide].hand)), gunWorld);
            if (stroke <= 0 && !s_wasRiding) { s_restInGun = handInGun; s_haveRest = true; }
            s_since += kickDt;
            if (s_haveRest && (stroke > 0 || s_wasRiding) && (s_since >= 0.2f || (stroke > 0) != s_wasRiding)) {
                s_since = 0;
                const m::Mat3 turn = m::Mul(m::Transpose(s_restInGun.r), handInGun.r);
                const float cosAngle = std::clamp((turn.m[0][0] + turn.m[1][1] + turn.m[2][2] - 1) * 0.5f, -1.0f, 1.0f);
                REX::INFO("reload: the lever {:.0f}% worked, the gun hand drawn {:.0f}% of the way to its controller: turned {:.1f} degrees and {:.1f} units off the grip; the gun at ({:.1f} {:.1f} {:.1f}) from the other hand",
                    stroke * 100, ride * 100, std::acos(cosAngle) * 57.29578f, m::Length(m::Sub(handInGun.t, s_restInGun.t)), gunInOff.t.x, gunInOff.t.y, gunInOff.t.z);
            }
            s_wasRiding = stroke > 0;
        }
        if (s.logGrip && held && bones.weapon >= 0 && bones.arm[0].hand >= 0 && bones.arm[1].hand >= 0) {
            static int s_said = 0;
            if (++s_said % 120 == 2) {
                const m::Vec3 w = WorldOf(tree, bones.weapon).t;
                REX::INFO("hands: the weapon's node drawn {:.1f} units from the left hand bone and {:.1f} from the right; left-handed {}, carried by the other hand {}",
                    m::Length(m::Sub(w, WorldOf(tree, bones.arm[0].hand).t)), m::Length(m::Sub(w, WorldOf(tree, bones.arm[1].hand).t)), s.leftHanded ? 1 : 0, g_carried ? 1 : 0);
            }
        }
        if (gun) {
            static std::uint64_t s_shotsSeen = 0;
            static int s_logFrames = 0;
            if (g_shots != s_shotsSeen) { s_shotsSeen = g_shots; s_logFrames = 30; }
            const bool log = s.logShots && s_logFrames > 0 && s_logFrames-- % 5 == 0;
            if (s.placeMuzzleFlash || log) PlaceMuzzleFlash(player, muzzle, s.placeMuzzleFlash, log);
            if (s.placeBeams && muzzle) PlaceBeams(player, muzzle, log);
        }
        if (s.logGrip && !s.leftHanded && s_two.on && haveRightGun && s_hold.ok && bones.arm[0].hand >= 0) {
            static int s_said = 0;
            const bool reloading = player->gunState == RE::GUN_STATE::kReloading;
            if (++s_said % (reloading ? 20 : 120) == (reloading ? 10 : 60)) {
                const Xform onGun = Compose(Inverse(WorldOf(tree, bones.weapon)), WorldOf(tree, bones.arm[0].hand));
                float turned = 0;
                for (int c = 0; c < 3; ++c) turned = std::max(turned, m::Length(m::Sub(m::Column(onGun.r, c), m::Column(s_hold.inWeapon.r, c))));
                REX::INFO("hands: the left hand drawn against the weapon ({:.2f} {:.2f} {:.2f}), {:.2f} units and {:.4f} in its axes from the game's hold",
                    onGun.t.x, onGun.t.y, onGun.t.z, m::Length(m::Sub(onGun.t, s_hold.inWeapon.t)), turned);
            }
        }
        if (s.logHandDamping && bones.arm[gunSide].hand >= 0) {
            static int s_left = 0;
            if (const int start = g_dampLogStart.exchange(0); start > 0) s_left = start;
            if (s_left > 0) {
                --s_left;
                const Xform drawnHand = WorldOf(tree, bones.arm[gunSide].hand);
                const auto& p = a_frame.hand[gunSide].pose;
                REX::INFO("hands: damping: frame {}, the right hand drawn at ({:.2f} {:.2f} {:.2f}) x ({:.4f} {:.4f} {:.4f}), from the controller at ({:.4f} {:.4f} {:.4f})",
                    a_frame.serial, drawnHand.t.x, drawnHand.t.y, drawnHand.t.z, drawnHand.r.m[0][0], drawnHand.r.m[1][0], drawnHand.r.m[2][0], p.pos[0], p.pos[1], p.pos[2]);
            }
        }
        // the model hangs under the culled node, so its line and hulls still read (partsOf starts at the model)
        {
            static LaserHide s_laserHide;
            static RE::NiPointer<RE::NiAVObject>& s_hidNode = Forever<RE::NiPointer<RE::NiAVObject>>();
            const bool quick = menu::QuickOpen();
            const bool panelLaser = s.laserHideWeaponMenus && (panel::LaserShows() || terminal::LaserShows());
            const bool quickLaser = s.laserHideWeaponQuick && quick;
            const bool settingsLaser = s.laserHideWeaponSettings && menu::IsOpen() && !quick;
            const bool hide = StepLaserHide(s_laserHide, panelLaser || quickLaser || settingsLaser, 3) && held && weaponNode;
            if (s_hidNode && (!hide || s_hidNode.get() != weaponNode)) {
                // the game culls the node while put away and shows it on the draw, so that's left to it
                const bool show = drawn && s_hidNode.get() == weaponNode;
                if (show) s_hidNode->SetAppCulled(false);
                s_hidNode.reset();
                REX::INFO("hands: the weapon back in the hand{}", show ? "" : ": left culled, put away or another skeleton");
            }
            if (hide && !s_hidNode && !weaponNode->GetAppCulled()) {   // one the game has culled already is left to the game
                weaponNode->SetAppCulled(true);
                s_hidNode.reset(weaponNode);
                REX::INFO("hands: the weapon out of the hand while a laser shows (the {})", panelLaser ? "game's menu" : quickLaser ? "quick menu" : settingsLaser ? "settings menu" : "last one, going");
            } else if (hide && s_hidNode && !s_hidNode->GetAppCulled()) {
                s_hidNode->SetAppCulled(true);   // something showed it again
            }
            g_laserHidden = hide;   // whoever culled the node: the game hides it itself in the Pip-Boy, and its sight mustn't come from nothing
        }
        reload::PoseParts(gun ? held : nullptr, weaponNode, g_targets.hand[offSide], g_targets.hand[gunSide]);
        const bool gunUnseen = s.scopeSkipHiddenGun && weaponNode && weaponNode->GetAppCulled();
        unpublished.scoped = true;
        scope::Update(gun && !g_laserHidden && !gunUnseen ? held : nullptr, weaponNode);
        gunpalette::Watch(gun && !g_laserHidden && !gunUnseen);
        if (gun && weaponNode && !s.cullNodes.empty()) CullNamed(weaponNode, s.cullNodes, 0);
        {
            const auto* const drawnGun = gun && weaponNode ? equipped::InHand(player).form : nullptr;
            laser::Beams(drawnGun ? weaponNode : nullptr, drawnGun ? drawnGun->GetFormID() : 0);
        }
        if (held && !s.weaponParticlesLocal.empty() && reload::OnKeys(s.weaponParticlesLocal, s_heldKey)) {
            // every 30th frame too, for a blade or other part attached a moment after the model
            static RE::NiPointer<RE::NiAVObject>& s_walked = Forever<RE::NiPointer<RE::NiAVObject>>();
            static int s_frames = 0;
            if (held != s_walked.get() || ++s_frames >= 30) {
                s_walked.reset(held);
                s_frames = 0;
                int changed = 0;
                LocalParticles(held, 0, changed);
            }
        }
        if (!(s.weaponLightsFollow && gun && weaponNode && !g_laserHidden)) {
            std::scoped_lock l(g_lightMutex);
            g_lightPlaces.clear();
        } else {
            // re-paired every 30th frame: addons attach late (the overheat light comes with the first heat)
            static RE::NiPointer<RE::NiAVObject>& s_pairedFor = Forever<RE::NiPointer<RE::NiAVObject>>();
            static std::vector<LightPair>& s_pairs = Forever<std::vector<LightPair>>();
            static int s_lightFrames = 0;
            auto* const bodyRoot = player->Get3D(false);
            auto* const bodyWeapon = bodyRoot ? bodyRoot->GetObjectByName(RE::BSFixedString("Weapon")) : nullptr;
            if (weaponNode != s_pairedFor.get() || ++s_lightFrames >= 30) {
                const std::size_t had = s_pairs.size();
                s_pairedFor.reset(weaponNode);
                s_lightFrames = 0;
                s_pairs.clear();
                if (bodyWeapon && HasLight(bodyWeapon, 0)) PairLights(bodyWeapon, weaponNode, 0, s_pairs);
                if (s_pairs.size() != had)
                    for (const auto& pair : s_pairs)
                        REX::INFO("hands: the weapon's light '{}' (under '{}') follows the drawn weapon's ([Hands] bWeaponLightsFollow)", pair.body->name.c_str(),
                            pair.body->parent ? pair.body->parent->name.c_str() : "");
            }
            // the renderer copies the light's world into BSLight +0x90 (0x1421c0098) per eye, so only NoteBeamsAtEye's write arrives
            const m::Vec3 place{ player->data.location.x, player->data.location.y, player->data.location.z };
            const Xform drawnWeapon = ToXform(weaponNode->world);
            std::scoped_lock l(g_lightMutex);
            g_lightPlaces.clear();
            for (const auto& pair : s_pairs) {
                Xform chain;
                for (RE::NiAVObject* n = pair.drawn.get(); n && n != weaponNode; n = n->parent) chain = Compose(ToXform(n->local), chain);
                Xform at = Compose(drawnWeapon, chain);
                at.t = m::Add(at.t, place);
                g_lightPlaces.push_back({ pair.body, RE::NiPoint3{ at.t.x, at.t.y, at.t.z } });
                if (s.logArms || s.logShots) {
                    static int s_said = 0;
                    if (s_said++ % 300 == 0)
                        REX::INFO("hands: the weapon's light '{}' put at ({:.1f} {:.1f} {:.1f}), {:.1f} units from the drawn weapon node ([Hands] bWeaponLightsFollow)", pair.body->name.c_str(),
                            at.t.x, at.t.y, at.t.z, m::Length(m::Sub(at.t, m::Add(drawnWeapon.t, place))));
                }
            }
        }
        // only when the game posed the weapon since the last frame, not from what this function wrote last time
        if (g_flameHook && gun && muzzle && weaponNode && haveGameWeapon) {
            static Xform s_drawnWeapon;
            if (m::Length(m::Sub(gameWeapon.t, s_drawnWeapon.t)) > 0.01f) {
                Xform chain;
                for (RE::NiAVObject* n = muzzle; n && n != weaponNode; n = n->parent) chain = Compose(ToXform(n->local), chain);
                std::scoped_lock l(g_flameMutex);
                g_flameGame = Compose(gameWeapon, chain);
                g_flameDrawn = ToXform(muzzle->world);
                g_flameSeen = std::chrono::steady_clock::now();
            }
            s_drawnWeapon = ToXform(weaponNode->world);
        }

        {
            Xform chain;
            const bool have = gun && muzzle && weaponNode;
            if (have)
                for (RE::NiAVObject* n = muzzle; n && n != weaponNode; n = n->parent) chain = Compose(ToXform(n->local), chain);
            std::scoped_lock l(g_gripMutex);
            g_muzzleChain = chain;
            g_muzzleChainOk = have;
        }

        {
            const m::Vec3 world{ player->data.location.x, player->data.location.y, player->data.location.z };
            const float units = m::kUnitsPerMetre * s.worldScale;
            const m::Vec3 head{ a_frame.head.pos[0], a_frame.head.pos[1], a_frame.head.pos[2] };
            const auto track = [&](const m::Vec3& a_p) { return m::Add(head, m::Scale(GameToTrack(m::Sub(a_p, headAt), yaw, heading), 1.0f / units)); };

            bool marked[2]{ false, false };
            m::Vec3 markAt[2];
            for (int i = 0; i < 2; ++i) {
                m::Vec3 at;
                marked[i] = grab::Marked(i, at) || holotape::Marked(i, at);
                if (marked[i]) markAt[i] = track(m::Sub(at, world));
            }
            sight::SetMarks(marked, markAt);
            {
                holsters::Shown shown[holsters::kShown];
                holsters::ShownSlots(shown);
                sight::SlotRing rings[holsters::kShown];
                int count = 0;
                for (const auto& h : shown)
                    if (h.on) rings[count++] = { track(m::Vec3{ h.at[0], h.at[1], h.at[2] }), h.radiusCm * 0.01f, h.acts, h.square };
                sight::SetSlotRings(rings, count);
            }
            if (s.logShots) {
                static int s_marks = 0;
                if (++s_marks % 300 == 0) REX::INFO("hands: grab markers {} ({:.2f} {:.2f} {:.2f}), {} ({:.2f} {:.2f} {:.2f}) m; head ({:.2f} {:.2f} {:.2f})", marked[0], markAt[0].x, markAt[0].y, markAt[0].z,
                    marked[1], markAt[1].x, markAt[1].y, markAt[1].z, head.x, head.y, head.z);
            }

            bool any = false, hit = false;
            m::Vec3 from{}, to{};
            // the side holster hides a gun at once, but the game holds it drawn for its put-away animation
            const bool sightOut = !s.sightDrawnOnly || player->weaponState == RE::WEAPON_STATE::kDrawn;
            {
                static bool s_heldBack = false;
                static int s_said = 0;
                const bool heldBack = gun && !sightOut && s.sightEnabled;
                if (heldBack != s_heldBack && (s_heldBack = heldBack) && s_said < 20) {
                    ++s_said;
                    REX::INFO("sight: no beam while the gun's weapon state is {}, not drawn ([Sight] bDrawnOnly)", static_cast<int>(player->weaponState));
                }
            }
            if (gun && sightOut && s.sightEnabled && a_frame.hand[gunSide].tracked && !g_learnGunHidden && !g_laserHidden && laser::OwnSightOn(player)) {
                const Xform at = ToXform(muzzle->world);
                const m::Vec3 along = weaponNode ? ShotAlong(at, ToXform(weaponNode->world)) : m::Normalized(m::Column(at.r, 1));
                const m::Vec3 end = m::Add(at.t, m::Scale(along, s.sightRange));
                const auto ray = rays::Cast(m::Add(at.t, world), m::Add(end, world), static_cast<std::uint32_t>(s.sightLayer));
                hit = ray.hit;
                const m::Vec3 reach = hit ? m::Add(at.t, m::Scale(m::Sub(end, at.t), ray.fraction)) : end;
                from = track(at.t);
                to = track(reach);
                any = true;
            }
            if (s.logShots) {
                static int s_frames = 0;
                if (++s_frames % 300 == 0) REX::INFO("hands: sight {} hit {}: from ({:.2f} {:.2f} {:.2f}) to ({:.2f} {:.2f} {:.2f}) m; head ({:.2f} {:.2f} {:.2f})", any, hit, from.x, from.y, from.z, to.x, to.y, to.z, a_frame.head.pos[0], a_frame.head.pos[1], a_frame.head.pos[2]);
            }
            sight::Set(any, from, to, hit);
            {
                RE::NiPoint3 origin;
                m::Vec3 along;
                bool met = false;
                m::Vec3 at{};
                // capped at the game's reach: the line could pass over what was picked and meet the floor metres behind
                const bool only = s.handHudTargetOnlyWhilePicked && g_pickHook;
                if ((!only || g_pickMetRef) && PickRay(a_frame, origin, along, true)) {
                    // the pick follows an eased line behind a moving hand, so the hand's own line could miss what it met
                    if (s.handHudTargetOnPickLine && s.pickSmoothSeconds > 0) EasedLine(CurrentPickSide(s), origin, along);
                    const m::Vec3 start{ origin.x, origin.y, origin.z };
                    const m::Vec3 end = m::Add(start, m::Scale(along, kPickReachUnits));
                    const std::int32_t word = g_pickLayer.load();
                    const std::int32_t layer = s.handHudTargetLayer >= 0 ? s.handHudTargetLayer : (word >= 0 ? word : s.sightLayer);
                    const auto ray = rays::Cast(start, end, static_cast<std::uint32_t>(layer));
                    if (ray.hit) { met = true; at = m::Add(start, m::Scale(m::Sub(end, start), ray.fraction)); }
                    const float reach = only ? TargetReach(s) : 0.0f;
                    if (met && only && reach > 0 && ray.fraction * kPickReachUnits > reach) {
                        static auto s_said = std::chrono::steady_clock::time_point{};
                        if (const auto now = std::chrono::steady_clock::now(); now - s_said > std::chrono::seconds(1)) {
                            s_said = now;
                            REX::INFO("hands: the pick's point ({:.1f} {:.1f} {:.1f}) is {:.0f} units along, past the reach {:.0f}: a target piece stays ([HandHud] bTargetOnlyWhilePicked)",
                                at.x, at.y, at.z, ray.fraction * kPickReachUnits, reach);
                        }
                        met = false;
                    }
                    if (s.logShots) {
                        static int s_picks = 0;
                        if (++s_picks % 300 == 0) REX::INFO("hands: the pick's point: met {} at ({:.1f} {:.1f} {:.1f}) on layer {}", met, at.x, at.y, at.z, ray.layer);
                    }
                }
                std::scoped_lock l(g_pickMutex);
                g_pickMet = met;
                g_pickAt = at;
                g_toTrack = { true, world, headAt, head, yaw, heading, units };
            }
            unpublished.done = true;
        }

        // skinned or culled meshes keep no CPU vertices; effect-shader meshes (flames, glows) aren't solid
        static std::vector<std::string> s_effectParts;
        const auto partsOf = [](auto&& a_self, RE::NiAVObject* a_root, RE::NiAVObject* a_weaponNode, const Xform& a_onFrame, std::vector<std::vector<m::Vec3>>& a_out,
                                 int a_depth) -> void {
            if (!a_root || a_depth > 16 || a_root->GetAppCulled()) return;
            if (auto* const node = a_root->IsNode()) {
                for (auto& child : node->children) a_self(a_self, child.get(), a_weaponNode, a_onFrame, a_out, a_depth + 1);
                return;
            }
            auto* const shape = a_root->IsTriShape();
            if (shape && GetSettings().weaponLineFromMeshes && netimmerse_cast<RE::BSEffectShaderProperty*>(shape->properties[1].get())) {
                s_effectParts.emplace_back(shape->name.c_str());
                return;
            }
            auto* const rd = shape && !shape->skinInstance ? static_cast<RE::BSGraphics::TriShape*>(shape->rendererData) : nullptr;
            auto* const vb = rd ? rd->vertexBuffer : nullptr;
            if (!vb || !vb->data || vb->invalidCpuData) return;
            Xform chain;
            for (RE::NiAVObject* n = shape; n && n != a_weaponNode; n = n->parent) chain = Compose(ToXform(n->local), chain);
            const Xform to = Compose(a_onFrame, chain);
            std::vector<m::Vec3> points;
            shape::EachPosition(static_cast<const std::uint8_t*>(vb->data), vb->dataSize, shape->numVertices, shape::LayoutOf(shape->vertexDesc.desc),
                [&](const m::Vec3& a_p) { points.push_back(Apply(to, a_p)); });
            a_out.push_back(std::move(points));
        };

        // measured a few frames after it appears, once its bound has been worked out
        static RE::NiPointer<RE::NiAVObject>& s_lineOf = Forever<RE::NiPointer<RE::NiAVObject>>();   // held, so a new model can't come at its address unseen
        static int s_lineIn = 0;
        static bool s_lineMeasured = false;
        static m::Vec3 s_lineHold{};
        if (held != s_lineOf.get()) {
            s_lineOf = held;
            s_lineIn = 10;
            s_lineMeasured = false;
            std::scoped_lock l(g_gripMutex);
            g_weaponLine.any = false;
            ++g_weaponLine.serial;
            g_heldBoxed = false;
        }
        if (swungPlaneNew) s_lineIn = std::max(s_lineIn, 1);   // [Hands] bMirrorByShape: it's elsewhere in the hand now
        static float s_holdStill = 0;
        Xform swungHold;
        if (held && weaponNode && !muzzle && bones.weapon >= 0) {
            static m::Vec3 s_holdAnchor{};
            static auto s_anchorAt = std::chrono::steady_clock::now();
            const auto nowHold = std::chrono::steady_clock::now();
            swungHold = swungSaved ? g_swungPlace : s.leftHanded ? g_animWeapon : LocalOf(tree, bones.weapon);
            if (m::Length(m::Sub(swungHold.t, s_holdAnchor)) > 0.5f) { s_holdAnchor = swungHold.t; s_anchorAt = nowHold; }
            s_holdStill = std::chrono::duration<float>(nowHold - s_anchorAt).count();
            const float moved = m::Length(m::Sub(swungHold.t, s_lineHold));
            if (s_lineMeasured && s_lineIn == 0 && s.weaponLineMove > 0 && moved > s.weaponLineMove && s_holdStill >= s.weaponLineStillSeconds &&
                (s.weaponLineMost <= 0 || m::Length(swungHold.t) <= s.weaponLineMost)) {
                REX::INFO("hands: the animation's hold of what's in the hand moved {:.1f} units since its line was measured, so it's measured again ([Physics] fWeaponLineMoveUnits)", moved);
                s_lineIn = 1;
            }
        }
        if (held && weaponNode && s_lineIn > 0 && --s_lineIn == 0) {
            WeaponLine line;
            line.any = true;
            auto parts = std::make_shared<std::vector<std::vector<m::Vec3>>>();
            if (muzzle) {
                Xform chain;
                for (RE::NiAVObject* n = muzzle; n && n != weaponNode; n = n->parent) chain = Compose(ToXform(n->local), chain);
                line.a = { 0, -s.physicsGunBehind, 0 };
                line.b = chain.t;
                if (s.physicsWeaponShape) partsOf(partsOf, held, weaponNode, Xform{}, *parts, 0);
            } else {
                const auto& bound = held->worldBound;
                const m::Vec3 centre = Apply(Inverse(ToXform(weaponNode->world)), m::Vec3{ bound.center.x, bound.center.y, bound.center.z });
                const Xform hold = swungHold;
                const Xform nodeOnFrame = s.leftHanded ? Compose(HandOnGun(0), mirror::OtherHand(hold, swungPlane)) : Compose(HandOnGun(1), hold);
                const float apart = m::Length(hold.t);
                const bool far = s.weaponLineMost > 0 && apart > s.weaponLineMost, moving = s_holdStill < s.weaponLineStillSeconds;
                static RE::NiAVObject* s_waited = nullptr;
                if (far || moving) {
                    static RE::NiAVObject* s_waitSaid = nullptr;
                    if (s_waitSaid != held && far) {
                        s_waitSaid = held;
                        REX::INFO("hands: what's in the hand is held {:.0f} units from it by the animation, so its line waits ([Physics] fWeaponLineMostUnits {:.0f})", apart, s.weaponLineMost);
                    }
                    if (far) s_waited = held;
                    s_lineIn = 1;
                    line.any = false;
                } else if (s_waited == held) {
                    s_waited = nullptr;
                    REX::INFO("hands: what's in the hand is held {:.1f} units from it and still for {:.2f} s, so its line's measured ([Physics] fWeaponLineStillSeconds)", apart, s_holdStill);
                }
                // the node's origin isn't on the model's mirror plane, so the left's line is the right's mirrored across x
                const bool mirrorLine = s.leftHanded && s.mirrorByShape;
                const Xform lineOn = mirrorLine ? Compose(HandOnGun(1), hold) : nodeOnFrame;
                line.a = lineOn.t;
                line.b = Apply(lineOn, physics::TipOfBound(centre, bound.fRadius));
                if (mirrorLine) { line.a.x = -line.a.x; line.b.x = -line.b.x; }
                if (bound.fRadius < 1) { s_lineIn = 5; line.any = false; }
                if (line.any) { s_lineMeasured = true; s_lineHold = hold.t; }
                s_effectParts.clear();
                if ((s.physicsWeaponShape || s.weaponLineFromMeshes) && line.any) partsOf(partsOf, held, weaponNode, nodeOnFrame, *parts, 0);
                if (s.weaponLineFromMeshes && line.any) {
                    const float boundLength = m::Length(m::Sub(line.b, line.a));
                    const float reach = physics::FarthestAlong(*parts, line.a, line.b);
                    std::string effects;
                    for (const auto& name : s_effectParts) effects += std::format("{}'{}'", effects.empty() ? "" : ", ", name);
                    const m::Vec3 farthest = physics::FarthestFrom(*parts, line.a);
                    const m::Vec3 boundWay = m::Sub(line.b, line.a), farWay = m::Sub(farthest, line.a);
                    const float offLine = m::Length(farWay) > 1e-3f && boundLength > 1e-3f
                        ? m::Deg(std::acos(std::clamp(m::Dot(boundWay, farWay) / (boundLength * m::Length(farWay)), -1.0f, 1.0f))) : 0.0f;
                    // under a third of the bound, the meshes may not be readable yet (the Shishkebab's came half a second apart)
                    const bool partial = reach < boundLength * 0.3f;
                    if (reach > 1 && reach < boundLength && !partial) line.b = m::Add(line.a, m::Scale(m::Sub(line.b, line.a), reach / boundLength));

                    REX::INFO("hands: what's in the hand reaches {:.1f} units along its line by its {} meshes, its bound {:.1f}{}; its farthest point ({:.1f} {:.1f} {:.1f}), "
                              "{:.1f} from the hand's place on it, {:.0f} degrees off the line ([Physics] bWeaponLineFromMeshes)", reach,
                        parts->size(), boundLength, (effects.empty() ? std::string{} : std::format("; left out, drawn by an effect shader: {}", effects)) +
                            (partial ? "; under a third of its bound, so the bound's kept" : ""),
                        farthest.x, farthest.y, farthest.z, m::Length(farWay), offLine);
                }
                if (!s.physicsWeaponShape) parts->clear();
            }
            if (line.any) {
                if (!parts->empty()) line.parts = parts;
                std::scoped_lock l(g_gripMutex);
                line.serial = g_weaponLine.serial + 1;
                g_weaponLine = line;
                REX::INFO("hands: what's in the hand is a line from ({:.1f} {:.1f} {:.1f}) to ({:.1f} {:.1f} {:.1f}), {:.1f} long; {} meshes read for its shape{}", line.a.x, line.a.y,
                    line.a.z, line.b.x, line.b.y, line.b.z, m::Length(m::Sub(line.b, line.a)), parts->size(),
                    muzzle ? std::string{} : std::format("; held {:.1f} units from the hand", m::Length(s_lineHold)));
            }
            if (s.borrowEdgeParts || (s.twoHand && s.twoHandReachBox) || !s.reloadGateNearGun.empty()) {
                std::vector<std::vector<m::Vec3>> points;
                partsOf(partsOf, held, weaponNode, Xform{}, points, 0);
                m::Vec3 lo{ 1e9f, 1e9f, 1e9f }, hi{ -1e9f, -1e9f, -1e9f };
                std::size_t count = 0;
                for (const auto& part : points)
                    for (const auto& p : part) {
                        lo = { std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z) };
                        hi = { std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z) };
                        ++count;
                    }
                std::scoped_lock l(g_gripMutex);
                g_heldBoxed = count > 0;
                g_heldLo = lo;
                g_heldHi = hi;
                REX::INFO("hands: what's held is in a box from ({:.1f} {:.1f} {:.1f}) to ({:.1f} {:.1f} {:.1f}) on the weapon node, from {} points of {} meshes", lo.x, lo.y, lo.z,
                    hi.x, hi.y, hi.z, count, points.size());
            }
        }

        g_head[0] = headAt.x; g_head[1] = headAt.y; g_head[2] = headAt.z;
        g_targets.valid = true;
        g_targets.head = headAt;
        g_targets.heading = heading;
        {
            m::Mat3 hmd;
            std::memcpy(hmd.m, a_frame.head.rot, sizeof hmd.m);
            const m::Gaze gaze = m::GazeOf(m::Mul(m::RotY(yaw), hmd));
            const m::Mat3 turn = m::RotZ(-heading);
            g_targets.gazeForward = m::Mul(turn, gaze.forward);
            g_targets.gazeUp = m::Mul(turn, gaze.up);
        }
        g_active = true;
        g_exit = "placed";
    }

    const char* UpdateExit() { return g_exit; }
    void HoldTrace(float& a_live, float& a_used) { a_live = g_holdLive; a_used = g_holdUsed; }

    const Targets& LastTargets() { return g_targets; }

    void LayArmsOnBody(const bool a_has[2], const m::Vec3 a_shoulder[2], const m::Vec3 a_elbow[2], const float a_forearm[2])
    {
        if (!g_active) return;
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* fp = player ? player->firstPerson3D.get() : nullptr;
        auto* tree = fp ? RE::BSUtilities::GetFlattenedBoneTree(fp) : nullptr;
        if (!tree) return;
        auto& bones = BonesOf(tree);
        static int s_frames = 0;
        const bool say = GetSettings().dumpBody && ++s_frames % 120 == 0;
        float was[2]{ -1, -1 };
        bool any = false;
        for (int i = 0; i < 2; ++i) {
            const auto& arm = bones.arm[i];
            if (!a_has[i] || !g_targets.tracked[i] || arm.upper < 0) continue;
            was[i] = m::Length(m::Sub(WorldOf(tree, arm.fore1).t, a_elbow[i]));
            PoseArm(tree, arm, i, g_targets.hand[i], g_armBody, g_armFold, &a_shoulder[i], &a_elbow[i], nullptr, a_forearm[i],
                g_targets.wrist[i]);   // the same hand, so what it holds stays put
            if (i == 0) g_leftHandWrote = LocalOf(tree, arm.hand);
            any = true;
        }
        if (!any) return;
        RE::NiUpdateData data;
        fp->UpdateDownwardPass(data, 0);
        if (!say) return;
        for (int i = 0; i < 2; ++i) {
            if (was[i] < 0) continue;
            const auto& arm = bones.arm[i];
            REX::INFO("body: arm {}: the first-person elbow was {:.1f} units from the body's, now {:.1f}; the hand {:.1f} from where it was meant to be; its forearm drawn {:.1f} units, its own {:.1f}", i, was[i],
                m::Length(m::Sub(WorldOf(tree, arm.fore1).t, a_elbow[i])), m::Length(m::Sub(WorldOf(tree, arm.hand).t, g_targets.hand[i].t)),
                m::Length(m::Sub(WorldOf(tree, arm.hand).t, WorldOf(tree, arm.fore1).t)), ForearmLength(arm));
        }
    }

    bool WorldPointing(int a_side, m::Vec3& a_from, m::Vec3& a_along)
    {
        auto* cam = RE::PlayerCamera::GetSingleton();
        auto* root = cam ? cam->cameraRoot.get() : nullptr;
        const Frame frame = GetLatestFrame();
        if (!g_active || !root || !frame.head.valid || !frame.hand[a_side].tracked) return false;
        const Xform aim = Compose(ControllerNow(frame.hand[a_side], frame.head, { 0, 0, 0 }, PlayYaw(), PlayHeading()), GunOnController(a_side, GunGripDefault()));
        a_along = m::Column(aim.r, 1);
        a_from = { root->world.translate.x + aim.t.x, root->world.translate.y + aim.t.y, root->world.translate.z + aim.t.z };
        return true;
    }

    bool LeftGripOnGun() { return g_leftGripOnGun; }
    int PickHand() { return CurrentPickSide(GetSettings()); }
    bool PickFound() { return GetSettings().pickEitherHand && g_pickFound; }

    bool OtherHandsRef(std::uint32_t& a_handle)
    {
        const auto& s = GetSettings();
        const int first = ConfiguredPickSide(s);
        if (!s.pickEitherHand || !s.pickBothPrompts || first < 0 || !g_active) return false;
        const auto now = NowMs();
        const std::uint32_t other = g_otherRef.load();
        const char* why = g_leftGripOnGun ? "the other hand's on the gun or near it: its line is the gun's way, and its X the gun's"
                          : !g_pickFound || g_pickSide.load() != first ? "sHand's line hasn't the game's pick"
                          : now - g_otherRefAt.load() > 250 ? "no pick for a quarter second"
                          : other == 0 ? "the other hand's line meets nothing"
                                       : nullptr;
        if (static const char* s_said = "-"; s.logActivate && why != s_said) {
            s_said = why;
            REX::INFO("hands: the other hand's prompt {} ([Activate] bBothPrompts)", why ? std::format("off: {}", why) : std::string("on"));
        }
        if (why) return false;
        a_handle = other;
        return true;
    }
    bool GameHandsRef(std::uint32_t& a_handle, int& a_side)
    {
        if (!(GetSettings().pickCardPrompt || GetSettings().pickCardBenches) || !g_active || NowMs() - g_gameRefAt.load() > 250) return false;
        a_handle = g_gameRef.load();
        a_side = g_gameRefSide.load();
        return a_handle != 0;
    }
    bool Carried() { return g_carried; }
    bool InRetakeZone() { return g_inRetake; }
    bool GunGripTaken() { return GetSettings().offHandCarries && (g_twoHandsOn || g_carried); }
    bool WristOnTwoHands(float& a_downDegrees)
    {
        a_downDegrees = g_twoHandsOn ? g_wristDown.load() : 0.0f;
        return g_twoHandsOn;
    }
    bool PalmBackOnTwoHands(float& a_backUnits)
    {
        a_backUnits = g_twoHandsOn ? g_palmBack.load() : 0.0f;
        return g_twoHandsOn;
    }
    Xform GunInHand(int a_side) { return Inverse(HandOnGun(a_side)); }

    static m::Mat3 HoldAxes(int a_side) { return Inverse(Compose(GunOnController(a_side, GunGripDefault()), HandOnGun(a_side))).r; }
    m::Mat3 ControllerAxesInHand(int a_side) { return HoldAxes(a_side); }

    static Xform HoldOf(const HoldSet& a_set, int a_gunHand)
    {
        const int side = 1 - a_gunHand;
        const GripHold h = HoldFromGrip(HoldAxes(side), HoldFor(a_set, side).grip);
        Xform d;
        d.r = h.r;
        d.t = h.t;
        return d;
    }

    Xform MagazineHold()
    {
        HoldSet set;
        { std::scoped_lock l(g_gripMutex); set = g_heldMagazine.set; }
        return HoldOf(set, GetSettings().gunHand);
    }

    Xform RoundHold()
    {
        HoldSet set;
        { std::scoped_lock l(g_gripMutex); set = g_heldRound.set; }
        return HoldOf(set, GetSettings().gunHand);
    }

    bool AdjustingMagazine() { return g_adjustingMagazine; }

    void SetMagazineHoldFrom(const Xform& a_hold)
    {
        const int side = 1 - GetSettings().gunHand;
        const Grip g = GripFromHold(HoldAxes(side), GripHold{ a_hold.r, a_hold.t });
        std::scoped_lock l(g_gripMutex);
        PutShownHold(g_heldMagazine.set, side, g);
    }
    bool LearningByHand() { return g_learningByHand; }
    bool LearnGunHidden() { return g_learnGunHidden; }

    mirror::Plane MirrorPlaneOf(RE::NiAVObject* a_root, const RE::NiAVObject* a_top, int& a_meshes)
    {
        std::vector<m::Vec3> points;
        std::vector<std::uint32_t> indices;
        a_meshes = 0;
        EachDrawnMesh(a_root, [&](RE::BSTriShape* a_shape, const RE::BSGraphics::TriShape& a_data) {
            const auto& vb = *a_data.vertexBuffer;
            const auto* const ib = a_data.indexBuffer;
            const std::size_t count = static_cast<std::size_t>(a_shape->numTriangles) * 3;
            if (!ib || !ib->data || count * sizeof(std::uint16_t) > ib->dataSize) return;
            Xform chain;
            for (const RE::NiAVObject* n = a_shape; n && n != a_top; n = n->parent) chain = Compose(ToXform(n->local), chain);
            const auto layout = shape::LayoutOf(a_shape->vertexDesc.desc);
            const auto first = static_cast<std::uint32_t>(points.size());
            for (std::uint32_t i = 0; i < a_shape->numVertices; ++i) points.push_back(Apply(chain, shape::PositionAt(static_cast<const std::uint8_t*>(vb.data), layout, i)));
            const auto* const from = static_cast<const std::uint16_t*>(ib->data);
            for (std::size_t i = 0; i + 2 < count; i += 3)
                if (from[i] < a_shape->numVertices && from[i + 1] < a_shape->numVertices && from[i + 2] < a_shape->numVertices)
                    for (int k = 0; k < 3; ++k) indices.push_back(first + from[i + k]);
            ++a_meshes;
        });
        return mirror::PlaneOf(points, indices);
    }

    bool SavedWeaponValue(const std::string& a_key, std::string_view a_name, std::string& a_value)
    {
        {
            std::scoped_lock l(g_otherMutex);
            if (const auto lines = g_savedOther.find(a_key); lines != g_savedOther.end()) {
                std::string want(a_name);
                for (auto& c : want) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                for (const auto& line : lines->second) {
                    std::string key, value;
                    if (SplitKeptLine(line, key, value) && key == want) { a_value = value; return true; }
                }
            }
        }
        auto patched = api::WeaponValue(a_key, a_name);
        if (patched.empty()) return false;
        a_value = std::move(patched);
        return true;
    }

    bool SavedBreech(const std::string& a_key, std::string& a_text, bool* a_fromPatch)
    {
        if (a_fromPatch) *a_fromPatch = false;
        {
            std::scoped_lock l(g_breechMutex);
            if (const auto it = g_savedBreeches.find(a_key); it != g_savedBreeches.end()) { a_text = it->second; return true; }
        }
        // a patch's opening counts as known, so bLearnBreeches doesn't learn and save one over it
        auto patched = api::WeaponValue(a_key, "sBreech");
        if (patched.empty()) return false;
        a_text = std::move(patched);
        if (a_fromPatch) *a_fromPatch = true;
        return true;
    }

    void SaveBreech(const std::string& a_key, const std::string& a_name, const std::string& a_text)
    {
        { std::scoped_lock l(g_breechMutex); g_savedBreeches[a_key] = a_text; }
        if (!a_name.empty()) g_savedNames[a_key] = a_name;
        SaveGrips();
    }
    bool GunOut() { return g_gunDrawn; }

    std::uint32_t PickRef() { return g_pickRef.load(); }

    bool PickPoint(math::Vec3& a_world)
    {
        std::scoped_lock l(g_pickMutex);
        if (g_pickMet) a_world = g_pickAt;
        return g_pickMet;
    }

    bool TrackFromWorld(const math::Vec3& a_world, math::Vec3& a_track)
    {
        std::scoped_lock l(g_pickMutex);
        const auto& t = g_toTrack;
        if (!t.ok || !(t.units > 0)) return false;
        a_track = m::Add(t.head, m::Scale(GameToTrack(m::Sub(m::Sub(a_world, t.player), t.headAt), t.yaw, t.heading), 1.0f / t.units));
        return true;
    }
    bool WorldFromTrack(const math::Vec3& a_track, const math::Vec3& a_trackDir, math::Vec3& a_world, math::Vec3& a_worldDir)
    {
        std::scoped_lock l(g_pickMutex);
        const auto& t = g_toTrack;
        if (!t.ok || !(t.units > 0)) return false;
        a_world = m::Add(m::Add(t.player, t.headAt), m::Scale(TrackToGame(m::Sub(a_track, t.head), t.yaw, t.heading), t.units));
        a_worldDir = TrackToGame(a_trackDir, t.yaw, t.heading);
        return true;
    }
    bool SwungOut() { return g_swungDrawn; }
    bool FistsOut() { return g_fistsDrawn; }

    bool GameMoveFromHead(const math::Vec3& a_move, FromHead& a_out)
    {
        const Frame frame = GetLatestFrame();
        if (!frame.head.valid) return false;
        const float units = m::kUnitsPerMetre * GetSettings().worldScale;
        const m::Vec3 room = m::Scale(GameToTrack(a_move, PlayYaw(), PlayHeading()), 1.0f / units);
        m::Mat3 hmd;
        std::memcpy(hmd.m, frame.head.rot, sizeof hmd.m);
        a_out = FromHeadCm({ 0, 0, 0 }, hmd, room);
        return true;
    }

    bool WorldHead(Xform& a_out)
    {
        auto* cam = RE::PlayerCamera::GetSingleton();
        auto* root = cam ? cam->cameraRoot.get() : nullptr;
        const Frame frame = GetLatestFrame();
        if (!g_active || !root || !frame.head.valid) return false;
        m::Mat3 rot;
        std::memcpy(rot.m, frame.head.rot, sizeof rot.m);
        a_out.r = TrackToGame(rot, PlayYaw(), PlayHeading());
        a_out.t = { root->world.translate.x, root->world.translate.y, root->world.translate.z };   // the controllers are placed from it as the head
        a_out.s = 1;
        return true;
    }

    // the camera's update runs this before the headset places the root, which trails the player 23 units at a run
    namespace
    {
        m::Vec3 HeadsetOffGame()
        {
            auto* cam = RE::PlayerCamera::GetSingleton();
            auto* root = cam ? cam->cameraRoot.get() : nullptr;
            auto* player = RE::PlayerCharacter::GetSingleton();
            float off[3];
            if (!root || !player || !HeadsetRootOffPlayer(off)) return {};
            const auto& game = root->world.translate;
            return { player->data.location.x + off[0] - game.x, player->data.location.y + off[1] - game.y, player->data.location.z + off[2] - game.z };
        }
    }

    m::Vec3 ViewShift() { return GetSettings().handsAtView ? HeadsetOffGame() : m::Vec3{}; }
    m::Vec3 DrawnShift() { return GetSettings().handsAtView ? m::Vec3{} : HeadsetOffGame(); }

    bool FingerTipInHand(int a_side, math::Vec3& a_out)
    {
        if (a_side < 0 || a_side > 1) return false;
        std::scoped_lock l(g_fingerTipMutex);
        if (std::chrono::steady_clock::now() - g_fingerTipAt[a_side] > std::chrono::milliseconds(250)) return false;
        a_out = g_fingerTip[a_side];
        return true;
    }

    bool KnuckleInHand(int a_side, math::Vec3& a_out)
    {
        if (a_side < 0 || a_side > 1) return false;
        std::scoped_lock l(g_fingerTipMutex);
        if (std::chrono::steady_clock::now() - g_fingerTipAt[a_side] > std::chrono::milliseconds(250)) return false;
        a_out = g_knuckle[a_side];
        return true;
    }

    bool WorldHand(int a_side, Xform& a_out)
    {
        auto* cam = RE::PlayerCamera::GetSingleton();
        auto* root = cam ? cam->cameraRoot.get() : nullptr;
        const Frame frame = GetLatestFrame();
        if (!g_active || !root || !frame.head.valid || !frame.hand[a_side].tracked) return false;
        const int gun = GetSettings().gunHand, off = 1 - gun;
        Grip grip = GunGripDefault();
        TwoHand two;
        Carry carry;
        m::Vec3 push{};
        Xform bipod;
        const bool onGun = a_side == gun && g_gunDrawn && !g_carried;
        m::Vec3 wrist{};
        if (onGun) { std::scoped_lock l(g_gripMutex); grip = g_heldGrip; two = g_twoHand; carry = g_carry; push = g_gunPush; bipod = g_bipodDelta; wrist = g_gunWrist; }
        const Xform controller = ControllerNow(frame.hand[a_side], frame.head, { 0, 0, 0 }, PlayYaw(), PlayHeading());
        Xform at = GunOn(controller, a_side, grip, wrist);
        if (onGun && frame.hand[off].tracked) {
            const Xform offController = ControllerNow(frame.hand[off], frame.head, { 0, 0, 0 }, PlayYaw(), PlayHeading());
            at = CarriedGun(HeldByTwo(at, two, PalmOn(offController, off), TwoHandPivot(a_side, wrist)), offController, carry);
        }
        if (onGun) at = Compose(at, bipod);
        a_out = Compose(at, HandOnHeldGun(a_side, wrist));
        a_out.t = m::Add(m::Add(m::Add(a_out.t, push), m::Vec3{ root->world.translate.x, root->world.translate.y, root->world.translate.z }), ViewShift());
        return true;
    }

    bool WorldMuzzle(m::Vec3& a_from, m::Vec3& a_along)
    {
        Xform gun;
        WeaponLine line;
        if (!WorldWeapon(gun, line)) return false;
        Xform chain;
        {
            std::scoped_lock l(g_gripMutex);
            if (!g_muzzleChainOk) return false;
            chain = g_muzzleChain;
        }
        const Xform at = Compose(gun, chain);
        a_from = at.t;
        a_along = ShotAlong(at, gun);
        return true;
    }

    bool WorldWeapon(Xform& a_out, WeaponLine& a_line)
    {
        auto* cam = RE::PlayerCamera::GetSingleton();
        auto* root = cam ? cam->cameraRoot.get() : nullptr;
        const Frame frame = GetLatestFrame();
        const int gun = GetSettings().gunHand, off = 1 - gun;
        if (!g_active || !root || !frame.head.valid || !frame.hand[gun].tracked) return false;
        Grip grip;
        TwoHand two, twoMelee;
        Carry carry;
        m::Vec3 push;
        Xform bipod, stabbed;
        m::Vec3 wrist;
        { std::scoped_lock l(g_gripMutex); a_line = g_weaponLine; grip = g_heldGrip; two = g_twoHand; twoMelee = g_twoMelee; carry = g_carry; push = g_gunPush; bipod = g_bipodDelta; stabbed = g_stabDelta; wrist = g_gunWrist; }
        if (!a_line.any || g_laserHidden) return false;   // hidden while a laser shows: no body, no hits (the line's still there, so no fists either)
        a_out = GunOn(ControllerNow(frame.hand[gun], frame.head, { 0, 0, 0 }, PlayYaw(), PlayHeading()), gun, grip, g_gunDrawn ? wrist : m::Vec3{});
        if (g_gunDrawn) {
            if (frame.hand[off].tracked) {
                const Xform offController = ControllerNow(frame.hand[off], frame.head, { 0, 0, 0 }, PlayYaw(), PlayHeading());
                a_out = CarriedGun(HeldByTwo(a_out, two, PalmOn(offController, off), TwoHandPivot(gun, wrist)), offController, carry);
            }
            a_out = Compose(a_out, bipod);
            a_out.t = m::Add(a_out.t, push);
        } else {
            if (twoMelee.weight > 0 && frame.hand[off].tracked)
                a_out = HeldByTwo(a_out, twoMelee, PalmOn(ControllerNow(frame.hand[off], frame.head, { 0, 0, 0 }, PlayYaw(), PlayHeading()), off), TurnPivot(gun));
            if (GetSettings().meleeStopsAtWalls) a_out.t = m::Add(a_out.t, push);
            a_out = Compose(a_out, stabbed);
        }
        a_out.t = m::Add(m::Add(a_out.t, m::Vec3{ root->world.translate.x, root->world.translate.y, root->world.translate.z }), ViewShift());
        return true;
    }

    bool HeldBox(m::Vec3& a_lo, m::Vec3& a_hi)
    {
        std::scoped_lock l(g_gripMutex);
        a_lo = g_heldLo;
        a_hi = g_heldHi;
        return g_heldBoxed;
    }

    void NoteBeamsAtEye(int a_eye)
    {
        {
            std::scoped_lock l(g_lightMutex);
            for (const auto& place : g_lightPlaces) place.light->world.translate = place.at;
        }
        const auto& s = GetSettings();
        if (!s.placeBeams || !s.logShots) return;
        if (g_shots != g_beamShotsSeen) { g_beamShotsSeen = g_shots; g_beamEyeFrames = 40; }
        if (g_beamEyeFrames <= 0) return;
        if (a_eye == 1) --g_beamEyeFrames;
        auto* const player = RE::PlayerCharacter::GetSingleton();
        if (!player) return;
        std::array<LiveBeam, 16> beams;
        m::Vec3 muzzle;
        {
            std::scoped_lock l(g_beamMutex);
            beams = g_beams;
            muzzle = g_beamMuzzle;
        }
        muzzle = m::Add(muzzle, m::Vec3{ player->data.location.x, player->data.location.y, player->data.location.z });
        std::string at;
        for (const auto& b : beams) {
            if (!b.ref) continue;
            const RE::NiPointer<RE::TESObjectREFR> ref = b.ref.get();
            auto* const root = ref ? ref->Get3D() : nullptr;
            if (!root) continue;
            at += std::format("{}{:.1f}", at.empty() ? "" : ", ", m::Length(m::Sub(ToXform(root->world).t, muzzle)));
        }
        if (!at.empty()) REX::INFO("hands: the {} eye drawn with beams {} units from the drawn muzzle", a_eye ? "right" : "left", at);
    }

    bool DrawnWeaponAt(m::Vec3& a_out)
    {
        std::scoped_lock l(g_gripMutex);
        a_out = g_drawnWeaponAt;
        return g_drawnWeaponKnown;
    }

    bool BipodOwnsClick() { return g_bipodOwnsClick.load(); }

    void StickBlade(const stab::Pin& a_pin, RE::NiAVObject* a_node)
    {
        std::scoped_lock l(g_stabMutex);
        g_newStab = { true, a_pin, RE::NiPointer<RE::NiAVObject>(a_node) };
        g_bladeStuck = true;
    }
    bool BladeStuck() { return g_bladeStuck.load(); }
    float BladeDepthShare() { return g_bladeShare.load(); }
    void BipodClicked() { ++g_bipodClicks; }

    bool FirstPersonHead(float a_out[3])
    {
        if (!g_active) return false;
        std::copy_n(g_head, 3, a_out);
        return true;
    }
}
