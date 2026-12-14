// Reload.cpp - magazines and slides by hand. See HANDOFF, "Manual reloads".
//
// The rules are ReloadLogic.h. How this reads them follows VRReload (the same author's FO4VR mod), with ROCK's weapon parts replaced by the scene graph. There's no animation to fight here:
// with the game's reload stopped, nothing else moves a magazine.
//
// Threads, as Physics does it: the rules, the count and the sounds run on the game's update thread, from where the controllers have the hands. The nodes are written on the render thread once the hands are
// placed, from what's published here, so what's in the left hand follows it exactly.
#include "Reload.h"
#include "Actions.h"
#include "AimBlock.h"
#include "Forever.h"
#include "Rays.h"
#include "MenuRef.h"

#include "BoneTree.h"
#include "Camera.h"
#include "EquippedWeapon.h"
#include "Config.h"
#include "GunMods.h"
#include "Throw.h"
#include "Grab.h"
#include "Hands.h"
#include "Headset.h"
#include "Input.h"
#include "ReloadLogic.h"
#include "Scope.h"
#include "ShapeLogic.h"
#include "WellLogic.h"

#include <algorithm>
#include <cctype>
#include <atomic>
#include <memory>
#include <map>
#include <mutex>
#include <tuple>
#include <vector>

namespace ngvr::reload
{
    namespace
    {
        namespace m = math;
        using hands::Xform;

        constexpr float kUnitsPerCm = 0.7f;
        constexpr float kGravity = 686.0f;       // 9.8 m/s^2 in units
        constexpr float kHiddenScale = 0.001f;
        std::atomic<bool> g_holdingMagazine{ false };
        std::atomic<bool> g_holdingRound{ false };      // HoldingRound
        std::atomic<bool> g_withholdTrigger{ false };   // WithholdsTrigger
        std::atomic<bool> g_ejectLive{ false };         // Update reached the eject this frame: a gun out with its parts (OwnsEjectPress)
        std::atomic<bool> g_ownsTrigger{ false };       // OwnsOffTrigger: [Reload] bOffTriggerWorks, the off hand's trigger on a slide or bolt
        // [Reload] bHammerFlick: when the hammer last could be thumbed (steady clock, ms; 0 never), so a frame Update skips lets it lapse; and a
        // thumb asked for by Input, for the next Update.
        std::atomic<std::int64_t> g_hammerThumbableAt{ 0 };
        std::atomic<std::int64_t> g_hammerDownAt{ 0 };   // HammerDownByHand
        std::atomic<std::int64_t> g_hammerFellAt{ 0 };   // SinceHammerFell
        // [Reload] fHammerThumbStillSeconds: the gun in the hand is cocked by hand and its thumb is held (bHammerThumbStill), and when the
        // player's graph last said WeaponFire (steady clock, ms; 0 none): HammerFireThumbHeld.
        std::atomic<bool>         g_thumbHoldsFire{ false };
        std::atomic<bool>         g_hammerGunNow{ false };
        std::atomic<std::int64_t> g_hammerFireAt{ 0 };
        std::atomic<bool> g_hammerThumbAsked{ false };
        // bHammerThumbStroke: when the last flick cocked the hammer (steady clock, ms; 0 none), and the hammer's spur on the gun's node as
        // last drawn by hand (render thread, under g_spurMutex).
        std::atomic<std::int64_t> g_thumbStrokeAt{ 0 };
        std::mutex                g_spurMutex;
        m::Vec3                   g_spurOnGun{};
        bool                      g_spurKnown = false;
        std::int64_t NowMs() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
        Lever g_lever;                                  // [Reload] bWorkLever: the wrist's stroke
        Bolt g_bolt;                                    // [Reload] bWorkBolt: the bolt in the left hand
        bool g_bolting = false;                         // this gun's bolt is worked after every shot
        // [Reload] bBoltHoldsShot: the game's own bolt cycle after a shot, on a gun whose bolt the hand works, held back. g_holdShot: this
        // gun's is (Update). g_shotAt: the steady clock (ns) of its last shot's weaponFire graph event, g_shotDone its cycle's reloadEnd (the
        // thread the graph's events come on). g_spentCase: a shot's case still in the chamber, thrown as the hand draws the bolt back.
        std::atomic<bool> g_holdShot{ false }, g_shotDone{ false };
        std::atomic<bool> g_handWorksAction{ false };   // bWorkBolt's bolt action or bWorkPump's pump gun in the hands (Update)
        std::atomic<std::int64_t> g_shotAt{ 0 };
        bool g_spentCase = false;
        std::int64_t NowNs() { return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
        // bBoltHoldsShot: the game's bolt cycle after the last shot may still be playing ([Reload] fBoltHeldSeconds from its weaponFire).
        bool HoldingShotCycle()
        {
            if (!g_holdShot.load(std::memory_order_relaxed)) return false;
            const std::int64_t at = g_shotAt.load();
            return at != 0 && std::chrono::nanoseconds(NowNs() - at) < std::chrono::duration<float>(GetSettings().reloadBoltHeldSeconds);
        }
        // bWorkBolt: how far each gun's bolt turns (signed, the game's way round) and comes back (units), from the game's own animation of it
        // after a shot (PoseParts reads it before drawing the bolt where the hand has it). Per form, for the session.
        struct BoltMotion { float lift = 0, travel = 0; };
        std::unordered_map<std::uint32_t, BoltMotion> g_boltMotion;
        std::atomic<float> g_learnedLift{ 0 }, g_learnedTravel{ 0 };
        std::atomic<std::uint32_t> g_learnedSerial{ 0 };
        // bHammers: a gun cocked by hand's hammer, where the hand took it (in the gun's axes), and the shots it's fallen for. How far each gun's
        // falls is the game's own, from its fire animation: the render thread's widest since the gun appeared (g_hammerSeen, under g_mutex),
        // kept per form for the session.
        struct HammerFall { m::Vec3 axis{ 1, 0, 0 }; float degrees = 0; std::uint32_t serial = 0; };
        Hammer g_hammer;
        bool g_hammerGun = false;
        bool g_nearEnough = false;   // [Reload] sNearEnoughWeapons: the gun in the hand seats its magazine when near, from any side
        // [Reload] sCrankWeapons: charged by a crank turned by the left hand.
        bool          g_crank = false;
        Crank         g_crankState;
        std::uint64_t g_crankFor = 0;    // the gun the crank's state is for
        int           g_crankLast = 0;   // the count as this last left it
        float         g_crankSettle = 0; // drawn again: the game's refill is undone this long
        m::Vec3 g_hammerGrab;
        std::uint32_t g_hammerShots = 0;
        std::uint32_t g_boltShots = 0;   // bWorkBolt: shots fired, counted for the session; the render thread learns the bolt for a while after each
        HammerFall g_hammerSeen;
        std::unordered_map<std::uint32_t, HammerFall> g_hammerFall;
        constexpr float kSettleSeconds = 3.0f;   // how long after a draw the game may yet refill the gun
        constexpr float kZeroedSeconds = 0.5f;   // how long a gun emptied at once is given to be put away
        constexpr int   kMeasureFrames = 10;
        constexpr int   kGateWaitFrames = 400;   // bWatchAmmoGate: the longest a gun's measure waits for its gate node to be still
        constexpr int   kMaxChambers = 8;        // bBreeches: a load in more chambers than this is taken as one     // the parts are measured this long after the gun appears, by when it's been placed

        // PlayerControls::DoAction's actions, from DEFAULT_OBJECT.
        constexpr int kActionFireEmpty = 0x75;

        struct Geometry;

        // What the render thread found.
        struct Parts
        {
            std::uint32_t serial = 0;
            bool          measured = false, complete = false;
            Xform         magazine, bolt;   // on the frame WorldWeapon gives: +y to the muzzle
            // [Reload] bBoltGrabAtHandle: the bolt's handle, its knob (BoltHandle), in the bolt's own axes, if its shapes could be read.
            bool          boltHandleKnown = false;
            m::Vec3       boltHandle;
            // [Reload] fSlideOffShapesUnits: where the hand reaches for the slide, on the gun, when its node's origin is off its shapes.
            bool          slideReachKnown = false;
            m::Vec3       slideReach{};
            // [Reload] sBoltHandleShapes: a charging handle apart from the bolt, reached for at its shapes' middle on the gun, at its rest.
            bool          handleKnown = false;
            m::Vec3       handleReach{};
            float         length = 8;       // the magazine's, from its origin to its bottom, from its bound
            m::Vec3       ownDown{ 0, 0, -1 };   // the way it runs out of the well in its own axes: -z, or bMagazineOnPlug's measured face
            m::Vec3       heldAt{};              // [Reload] fHeldAtMiddleUnits: where its node's origin is taken from, in its axes: 0, or its box's middle
            bool          cell = false;          // [Reload] sCellWeapons: the magazine is a cell, core or drum with no chamber behind it
            bool          ammoModel = false;     // [Reload] sAmmoModelWeapons: single rounds, the round in the hand its ammo's model, no lever
            bool          ammoWhole = false;     // sAmmoModelWeapons' "all": the one in the hand is as many as there's room for
            bool          ammoAny = false;       // [Reload] bHandReloadAll: on no list, loaded so, taken anywhere near the gun
            std::shared_ptr<const Geometry> geometry;   // bMeasureShapes: the parts and the magazine as boxes, if they could be had
            // [Reload] bSingleRounds: a gun with a loading gate, a lever, a bolt and a round, by their node names. On the same frame.
            bool          single = false;
            m::Vec3       gate;             // the gate's middle, where a round goes in
            m::Vec3       leverGrab;        // the lever's middle, where the hand takes it
            Xform         lever, round;     // the lever as it sits (it turns about its origin), the round as it sits
            float         leverReach = 1;   // from the lever's origin to its middle, across the turn
            // [Reload] sBoltFedWeapons: a bolt action loaded a round at a time through its open bolt: the gate (sBoltFedGateNode), the round
            // and the bolt, no lever. gate and round as above.
            bool          boltFed = false;
            // [Reload] bWorkPump: a gun on sPumpWeapons: single, its gate (sPumpGateNode) and round (sPumpRoundNode) as above, no lever,
            // and leverGrab the middle of its bolt node, which carries the forend.
            bool          pump = false;
            // [Reload] bBreeches: a gun opened to load, a revolver's crane: the opener (sBreechOpenerNode) on the gun, the middle of the load
            // on it (the shapes sBreechLoadShapes names) on the opener's frame, and how long the load is along the barrel's line.
            bool          breech = false;
            Xform         opener;
            m::Vec3       loadMiddle;
            float         loadLength = 4;
            // Its chambers (ChambersOf): 1 for a load of them all, the .44's moon clip; the double-barrel's 2 shells, loaded one a push. Each
            // chamber's middle on the opener.
            int           chambers = 1;
            m::Vec3       chamberMiddle[kMaxChambers];
            // [Reload] bHammers: a single-action revolver's hammer (sHammerNode), its node's place on the gun: its pivot.
            bool          hammer = false;
            Xform         hammerOn;
            // [Reload] sCrankWeapons: the crank's node on the gun, its origin the pivot, and the axis it turns about, in its own axes.
            bool          crank = false;
            Xform         crankOn;
            m::Vec3       crankAxis{ 1, 0, 0 };
            // [Reload] sLatches: the latch's node on the gun, its origin the hinge, the axis it turns about in its own axes, and how far.
            bool          latch = false;
            Xform         latchOn;
            m::Vec3       latchAxis{ 0, 0, 1 };
            float         latchDegrees = 0;
            m::Vec3       latchFar{};   // the far end of its handle, in its own axes: twice its bound's centre from the hinge
        };

        // Where the render thread is to put them.
        enum class Shown { kInPlace, kHidden, kHeld, kFalling };

        // A magazine held in the left hand's grip ([Reload] bHeldInGrip): turned as the right hand holds the gun by its grip, mirrored, so
        // it's upright, its rounds up and forward, and its origin fHeldDownUnits below and fHeldForwardUnits ahead of where the gun's frame
        // would be in that hand, then moved by the hold learned for the weapon, if any. a_onGun: its place on the gun. Any frame, the hand's and the result alike. Its origin is its middle:
        // the 10mm's runs 8 units down and 7.7 up from it (run shp6), so it's held there.
        Xform HeldInGrip(const Xform& a_hand, const Xform& a_onGun)
        {
            const auto& s = GetSettings();
            const Xform gunInHand = hands::GunInHand(1 - GetSettings().gunHand);   // the hand that isn't the gun's: the left, or left-handed the right
            Xform inHand = hands::Compose(gunInHand, a_onGun);
            inHand.t = hands::Apply(gunInHand, m::Vec3{ 0, s.reloadHeldForward, -s.reloadHeldDown });
            // bLearnedHolds: the hold saved for this weapon, a turn about the magazine's top and a move, in the hand's axes.
            const Xform learned = hands::MagazineHold();
            inHand.r = m::Mul(learned.r, inHand.r);
            inHand.t = m::Add(inHand.t, learned.t);
            // bLog: where it's held, in the holding hand's axes, every 300th frame it's held: which hold took it is in the hands log.
            if (s.reloadLog) {
                static int s_calls = 0;
                if (s_calls++ % 300 == 0) {
                    const m::Vec3 x = m::Column(inHand.r, 0), y = m::Column(inHand.r, 1);
                    REX::INFO("reload: the magazine held in the {} hand: at ({:.2f} {:.2f} {:.2f}) in its axes, its x ({:.3f} {:.3f} {:.3f}) and y ({:.3f} {:.3f} {:.3f}); "
                              "the hold's turn trace {:.3f}, move ({:.2f} {:.2f} {:.2f})",
                        s.gunHand == 1 ? "left" : "right", inHand.t.x, inHand.t.y, inHand.t.z, x.x, x.y, x.z, y.x, y.y, y.z,
                        learned.r.m[0][0] + learned.r.m[1][1] + learned.r.m[2][2], learned.t.x, learned.t.y, learned.t.z);
                }
            }
            Xform where = hands::Compose(a_hand, inHand);
            where.t.z += s.reloadHeldLiftCm * kUnitsPerCm;
            return where;
        }

        // HeldInGrip backwards, for [Reload] bLearnByHand: the move from where bHeldInGrip puts it, as MagazineHold gives it, that puts the
        // magazine at a_want. a_hand and a_want in one frame; a_onGun its place on the gun.
        Xform HoldFor(const Xform& a_hand, const Xform& a_onGun, Xform a_want)
        {
            const auto& s = GetSettings();
            a_want.t.z -= s.reloadHeldLiftCm * kUnitsPerCm;
            const Xform gunInHand = hands::GunInHand(1 - s.gunHand);
            Xform base = hands::Compose(gunInHand, a_onGun);
            base.t = hands::Apply(gunInHand, m::Vec3{ 0, s.reloadHeldForward, -s.reloadHeldDown });
            const Xform inHand = hands::Compose(hands::Inverse(a_hand), a_want);
            Xform learned;
            learned.r = m::Mul(inHand.r, m::Transpose(base.r));
            learned.t = m::Sub(inHand.t, base.t);
            return learned;
        }

        // [Reload] bLearnByHand with the gun hidden: the gun's hand takes the held magazine with its grip, within fLearnGrabCm of it, and
        // carries it, the hold following, so letting go leaves it where it was put. a_where: where the hold puts it now. Render thread.
        Xform LearnByHand(const Xform& a_left, const Xform& a_gunHand, const Xform& a_onGun, const Xform& a_where)
        {
            static bool s_carrying = false, s_gripWas = true, s_check = false;
            static Xform s_inGunHand, s_placed;
            const auto& s = GetSettings();
            const bool grip = (GetLatestFrame().hand[s.gunHand].buttons & kGrip) != 0;
            const bool pressed = grip && !s_gripWas;
            s_gripWas = grip;
            // bLog: the frame after it's let go, where the hold now puts it against where it was put, in the hand's axes. Should be 0.
            if (s_check && !s_carrying) {
                s_check = false;
                const Xform now = hands::Compose(hands::Inverse(a_left), a_where);
                const m::Mat3 turn = m::Mul(m::Transpose(s_placed.r), now.r);
                const float degrees = m::Deg(std::acos(std::clamp((turn.m[0][0] + turn.m[1][1] + turn.m[2][2] - 1) * 0.5f, -1.0f, 1.0f)));
                REX::INFO("reload: learning by hand: the magazine let go at ({:.2f} {:.2f} {:.2f}) in the hand; its hold puts it {:.3f} units and {:.2f} degrees from there",
                    s_placed.t.x, s_placed.t.y, s_placed.t.z, m::Length(m::Sub(now.t, s_placed.t)), degrees);
            }
            if (s_carrying && !grip) {
                s_carrying = false;
                s_check = true;
            } else if (!s_carrying && pressed) {
                const float apart = m::Length(m::Sub(a_gunHand.t, a_where.t));
                if (apart <= s.reloadLearnGrabCm * kUnitsPerCm) {
                    s_carrying = true;
                    s_inGunHand = hands::Compose(hands::Inverse(a_gunHand), a_where);
                }
                REX::INFO("reload: learning by hand: the gun's grip {:.1f} cm from the magazine, {}", apart / kUnitsPerCm, s_carrying ? "it takes it" : "too far to take it");
            }
            if (!s_carrying) return a_where;
            const Xform want = hands::Compose(a_gunHand, s_inGunHand);
            hands::SetMagazineHoldFrom(HoldFor(a_left, a_onGun, want));
            s_placed = hands::Compose(hands::Inverse(a_left), want);
            return want;
        }

        // [Reload] bLearnByHand: the gun hidden but for its magazine, by the app-culled flag on each branch that doesn't hold it. The parts'
        // locals are written every frame here; the flag isn't. Only flags this set are cleared again. Render thread.
        struct GunHide { RE::NiPointer<RE::NiAVObject> root; std::vector<RE::NiPointer<RE::NiAVObject>> culled; };
        GunHide& g_gunHide = Forever<GunHide>();
        bool Holds(const RE::NiAVObject* a_branch, const RE::NiAVObject* a_node)
        {
            for (const RE::NiAVObject* n = a_node; n; n = n->parent) if (n == a_branch) return true;
            return false;
        }
        // Whether anything under a node is drawn: a shape, not only empty nodes.
        bool HoldsShapes(RE::NiAVObject* a_object)
        {
            if (a_object->IsGeometry()) return true;
            if (auto* const node = a_object->IsNode())
                for (auto& child : node->children) if (child && HoldsShapes(child.get())) return true;
            return false;
        }
        // [Reload] bBoltByShapeName: the first node of the gun's, not under a_skip, whose children are all shapes named as a bolt's
        // ("bolt" in the name, any case), at least one; null for none.
        RE::NiAVObject* BoltByShapeName(RE::NiAVObject* a_object, const RE::NiAVObject* a_skip)
        {
            auto* const node = a_object ? a_object->IsNode() : nullptr;
            if (!node || a_object == a_skip) return nullptr;
            bool all = !node->children.empty();
            for (auto& child : node->children) {
                std::string name = child && child->IsGeometry() ? std::string(child->name.c_str()) : std::string();
                std::ranges::transform(name, name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                if (name.find("bolt") == std::string::npos) { all = false; break; }
            }
            if (all) return a_object;
            for (auto& child : node->children)
                if (auto* const found = BoltByShapeName(child.get(), a_skip)) return found;
            return nullptr;
        }
        // [Reload] sBoltCompanionShapes: a shape's name has one of the words and none of the -words (any case).
        bool CompanionShape(std::string_view a_name, std::string_view a_words)
        {
            std::string name(a_name);
            std::ranges::transform(name, name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            bool any = false;
            while (!a_words.empty()) {
                const auto comma = a_words.find(',');
                std::string word(a_words.substr(0, comma));
                a_words.remove_prefix(comma == std::string_view::npos ? a_words.size() : comma + 1);
                std::erase_if(word, [](unsigned char c) { return std::isspace(c) != 0; });
                std::ranges::transform(word, word.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                const bool out = !word.empty() && word[0] == '-';
                if (out) word.erase(0, 1);
                if (word.empty() || name.find(word) == std::string::npos) continue;
                if (out) return false;
                any = true;
            }
            return any;
        }
        // [Reload] iBoltCompanions: the nodes named WeaponExtra... (the bones the gun's animations move) under a_object whose children are
        // all shapes named as sBoltCompanionShapes says, at least one, neither the bolt or the magazine nor holding or under either.
        void BoltCompanions(RE::NiAVObject* a_object, const RE::NiAVObject* a_bolt, const RE::NiAVObject* a_magazine, std::string_view a_words,
            std::vector<RE::NiAVObject*>& a_out)
        {
            auto* const node = a_object ? a_object->IsNode() : nullptr;
            if (!node || a_object == a_bolt || a_object == a_magazine) return;
            if (NameStarts(a_object->name.c_str(), "WeaponExtra") && !node->children.empty() && !Holds(a_object, a_bolt) && !Holds(a_object, a_magazine)) {
                bool all = true;
                for (auto& child : node->children)
                    if (!child || !child->IsGeometry() || !CompanionShape(child->name.c_str(), a_words)) { all = false; break; }
                if (all) { a_out.push_back(a_object); return; }
            }
            for (auto& child : node->children)
                if (child) BoltCompanions(child.get(), a_bolt, a_magazine, a_words, a_out);
        }
        void CullAllBut(RE::NiAVObject* a_object, const RE::NiAVObject* a_keep, std::vector<RE::NiPointer<RE::NiAVObject>>& a_culled)
        {
            if (a_object == a_keep) return;
            if (!Holds(a_object, a_keep)) {
                if (!a_object->GetAppCulled()) {
                    a_object->SetAppCulled(true);
                    a_culled.emplace_back(a_object);
                }
                return;
            }
            if (auto* const node = a_object->IsNode())
                for (auto& child : node->children) if (child) CullAllBut(child.get(), a_keep, a_culled);
        }
        void HideGun(RE::NiAVObject* a_gun, const RE::NiAVObject* a_magazine, bool a_hide)
        {
            if (!a_hide || g_gunHide.root.get() != a_gun) {   // shown again, or another gun: what was culled comes back
                for (auto& n : g_gunHide.culled) if (n) n->SetAppCulled(false);
                if (!g_gunHide.culled.empty()) REX::INFO("reload: learning by hand: the gun shown again ({} parts)", g_gunHide.culled.size());
                g_gunHide.culled.clear();
                g_gunHide.root.reset();
            }
            if (!a_hide || !a_gun || !a_magazine || g_gunHide.root) return;
            g_gunHide.root.reset(a_gun);
            CullAllBut(a_gun, a_magazine, g_gunHide.culled);
            REX::INFO("reload: learning by hand: the gun hidden but for its magazine ({} parts)", g_gunHide.culled.size());
        }

        // [Reload] bSingleRounds: a round in the hand that isn't the gun's, turned as it would sit in a gun held by that hand, so it points
        // ahead of it, its origin on the palm (fPalmUnits along the hand). a_onGun: its place on the gun.
        Xform HeldRound(const Xform& a_hand, const Xform& a_onGun)
        {
            const auto& s = GetSettings();
            Xform inHand = hands::Compose(hands::GunInHand(1 - s.gunHand), a_onGun);
            inHand.t = { s.reloadPalm, 0, 0 };
            // bLearnedHolds: the round's hold saved for this weapon, a turn about the round's origin and a move, in the hand's axes.
            const Xform learned = hands::RoundHold();
            inHand.r = m::Mul(learned.r, inHand.r);
            inHand.t = m::Add(inHand.t, learned.t);
            return hands::Compose(a_hand, inHand);
        }

        // bBreeches: an opener's turn about an axis of its own, as the game's own reload turns it: a_degrees as the node log's rows read it
        // (AxisTurn), and its origin moved a_shift in its own axes, as the .44's crane drifts.
        Xform TurnOf(const m::Vec3& a_axis, float a_degrees, const m::Vec3& a_shift = {})
        {
            Xform t;
            t.r = AxisTurn(a_axis, a_degrees);
            t.t = a_shift;
            return t;
        }

        // bBreeches: a load in the hand, as a round is held (HeldRound), then fBreechHeldUnits ahead along its rounds: at the palm the closed
        // hand hid it all but a bullet's tip (bx2). a_openerOnGun: the opener's place on the gun, whose turn it takes.
        Xform HeldLoad(const Xform& a_hand, const Xform& a_openerOnGun)
        {
            Xform where = HeldRound(a_hand, a_openerOnGun);
            where.t = m::Add(where.t, m::Scale(m::Mul(where.r, m::Vec3{ 0, GetSettings().reloadBreechHeldUnits, 0 }), where.s));
            return where;
        }

        // [Reload] bLearnBreeches: the gun's sBreech from NGVR-Weapons.ini, if it has one that reads, and how it opens from it.
        bool LearnedBreech(const std::string& a_key, BreechRecord& a_out)
        {
            std::string text;
            bool fromPatch = false;
            if (a_key.empty() || !hands::SavedBreech(a_key, text, &fromPatch)) return false;
            // A compatibility patch's sBreech gives way to the gun's sBreechWeapons entry, as the player's files win over a patch (Api.cpp).
            if (Opening listed; fromPatch && OpeningOf(GetSettings().reloadBreechWeapons, a_key, listed)) return false;
            if (ParseBreech(text, a_out)) return true;
            REX::WARN("reload: '{}': its sBreech in NGVR-Weapons.ini doesn't read: {}", a_key, text);
            return false;
        }
        Opening OpeningFrom(const BreechRecord& a_record)
        {
            Opening o;
            o.degrees = a_record.degrees;
            o.about = a_record.axis;
            o.shift = a_record.shift;
            const m::Vec3 a{ std::fabs(a_record.axis.x), std::fabs(a_record.axis.y), std::fabs(a_record.axis.z) };
            o.axis = a.x >= a.y && a.x >= a.z ? 0 : a.y >= a.z ? 1 : 2;
            return o;
        }

        // The transform from a_node's frame into a_stop's, a_stop being one of its parents.
        Xform ChainTo(const RE::NiAVObject* a_node, const RE::NiAVObject* a_stop)
        {
            Xform chain;
            for (const RE::NiAVObject* n = a_node; n && n != a_stop; n = n->parent) chain = hands::Compose(hands::ToXform(n->local), chain);
            return chain;
        }

        // A shape drawn as part of a held round: it, its local as the gun has it, and where it sits on the round's frame.
        struct RoundShape
        {
            RE::NiAVObject* node = nullptr;
            RE::NiTransform rest;
            Xform chain;
            // bBreeches: the load's chamber, where it sits on that chamber's frame (its middle), and whether it's a bullet (sBreechBulletShapes)
            int   chamber = 0;
            Xform inChamber;
            bool  bullet = false;
            bool  ejector = false;   // a learned sBreech's ejector is it or above it: pushed as the load's thrown out
        };

        // Every shape under a_node, a few levels down, each on a_top's frame.
        void CollectShapes(RE::NiAVObject* a_node, const RE::NiAVObject* a_top, std::vector<RoundShape>& a_out, int a_depth = 0)
        {
            if (!a_node || a_depth > 4) return;
            if (a_node->IsGeometry()) {
                a_out.push_back({ a_node, a_node->local, ChainTo(a_node, a_top) });
                return;
            }
            if (auto* const node = a_node->IsNode())
                for (auto& child : node->children) CollectShapes(child.get(), a_top, a_out, a_depth + 1);
        }

        // A tri shape's box in its own frame, from its vertices as the game keeps them on the CPU (ShapeLogic.h). Empty if they aren't
        // there.
        shape::Box ShapeBox(RE::BSTriShape* a_shape)
        {
            auto* rd = a_shape ? static_cast<RE::BSGraphics::TriShape*>(a_shape->rendererData) : nullptr;
            auto* vb = rd ? rd->vertexBuffer : nullptr;
            if (!vb || !vb->data || vb->invalidCpuData) return {};
            return shape::BoundsOf(static_cast<const std::uint8_t*>(vb->data), vb->dataSize, a_shape->numVertices, shape::LayoutOf(a_shape->vertexDesc.desc));
        }

        // [Reload] bMeasureShapes: the gun's parts as boxes in its frame, the held magazine's box in its own, from their meshes.
        struct Geometry
        {
            shape::Box              magazine;   // in WeaponMagazine's axes, about its origin
            std::vector<well::Box3> parts;      // in the weapon node's
            int                     fromBounds = 0;   // parts whose points couldn't be read, taken as the sphere round them
        };

        // Each part under a_root, a_skip's left out, as a box in a_frame's axes: round its shape's points in that shape's own axes, or, if
        // they can't be read, round its world bound.
        // a_also: more to leave out (bHideMagazineCopies' copies, gone with the magazine).
        void MeasureParts(RE::NiAVObject* a_root, const RE::NiAVObject* a_frame, const RE::NiAVObject* a_skip, Geometry& a_out,
            const std::vector<RE::NiAVObject*>* a_also = nullptr, int a_depth = 0)
        {
            if (!a_root || a_root == a_skip || a_depth > 16 || a_root->GetAppCulled()) return;
            if (a_also && std::ranges::find(*a_also, a_root) != a_also->end()) return;
            if (auto* node = a_root->IsNode()) {
                for (auto& child : node->children) MeasureParts(child.get(), a_frame, a_skip, a_out, a_also, a_depth + 1);
                return;
            }
            auto* shape = a_root->IsTriShape();
            if (!shape) return;
            const shape::Box own = shape->skinInstance ? shape::Box{} : ShapeBox(shape);
            if (!own.Empty()) {
                const Xform to = ChainTo(shape, a_frame);
                a_out.parts.push_back(well::BoxOf(own.lo, own.hi, to.r, to.t, to.s));
                return;
            }
            const auto& bound = shape->worldBound;
            if (!(bound.fRadius > 0)) return;
            const Xform toFrame = hands::Inverse(hands::ToXform(a_frame->world));
            const float r = bound.fRadius * toFrame.s;
            a_out.parts.push_back(well::BoxOf({ -r, -r, -r }, { r, r, r }, m::Mat3{},
                hands::Apply(toFrame, { bound.center.x, bound.center.y, bound.center.z })));
            ++a_out.fromBounds;
        }

        // The box round every point of the shapes under a_magazine, in its axes.
        void MeasureMagazine(RE::NiAVObject* a_root, const RE::NiAVObject* a_magazine, shape::Box& a_out, int a_depth = 0)
        {
            if (!a_root || a_depth > 16 || a_root->GetAppCulled()) return;
            if (auto* node = a_root->IsNode()) {
                for (auto& child : node->children) MeasureMagazine(child.get(), a_magazine, a_out, a_depth + 1);
                return;
            }
            auto* shape = a_root->IsTriShape();
            auto* rd = shape && !shape->skinInstance ? static_cast<RE::BSGraphics::TriShape*>(shape->rendererData) : nullptr;
            auto* vb = rd ? rd->vertexBuffer : nullptr;
            if (!vb || !vb->data || vb->invalidCpuData) return;
            const Xform to = ChainTo(shape, a_magazine);
            shape::Box own;
            shape::EachPosition(static_cast<const std::uint8_t*>(vb->data), vb->dataSize, shape->numVertices, shape::LayoutOf(shape->vertexDesc.desc),
                [&](const m::Vec3& a_p) { own.Add(hands::Apply(to, a_p)); });
            // [Reload] fMagazineShapeReachUnits: a shape wholly far from the magazine's node isn't the magazine (Combined Arms' M249's spent
            // belt links, 60 and 240 units away, m249w).
            const auto& s = GetSettings();
            if (s.reloadMagazineShapeReach > 0 && !own.Empty() && own.Nearest() > s.reloadMagazineShapeReach) {
                static int s_said = 0;
                if (s.reloadLog && s_said < 12) {
                    ++s_said;
                    REX::INFO("reload: the magazine's shape '{}' isn't measured: ({:.1f} {:.1f} {:.1f}) to ({:.1f} {:.1f} {:.1f}), {:.1f} units from its node at the nearest ([Reload] fMagazineShapeReachUnits)",
                        shape->name.c_str(), own.lo.x, own.lo.y, own.lo.z, own.hi.x, own.hi.y, own.hi.z, own.Nearest());
                }
                return;
            }
            a_out.Merge(own);
        }

        // Every point of the shapes under a_root, in a_part's axes, to a_out (Farthest: bHammerThumbStroke's spur).
        template <class Points>
        void MeasurePoints(RE::NiAVObject* a_root, const RE::NiAVObject* a_part, Points& a_out, int a_depth = 0)
        {
            if (!a_root || a_depth > 16 || a_root->GetAppCulled()) return;
            if (auto* node = a_root->IsNode()) {
                for (auto& child : node->children) MeasurePoints(child.get(), a_part, a_out, a_depth + 1);
                return;
            }
            auto* shape = a_root->IsTriShape();
            auto* rd = shape && !shape->skinInstance ? static_cast<RE::BSGraphics::TriShape*>(shape->rendererData) : nullptr;
            auto* vb = rd ? rd->vertexBuffer : nullptr;
            if (!vb || !vb->data || vb->invalidCpuData) return;
            const Xform to = ChainTo(shape, a_part);
            shape::EachPosition(static_cast<const std::uint8_t*>(vb->data), vb->dataSize, shape->numVertices, shape::LayoutOf(shape->vertexDesc.desc),
                [&](const m::Vec3& a_p) { a_out.Add(hands::Apply(to, a_p)); });
        }

        // [Reload] bBoltGrabAtHandle: every point of the shapes under a_root, in a_bolt's axes, for the one farthest from its line.
        void MeasureBoltHandle(RE::NiAVObject* a_root, const RE::NiAVObject* a_bolt, BoltHandle& a_out, int a_depth = 0)
        {
            if (!a_root || a_depth > 16 || a_root->GetAppCulled()) return;
            if (auto* node = a_root->IsNode()) {
                for (auto& child : node->children) MeasureBoltHandle(child.get(), a_bolt, a_out, a_depth + 1);
                return;
            }
            auto* shape = a_root->IsTriShape();
            auto* rd = shape && !shape->skinInstance ? static_cast<RE::BSGraphics::TriShape*>(shape->rendererData) : nullptr;
            auto* vb = rd ? rd->vertexBuffer : nullptr;
            if (!vb || !vb->data || vb->invalidCpuData) return;
            const Xform to = ChainTo(shape, a_bolt);
            shape::EachPosition(static_cast<const std::uint8_t*>(vb->data), vb->dataSize, shape->numVertices, shape::LayoutOf(shape->vertexDesc.desc),
                [&](const m::Vec3& a_p) { a_out.Add(hands::Apply(to, a_p)); });
        }

        // The middle of the shapes under a_node, on the frame a_chain carries a_node's into; its origin if they can't be read.
        m::Vec3 MiddleOnGun(RE::NiAVObject* a_node, const Xform& a_chain, shape::Box* a_box = nullptr)
        {
            shape::Box box;
            MeasureMagazine(a_node, a_node, box);
            if (a_box) *a_box = box;
            if (box.Empty()) return a_chain.t;
            return hands::Apply(a_chain, m::Scale(m::Add(box.lo, box.hi), 0.5f));
        }

        // Both, or none if either can't be had.
        std::shared_ptr<const Geometry> Measure(RE::NiAVObject* a_held, RE::NiAVObject* a_weaponNode, RE::NiAVObject* a_magazine, const Xform& a_seated, bool a_cell,
            const std::vector<RE::NiAVObject*>& a_copies)
        {
            auto out = std::make_shared<Geometry>();
            MeasureMagazine(a_magazine, a_magazine, out->magazine);
            MeasureParts(a_held, a_weaponNode, a_magazine, *out, &a_copies);
            const auto& mg = out->magazine;
            // bSeatClearsParts: on a cell's gun, the parts it overlaps seated go. A box magazine's seat is inside the grip and receiver, so
            // it would leave the 10mm 3 of its 7 parts (seatc3): those stay.
            if (GetSettings().reloadSeatClearsParts && a_cell && !mg.Empty()) {
                const well::Box3 seated = well::BoxOf(mg.lo, mg.hi, a_seated.r, a_seated.t, a_seated.s);
                std::vector<well::Box3> gone;
                for (const auto& b : out->parts) if (well::Overlap(seated, b)) gone.push_back(b);
                const auto dropped = well::DropSeatParts(out->parts, seated);
                REX::INFO("reload: bSeatClearsParts: {} of the gun's parts overlap the magazine seated, left out", dropped);
                for (const auto& b : gone) REX::INFO("reload:   left out: the part at ({:.2f} {:.2f} {:.2f}), half ({:.2f} {:.2f} {:.2f})", b.centre.x, b.centre.y, b.centre.z, b.half.x, b.half.y, b.half.z);
            }
            if (GetSettings().reloadLog) {
                if (!mg.Empty())
                    REX::INFO("reload: measured: the magazine ({:.2f} {:.2f} {:.2f}) to ({:.2f} {:.2f} {:.2f}) in its axes, {} points; the gun {} parts, {} from their bounds",
                        mg.lo.x, mg.lo.y, mg.lo.z, mg.hi.x, mg.hi.y, mg.hi.z, mg.points, out->parts.size(), out->fromBounds);
                for (const auto& b : out->parts) {
                    const auto& x = b.axes;
                    REX::INFO("reload:   part at ({:.2f} {:.2f} {:.2f}), half ({:.2f} {:.2f} {:.2f}), its z ({:.2f} {:.2f} {:.2f})", b.centre.x, b.centre.y, b.centre.z,
                        b.half.x, b.half.y, b.half.z, x.m[0][2], x.m[1][2], x.m[2][2]);
                }
            }
            if (mg.Empty() || out->parts.empty()) {
                REX::INFO("reload: the gun's shapes couldn't be measured ({} magazine points, {} parts): the capsules stand in", mg.points, out->parts.size());
                return nullptr;
            }
            return out;
        }

        // [Reload] bHideMagazineCopies: the parts of the gun, not its magazine or under it and not its bolt, that are copies of the magazine
        // where it sits (well::CopyOf), each the highest node all of whose shapes are, or a shape. a_toMagazine takes a_frame's axes into
        // the magazine's, and a_seated is the magazine's box in its axes.
        struct BoxIn
        {
            Xform      to;
            shape::Box box;
            void       Add(const m::Vec3& a_p) { box.Add(hands::Apply(to, a_p)); }
        };
        constexpr float kCopySlackUnits = 0.25f;
        void MagazineCopies(RE::NiAVObject* a_object, const RE::NiAVObject* a_frame, const RE::NiAVObject* a_magazine, const RE::NiAVObject* a_bolt, const Xform& a_toMagazine,
            const shape::Box& a_seated, std::vector<RE::NiAVObject*>& a_out, int a_depth = 0)
        {
            if (!a_object || a_object == a_magazine || a_object == a_bolt || a_depth > 16 || a_object->GetAppCulled()) return;
            if (!Holds(a_object, a_magazine) && !Holds(a_object, a_bolt)) {
                BoxIn in{ a_toMagazine, {} };
                MeasurePoints(a_object, a_frame, in);
                if (in.box.Empty()) return;   // nothing drawn under it
                if (well::CopyOf(in.box.lo, in.box.hi, a_seated.lo, a_seated.hi, kCopySlackUnits)) {
                    a_out.push_back(a_object);
                    return;
                }
            }
            if (auto* const node = a_object->IsNode())
                for (auto& child : node->children)
                    if (child) MagazineCopies(child.get(), a_frame, a_magazine, a_bolt, a_toMagazine, a_seated, a_out, a_depth + 1);
        }

        // [Reload] bWorkBolt: the bolt drawn back a_pull units and turned a_degrees, from a_rest, its place on the gun, in the gun's frame.
        // Turned about its own y as the game turns it: rows (c 0 -s) (0 1 0) (s 0 c), measured on the Hunting Rifle (bm1).
        Xform BoltDrawn(Xform a_rest, float a_pull, float a_degrees)
        {
            a_rest.t.y -= a_pull;   // +y is towards the muzzle
            if (a_degrees != 0) {
                const float a = m::Rad(a_degrees), c = std::cos(a), sn = std::sin(a);
                RE::NiTransform turn;
                turn.rotate.entry[0] = { c, 0, -sn, 0 };
                turn.rotate.entry[1] = { 0, 1, 0, 0 };
                turn.rotate.entry[2] = { sn, 0, c, 0 };
                a_rest.r = m::Mul(a_rest.r, hands::ToXform(turn).r);
            }
            return a_rest;
        }

        // Where a held magazine goes for these hands and this gun, all in one frame. a_onGun: its place on the gun.
        Xform HeldBy(const Xform& a_left, const Xform& a_right, const Xform& a_gun, const Xform& a_onGun)
        {
            const auto& s = GetSettings();
            if (s.reloadHeldInGrip) return HeldInGrip(a_left, a_onGun);
            // The old way: the gun's turn against the right hand, which a mirrored hand turns over, and its origin, its top, on the palm.
            Xform where = hands::Compose(a_left, hands::Compose(hands::Inverse(a_right), hands::Compose(a_gun, a_onGun)));
            where.t = hands::Apply(a_left, { s.reloadPalm, 0, 0 });
            where.t.z += s.reloadHeldLiftCm * kUnitsPerCm;
            return where;
        }

        // How far a magazine goes from seated until it's clear of the well's mouth: fMagazineLengthUnits, or measured, its whole length
        // along a_ownDown, the way it runs out (its origin can be anywhere in it), or from its bound. One answer for the collision and
        // the eject.
        float WellLength(float a_bound, const Geometry* a_geometry, const m::Vec3& a_ownDown)
        {
            const auto& s = GetSettings();
            if (s.reloadMagazineLength > 0) return s.reloadMagazineLength;
            if (a_geometry && s.reloadMeasureShapes && s.reloadCollide)
                return well::ExtentAlong(a_geometry->magazine.lo, a_geometry->magazine.hi, a_ownDown);
            return a_bound;
        }

        // [Reload] bPullOut: a magazine being pulled out of the well, put back up the line from where the hand would hold it by
        // well::PullBack, so it comes out from where it sat. a_held and a_gun in one frame, a_onGun on the gun's, a_ownDown in its own.
        Xform PulledBack(const Xform& a_held, const Xform& a_gun, const Xform& a_onGun, const m::Vec3& a_ownDown, float a_offset, float a_length)
        {
            if (a_offset == 0) return a_held;
            Xform inGun = hands::Compose(hands::Inverse(a_gun), a_held);
            const m::Vec3 down = m::Normalized(m::Mul(a_onGun.r, a_ownDown));
            const float along = m::Dot(m::Sub(inGun.t, a_onGun.t), down);
            inGun.t = m::Sub(inGun.t, m::Scale(down, well::PullBack(along, a_offset, a_length)));
            return hands::Compose(a_gun, inGun);
        }

        // sCellWeapons: the gun in hand is loaded with a cell, for AgainstGun on either thread (set by Discover).
        std::atomic<bool> g_cellGun{ false };
        std::atomic<float> g_wellMouth{ 0 };   // [Reload] sWellMouths: this gun's mouth, 0 = not listed

        // [Reload] bCollide: a held magazine against the gun (WellLogic.h). a_held and a_gun in one frame, a_onGun and a_line on the gun's.
        struct Against
        {
            Xform        where;
            well::Placed placed;
        };
        Against AgainstGun(const Xform& a_held, const Xform& a_gun, const Xform& a_onGun, const m::Vec3& a_ownDown, float a_length, const hands::WeaponLine& a_line,
            const well::Memory& a_last, const Geometry* a_geometry)
        {
            const auto& s = GetSettings();
            well::Gun g;
            g.top = a_onGun.t;
            g.ownDown = a_ownDown;
            g.down = m::Mul(a_onGun.r, a_ownDown);
            g.length = s.reloadMagazineLength > 0 ? s.reloadMagazineLength : a_length;
            g.barrel = a_line.any;
            g.barrelFrom = a_line.a;
            g.barrelTo = a_line.b;
            g.gripRadius = s.reloadGripRadius;
            g.barrelRadius = s.reloadGunRadius;
            g.magazineRadius = s.reloadMagazineRadius;
            const bool cell = g_cellGun.load();
            g.straightenRoll = s.reloadWellStraightensRoll && !cell;   // [Reload] bWellStraightensRoll: a box magazine, not a cell
            g.straightAtOnce = cell && s.reloadCellGoesInStraight;     // [Reload] bCellGoesInStraight
            g.fromAnySide = cell && s.reloadCellFromAnySide;           // [Reload] bCellFromAnySide
            g.catchRadius = cell && s.reloadCellCatch > 0 ? s.reloadCellCatch : s.reloadWellCatch;
            g.alignDegrees = cell && s.reloadCellAlignDegrees > 0 ? s.reloadCellAlignDegrees : s.reloadWellAlignDegrees;
            g.seatedTurn = a_onGun.r;
            if (a_geometry && s.reloadMeasureShapes) {
                const auto& mg = a_geometry->magazine;
                g.parts = a_geometry->parts.data();
                g.partCount = a_geometry->parts.size();
                g.magazineLo = mg.lo;
                g.magazineHi = mg.hi;
                // From seated to its top out of the mouth: its whole length, origin anywhere in it.
                g.length = WellLength(a_length, a_geometry, a_ownDown);
                g.gap = s.reloadCollideGap;
                g.step = std::clamp(std::min({ mg.Half().x, mg.Half().y, mg.Half().z }), 0.1f, 0.5f);
                g.letGo = s.reloadLetGoCm * kUnitsPerCm;
                // [Reload] bWellMouthAtParts: taken in from where the parts round its seat end, not from its whole length down.
                if (s.reloadWellMouthAtParts && !mg.Empty()) {
                    const well::Box3 seated = well::BoxOf(mg.lo, mg.hi, a_onGun.r, a_onGun.t, a_onGun.s);
                    g.mouth = well::MouthAtParts(g.parts, g.partCount, seated, g.top, g.down, mg.lo, mg.hi, a_ownDown, a_onGun.s);
                    static std::atomic<const Geometry*> s_said{ nullptr };
                    if (s.reloadLog && s_said.exchange(a_geometry) != a_geometry)
                        REX::INFO("reload: bWellMouthAtParts: the parts round the seat end {:.1f} down the well's line, its whole length {:.1f}: taken in from {:.1f}",
                            g.mouth, g.length, g.mouth > 0 ? std::min(g.mouth, g.length) : g.length);
                }
            }
            // [Reload] sWellMouths: this gun's well taken in from that far down its line (CollideTurned's cameUp): the Flamer's tank, on
            // the gun's side, is lowered onto the line 2.6 in front of its clip and slid back (its WPNReload.hkx), inside its length.
            if (const float mouth = g_wellMouth.load(); mouth > 0) {
                g.mouth = mouth;
                static std::atomic<float> s_said{ 0 };
                if (s.reloadLog && s_said.exchange(mouth) != mouth)
                    REX::INFO("reload: sWellMouths: taken in from {:.1f} down the well's line, its whole length {:.1f}", std::min(mouth, g.length), g.length);
            }
            Xform inGun = hands::Compose(hands::Inverse(a_gun), a_held);
            Against out;
            out.placed = well::CollideTurned(g, inGun.t, inGun.r, a_last);
            // bCellEitherEnd: held end for end, a cell is tried turned about its middle, and taken that way if that goes in.
            if (cell && s.reloadCellEitherEnd && !out.placed.inWell && m::Dot(m::Mul(inGun.r, a_ownDown), g.down) < 0) {
                const m::Vec3 middle = a_geometry && s.reloadMeasureShapes && !a_geometry->magazine.Empty() ? m::Scale(m::Add(a_geometry->magazine.lo, a_geometry->magazine.hi), 0.5f)
                                                                                                             : m::Scale(a_ownDown, 0.5f * g.length);
                Xform turned = inGun;
                well::EndForEnd(a_ownDown, middle, turned.r, turned.t);
                const well::Placed other = well::CollideTurned(g, turned.t, turned.r, a_last);
                if (other.inWell) {
                    out.placed = other;
                    inGun = turned;
                }
            }
            // bCellAnyRoll: a round cell (a tank or a core, sCellWeapons) looks the same at any roll about its length. Held at another,
            // it's tried at the well's roll, and with bCellEitherEnd either end of its length to the muzzle, and taken that way if that
            // goes in. The user's Flamer tank was turned 77 to 113 degrees from the well's line on every try (2026-11-22 23:35).
            static std::atomic<int> s_rolled{ 0 };
            int rolledNow = 0;
            if (cell && s.reloadCellAnyRoll && !out.placed.inWell && a_geometry && s.reloadMeasureShapes && !a_geometry->magazine.Empty()) {
                const auto& mg = a_geometry->magazine;
                if (const int round = well::RoundAxis(mg.lo, mg.hi, s.reloadCellRoundShare); round >= 0) {
                    const m::Vec3 axis = round == 0 ? m::Vec3{ 1, 0, 0 } : round == 1 ? m::Vec3{ 0, 1, 0 } : m::Vec3{ 0, 0, 1 };
                    Xform rolled = inGun;
                    if (well::RollToWell(axis, a_ownDown, m::Scale(m::Add(mg.lo, mg.hi), 0.5f), g.down, m::Mul(a_onGun.r, axis), s.reloadCellEitherEnd, rolled.r, rolled.t)) {
                        const well::Placed other = well::CollideTurned(g, rolled.t, rolled.r, a_last);
                        if (other.inWell) {
                            const m::Mat3 by = m::Mul(m::Transpose(inGun.r), rolled.r);
                            const float trace = by.m[0][0] + by.m[1][1] + by.m[2][2];
                            rolledNow = 1 + static_cast<int>(m::Deg(std::acos(std::clamp((trace - 1) * 0.5f, -1.0f, 1.0f))));
                            out.placed = other;
                            inGun = rolled;
                        }
                    }
                }
            }
            if (s.reloadLog && (s_rolled.exchange(rolledNow) == 0) != (rolledNow == 0))
                REX::INFO(rolledNow ? std::format("reload: bCellAnyRoll: the cell taken at the well's roll, turned {} degrees from how it's held", rolledNow - 1)
                                    : std::string("reload: bCellAnyRoll: the cell as it's held again"));
            Xform placed = inGun;
            placed.t = out.placed.top;
            placed.r = out.placed.placedTurn;
            out.where = hands::Compose(a_gun, placed);
            return out;
        }
        struct Wanted
        {
            std::uint32_t serial = 0;
            Shown         magazine = Shown::kInPlace;
            Xform         falling;    // in the world, or with fallingOnGun on the gun: still in the well, on its way out
            bool          fallingOnGun = false;
            float         pullOffset = 0;   // bPullOut: pulled from the well, PulledBack's offset (either way); 0 once it's out
            float         pull = 0;   // how far back the slide is, in units; a single-round gun's bolt too
            float         handlePull = 0;   // [Reload] sBoltHandleShapes: how far back the charging handle is, in units
            bool          slideHeld = false;   // the slide's in the hand
            float         lever = 0;  // bSingleRounds: how far the lever is swung down, 0 to 1
            bool          byHand = false;   // bWorkLever, bWorkBolt: the action's worked by hand, so its parts are drawn every frame and the
                                            // game's own cycling of them after a shot doesn't show
            float         boltDegrees = 0;  // bWorkBolt: how far the bolt's turned up about the barrel's line, the way the game turns it
            float         stroke = 0;       // bWorkLever: how far the wrist has the lever swung, 0 to 1 (LeverStroke)
            bool          boltHeld = false; // bWorkBolt: the bolt's in the left hand (BoltHeld)
            std::uint32_t boltShots = 0;    // bWorkBolt: g_boltShots, for fBoltLearnSeconds
            std::uint32_t inserts = 0;      // bShowGunRound: rounds in by hand on a sAmmoModelWeapons gun so far, whatever the gun
            bool          gunEmpty = false; // bHideEmptyGate: a sAmmoModelWeapons gun with nothing loaded
            float         breech = 0;       // bBreeches: how far the opener's turned, in degrees about breechAxis of its own (TurnOf); magazine is the load
            m::Vec3       breechAxis{ 0, 1, 0 };
            m::Vec3       breechShift;      // and how far its origin's moved
            // bBreeches, the load's shapes by their chamber (bit N for chamber N): which are in place in the gun, which falling, and which
            // one is in the hand (-1: the whole load, when magazine is kHeld). A load of them all sets every bit or none, as magazine has it.
            // fallingFromHand: the falling chamber is a shell let go of, framed by its own middle as it was held; else they fall together,
            // framed by the load's middle. chambersSpent: the chambers whose cases are spent, in place or thrown out, whose bullets
            // (sBreechBulletShapes) aren't drawn.
            std::uint8_t  chambersIn = 0xFF, chambersFalling = 0, chambersSpent = 0;
            int           chamberHeld = -1;
            bool          fallingFromHand = false;
            float         ejector = 0;   // how far a learned ejector's pushed out, 0 to 1 of its push
            // bHammers: the hammer drawn every frame, turned hammerDegrees x (1 - hammerShare) about hammerAxis (AxisTurn's) from its rest, so
            // the game's own thumbing of it after a shot doesn't show. hammerShots counts the shots: the render thread watches the game's fall
            // after each.
            bool          hammerByHand = false;
            float         hammerShare = 1;
            m::Vec3       hammerAxis{ 1, 0, 0 };
            float         hammerDegrees = 0;
            std::uint32_t hammerShots = 0;
            // sCrankWeapons: the crank drawn turned crankDegrees about crankAxis of its own from its rest, every frame, over the game's.
            float         crankDegrees = 0;
            m::Vec3       crankAxis{ 1, 0, 0 };
            // [Reload] bCoverOnEject: the cover drawn open as the eject button has it, not by the magazine.
            bool          coverOnEject = false;
            bool          coverOpen = false;
            // [Reload] sLatches: the latch drawn turned latchAngle (CrankTurn's) from its rest, as the off hand has it.
            bool          latchOn = false;
            float         latchAngle = 0;
            well::Memory  well;       // bCollide: where the game's thread last had the held magazine against the gun
        };

        std::mutex        g_mutex;
        Parts&             g_parts = Forever<Parts>();
        Wanted            g_wanted;
        std::atomic<bool> g_block{ false }, g_owns{ false }, g_loading{ false };
        std::atomic<bool> g_learnable{ false };          // bLearnBreeches: the gun's own reload is to be watched
        std::atomic<std::uint32_t> g_learnAsk{ 0 };      // a reload of it started: the render thread watches from its next frame
        std::atomic<int>  g_blocked{ 0 };

        // The game thread's.
        struct KeptGun
        {
            Kept         kept;
            RE::TESAmmo* ammo = nullptr;
            // bBreeches: how it was left: open or shut (a load in the hand goes back), its load in or out or about to fall, and the count
            // when it was last closed, which says what's spent in its chambers. -1: not a breech.
            BreechPhase  breechPhase = BreechPhase::Closed;
            bool         loadIn = true, ejectPending = false;
            int          loadedAtClose = -1;
        };
        // Kept per kind of gun, its ammo and its capacity: two copies of one gun built differently (the user's two Colt N99s, 30 November,
        // 14: a 12-round .40 S&W and a 24-round .357 SIG) each keep their own. Keyed by the gun alone, each put away took the other's place,
        // and the game filled the one drawn (22 to 24, 3 to 24).
        using KeptKey = std::tuple<std::uint32_t, std::uint32_t, int>;
        std::map<KeptKey, KeptGun> g_kept;
        Gun           g_gun;
        Tap           g_tap;
        Hold          g_hold;
        Slide         g_slide;
        Fall          g_fall;
        m::Mat3       g_fallTurn;          // a falling magazine's turn in the world, once it's out of the well
        // [Reload] bDropLands: the floor under the falling magazine, by a ray from its top down, and its turn as it landed and lying flat.
        float         g_dropFloor = 0;
        std::uint32_t g_dropLayer = 0;     // what the ray hit, a COL_LAYER; 0xFFFFFFFF: nothing, the player's feet taken
        m::Mat3       g_landFrom, g_landTo;
        float         g_pullOffset = 0;    // bPullOut: PulledBack's offset while a pulled magazine is still in the well
        bool          g_pulling = false;   // bPullOut: a magazine taken from the gun that hasn't left the well yet, so it doesn't seat again
        std::uint32_t g_serial = 0, g_form = 0;
        std::vector<std::string> g_graphEvents;   // [Reload] sGraphEvents: this gun's, told to its own graph after a seat by hand
        RE::TESAmmo*  g_ammo = nullptr;
        int           g_capacity = 0;
        KeptKey KeptKeyNow() { return { g_form, g_ammo ? g_ammo->GetFormID() : 0u, g_capacity }; }
        bool          g_manual = false;
        bool          g_single = false;    // bSingleRounds: this gun is loaded a round at a time
        // [Reload] bCoverOnEject: this one-round gun's cover (sCovers) is opened and shut by the eject button, and is open now.
        bool          g_coverOnEject = false;
        bool          g_coverOpen = false;
        // bCoverOnEject: the cover listed was found on the gun's model (the render thread's measure), so a misnamed one can't keep a round out.
        std::atomic<bool> g_coverSeen{ false };
        // [Reload] sLatches: the latch in the off hand or not, how far it's turned from shut (CrankTurn's sense about its axis), and the hand's
        // angle round its hinge last frame.
        struct LatchState { bool held = false; float angle = 0, prev = 0; std::uint32_t serial = 0; };
        LatchState    g_latch;
        bool          g_latchOn = false;
        bool          g_extraRound = true;   // bExtraRoundInChamber, unless the gun's ammo is on sNoExtraRoundAmmo
        bool          g_cell = false;      // sCellWeapons: its magazine is a cell with no chamber
        bool          g_gameCount = false; // sGameCountWeapons: a cell whose seated count is the game's own reload's (a fusion core's charge)
        int           g_gameKept = -1;     // sGameCountWeapons: the count as the core came out, given back as it's seated
        bool          g_ammoModel = false; // sAmmoModelWeapons: single rounds of the ammo's model, ready as each goes in
        bool          g_nearGun = false;   // sGateNearGun: its round goes in within fGateCm of anywhere on the gun
        float         g_gateCm = 0;        // sGateCmWeapons: this gun's fGateCm, 0 = fGateCm's
        bool          g_ammoWhole = false; // sAmmoModelWeapons' "all": the one in the hand is as many as there's room for
        std::uint32_t g_ammoInserts = 0;   // bShowGunRound: rounds in by hand on a sAmmoModelWeapons gun so far, for PoseParts
        bool          g_pump = false;      // [Reload] bWorkPump: a pump gun, its forend drawn back by the off hand after every shot
        // bWorkPump: the pump gun in the hand, for the graph's thread, and its pump sounds' names (sPumpHeldSounds) as its own graph plays them,
        // the first heard first: back, then forward. Under g_pumpMutex.
        std::atomic<bool> g_pumpGunNow{ false };
        std::mutex        g_pumpMutex;
        std::vector<std::string> g_pumpSounds;
        bool          g_boltFed = false;   // sBoltFedWeapons: ...through its open bolt, which bWorkBolt works, not a lever
        // bBreeches: this gun opens to load (sBreechWeapons), how, and where it is.
        bool          g_breech = false;
        Opening       g_opening;
        Breech        g_breechState;
        Flick         g_flick;
        Flick         g_coverFlick;   // [Reload] bCoverFlickShuts
        float         g_breechShare = 0;       // how far open, 0 to 1
        bool          g_loadIn = true;         // the gun shows a load in it, spent or live
        bool          g_ejectPending = false;  // opened with a load in: it falls out once the opener's all the way open
        std::uint32_t g_breechFor = 0;         // the serial the state above is for
        int           g_breechLast = 0;        // the count on the last frame
        float         g_breechSettle = 0;
        // bBreechChambers: this gun's load is in separate chambers, one a round, loaded one a push (ChambersNow); the count when it was last
        // closed; and what's falling: the chambers thrown out together as it opened, their cases, or the one shell let go of from the hand.
        bool          g_perChamber = false;
        int           g_loadedAtClose = 0;
        std::uint8_t  g_fallChambers = 0xFF;
        int           g_fallChamber = -1;      // the shell let go of, framed by its own middle as it was held; -1: thrown out together
        bool          g_openedSpent = false;   // a load of them all opened with no live round in it: what's thrown out is cases
        float         g_ejectorAge = -1;       // seconds since the load was thrown out, for the ejector's push; -1: not pushing
        Sounds        g_sounds;
        std::uint32_t g_soundTake = 0;
        bool          g_gripWas = false, g_gripFromHeld = false, g_latched = false;
        float         g_zeroed = 0;
        float         g_gripAge = 1000, g_slideGrabAt = 0, g_settle = 0, g_guide = 0, g_logClock = 0;
        int           g_said = -1;

        RE::BGSEquipIndex EquipIndex() { return equipped::GunIndex(); }   // what the game's own fire and reload paths pass

        // The gun in the hand, as the player's process has it.
        struct Equipped
        {
            RE::TESObjectWEAP*               form = nullptr;
            RE::TESObjectWEAP::InstanceData* instance = nullptr;
        };
        Equipped EquippedGun(RE::PlayerCharacter* a_player)
        {
            const auto w = equipped::InHand(a_player);
            return { w.form, w.instance };
        }

        // The equipped gun as plugin|id, as NGVR-Weapons.ini and the [Reload] lists of guns name it; empty if there's none.
        std::string KeyOf(const RE::TESObjectWEAP* a_form) { return hands::FormKey(a_form); }

        // As the game plays a weapon's dry fire: 0x1408288e0.
        void Play(RE::BGSSoundDescriptorForm* a_sound)
        {
            auto* const audio = RE::BSAudioManager::GetSingleton();
            if (!a_sound || !audio) return;
            RE::BSSoundHandle handle;
            const bool played = audio->GetSoundHandle(handle, a_sound, 0.0f, 0x10, nullptr) && handle.Play();
            if (GetSettings().reloadLog) REX::INFO("reload: sound {:X}: {}", a_sound->GetFormID(), played ? "playing" : "failed");
        }

        // [Reload] bBoltHoldsShot: the game's own casing for the gun in the hand, as its EjectShellCasing animation event throws one. The
        // event's handler (0x140e01390) reads the equipped instance and calls this (0x140476060, ID 2198917) with the actor, that instance
        // and the equip index: the ammo's casing model (AMMO NAM1, the .308's Casing308.nif) thrown from the gun.
        void EjectCasing(RE::PlayerCharacter* a_player)
        {
            const auto equipped = EquippedGun(a_player);
            if (!equipped.form) return;
            const RE::BGSObjectInstanceT<RE::TESObjectWEAP> instance{ equipped.form, equipped.instance };
            using Eject_t = void(RE::Actor*, const void*, std::uint32_t);
            static REL::Relocation<Eject_t*> s_eject{ REL::ID{ 2198917 } };
            s_eject(a_player, std::addressof(instance), EquipIndex().index);
            if (GetSettings().reloadLog) REX::INFO("reload: the shot's case thrown out as the bolt came back, the game's own casing ([Reload] bBoltHoldsShot)");
        }

        // [Reload] sSounds and sGunSounds: a sound named plugin|id, as the game has it in this load order.
        std::uint32_t LookupSound(std::string_view a_plugin, std::uint32_t a_id, void*)
        {
            auto* const handler = RE::TESDataHandler::GetSingleton();
            auto* const sound = handler ? handler->LookupForm<RE::BGSSoundDescriptorForm>(a_id & 0xFFFFFF, a_plugin) : nullptr;
            if (!sound) REX::WARN("reload: no sound {}|{:06X} in the game: that place keeps its default", a_plugin, a_id);
            return sound ? sound->GetFormID() : 0;
        }

        void Play(std::uint32_t a_form)
        {
            if (a_form == 0 || a_form == kUnset) return;
            auto* const sound = RE::TESForm::GetFormByID<RE::BGSSoundDescriptorForm>(a_form);
            if (!sound) { REX::WARN("reload: {:X} isn't a sound", a_form); return; }
            Play(sound);
        }

        // a_role: 1 the gun's hand, 0 the one that takes magazines; left-handed ([Hands] bLeftHanded) they're the other way round.
        void Pulse(int a_role, float a_share)
        {
            const auto& s = GetSettings();
            if (!s.reloadHaptics) return;
            if (auto* const headset = GetHeadset()) headset->Haptic(a_role == 1 ? s.gunHand : 1 - s.gunHand, s.reloadHapticSeconds, std::clamp(s.reloadHapticStrength * a_share, 0.0f, 1.0f));
        }

        // There's something for the activate button to do: what the game's own activate reads (0x1409942b0, in DoAction and ReadyWeaponHandler).
        // [Reload] bLoseDropped: a magazine's rounds out of the inventory as it leaves the gun or the shoulder, and back as it's seated,
        // stowed or put away with the gun. Through the player's own RemoveItem and AddObjectToContainer, TESObjectREFR's slots 0x6D and
        // 0x7A: 0x140500ba0 (ID 2200919, and that slot of TESObjectREFR's vtable 0x1424a4c28 in the exe) and 0x140509580 (that slot), each
        // overridden by PlayerCharacter (vtable 0x14256c938): 0x140c9acd0 reads the items at +0x18 and the form at +0x20 of the data, as
        // CommonLibF4's RemoveItemData has them; 0x140c7aa20 takes the form, the extra data, the count and the old container, and for the
        // equipped gun's ammo calls on with the equip index (decompiled).
        // [Reload] bQuietRounds: no "removed" or "added" on the HUD. The game's own scope for it, PlayerCharacter::
        // ScopedInventoryChangeMessageContext (ID 2233292, 0x140d80440, and 2233293 to end it; CommonLibF4 has both): it counts up a
        // thread-local at +0x8d4 that the HUD's handler of the change (ID 2220747, 0x1409d8940) reads first and returns on (decompiled).
        // The game wraps its own quiet changes the same way, the message silenced and the sound not.
        void TakeRounds(RE::PlayerCharacter* a_player, int a_count)
        {
            if (a_count <= 0 || !g_ammo) return;
            const RE::PlayerCharacter::ScopedInventoryChangeMessageContext quiet{ GetSettings().reloadQuietRounds, false };
            RE::TESObjectREFR::RemoveItemData data{ g_ammo, a_count };
            a_player->RemoveItem(data);
        }
        void GiveRounds(RE::PlayerCharacter* a_player, int a_count)
        {
            if (a_count <= 0 || !g_ammo) return;
            const RE::PlayerCharacter::ScopedInventoryChangeMessageContext quiet{ GetSettings().reloadQuietRounds, false };
            a_player->AddObjectToContainer(g_ammo, nullptr, a_count, nullptr, RE::ITEM_REMOVE_REASON::kNone);
        }
        // A gun leaving the hand with its magazine out: what was taken for it goes back, as if stowed, in the gun's own ammo. Not while a
        // save loads: the inventory is the save's then.
        void ReturnRounds(const char* a_why)
        {
            auto* const player = RE::PlayerCharacter::GetSingleton();
            if (g_gun.taken > 0 && player && !g_loading) {
                const int before = g_ammo ? static_cast<int>(player->GetInventoryObjectCount(g_ammo)) : 0;
                GiveRounds(player, g_gun.taken);
                REX::INFO("reload: {}: the {} put back, carried {} to {}", a_why,
                    g_gun.single ? std::string("round in the hand") : std::format("{} rounds in the magazine out of it", g_gun.taken), before,
                    g_ammo ? static_cast<int>(player->GetInventoryObjectCount(g_ammo)) : 0);
            }
            g_gun.taken = 0;
        }

        bool SomethingToActivate()
        {
            using Fn = std::uint32_t*(void*, std::uint32_t*);
            static REL::Relocation<Fn*>    s_target{ REL::ID{ 2219544 } };
            static REL::Relocation<void**> s_caster{ REL::ID{ 4797738 } };
            if (!*s_caster) return false;
            RE::ObjectRefHandle handle;
            s_target(*s_caster, reinterpret_cast<std::uint32_t*>(&handle));
            const auto ref = handle.get();
            if (!ref) return false;
            // [Reload] bEjectAtEnemies: a living enemy isn't something to activate: the game's activate does nothing there (ejh2: two
            // presses on a hostile raider, nothing). The AUG's eject went to the game twice, aimed at the test cell's raider 60 units off,
            // and the third press ejected only once the line was off it (the user's play test of 4 December, 12:36:13.985 to 12:36:15.346);
            // that raider is neutral, so the game offered Talk and still has the press. Sneaking it's left to the game, for a pocket to pick.
            if (GetSettings().reloadEjectAtEnemies && ref->IsActor() && !ref->IsDead(false)) {
                auto* player = RE::PlayerCharacter::GetSingleton();
                auto* actor = static_cast<RE::Actor*>(ref.get());
                if (player && actor != player && !player->IsSneaking() && actor->GetHostileToActor(player)) {
                    static RE::TESFormID s_said = 0;
                    if (s_said != ref->GetFormID() && GetSettings().reloadLog) {
                        s_said = ref->GetFormID();
                        REX::INFO("reload: the game's pick meets {:08X}, an enemy: nothing to activate ([Reload] bEjectAtEnemies)", ref->GetFormID());
                    }
                    return false;
                }
            }
            return true;
        }

        void Publish(Wanted a_wanted)
        {
            a_wanted.serial = g_serial;
            a_wanted.inserts = g_ammoInserts;
            a_wanted.coverOnEject = g_coverOnEject;
            a_wanted.coverOpen = g_coverOnEject && g_coverOpen;
            a_wanted.latchOn = g_latchOn;
            a_wanted.latchAngle = g_latch.angle;
            std::scoped_lock l(g_mutex);
            g_wanted = a_wanted;
        }

        // What the gun in hand holds now, as it's kept as it's put away: false for a gun the game reloads itself, or one not yet known.
        bool KeptNow(KeptGun& a_out)
        {
            if (!g_manual || !g_serial) return false;
            KeptGun kept;
            kept.ammo = g_ammo;
            if (g_crank) {
                if (g_crankFor != g_serial) return false;
                kept.kept.count = g_crankLast;
            } else if (g_breech) {
                if (g_breechFor != g_serial) return false;
                kept.kept.count = g_breechLast;
                kept.breechPhase = g_breechState.phase == BreechPhase::Closed ? BreechPhase::Closed : BreechPhase::Open;
                kept.loadIn = g_loadIn;
                kept.ejectPending = g_ejectPending;
                kept.loadedAtClose = g_loadedAtClose;
            } else if (g_gun.weapon == g_serial) kept.kept = Keep(g_gun);
            else return false;
            a_out = kept;
            return true;
        }

        void KeepGun()
        {
            KeptGun kept;
            if (!GetSettings().reloadKeepCount || !KeptNow(kept)) return;
            g_kept[KeptKeyNow()] = kept;
            if (!GetSettings().reloadLog) return;
            if (g_crank) REX::INFO("reload: kept as it's put away: {} charged", kept.kept.count);
            else if (g_breech)
                REX::INFO("reload: kept as it's put away: {}, {} loaded, the load {}, closed with {}", kept.breechPhase == BreechPhase::Open ? "open" : "shut", kept.kept.count,
                    kept.ejectPending ? "about to fall" : kept.loadIn ? "in" : "out", kept.loadedAtClose);
        }

        // The API's QueueGunMod (Loads of Ammo's ammo kinds): a weapon mod waiting for its gun's load, one per kind of gun; and the one
        // sent to be made, with what the gun held, put back as the re-equip that makes it brings the gun back (the user's play test of
        // 30 November, 8: "eject and stow the magazine, the next one drawn holds the new ammo"). Made at once, a mod change re-equips the
        // gun and the game loads it full of the new kind, the magazine back in (b47p1: the 10mm's count 0 to 12 as it came back).
        struct QueuedMod
        {
            std::uint32_t mod = 0;
            bool          attach = true;
        };
        // A magazine dropped from the gun as the change is made: still drawn falling or lying where it fell, through the re-equip.
        struct KeptFall
        {
            Fall          fall;
            m::Mat3       turn, landFrom, landTo;
            float         floor = 0;
            std::uint32_t layer = 0;
        };
        struct SentMod
        {
            std::uint32_t form = 0, mod = 0;
            bool          haveKept = false, failed = false;
            KeptGun       kept;
            KeptFall      fall;
            float         age = 0;
        };
        std::mutex                                   g_queueMutex;
        std::unordered_map<std::uint32_t, QueuedMod> g_queuedMods;   // by the gun's form; under g_queueMutex
        SentMod                                      g_sentMod;      // under g_queueMutex
        float                                        g_queueReadyFor = 0;   // the game thread's: how long the gun's been as its mod waits for
        float                                        g_unmeasuredFor = 0;   // the game thread's: a gun drawn whose parts aren't measured
        std::atomic<std::uint32_t>                   g_modWaitsGun{ 0 };    // the gun in hand's form and what its queued mod would wait for, for QueueGunMod's line
        std::atomic<std::uint8_t>                    g_modWaitsNow{ 0 };
        constexpr float                              kQueuedModStill = 0.4f;   // seconds the gun's been as its mod waits for before it's made
        constexpr float                              kQueuedModSentSeconds = 3.0f;

        const char* ModWaitsSaid(ModWaits a_waits)
        {
            switch (a_waits) {
            case ModWaits::Empty: return "once it's empty";
            case ModWaits::MagazineOut: return "once its magazine's out and stowed or dropped";
            default: return "now";
            }
        }

        // The game thread's: a_mod sent to be made on a_form, the gun in hand, from F4SE's task queue as NGVR's other mod changes are.
        void SendQueuedMod(std::uint32_t a_form, QueuedMod a_mod, const KeptGun* a_kept, const char* a_why)
        {
            {
                std::scoped_lock l(g_queueMutex);
                g_queuedMods.erase(a_form);
                if (a_kept) g_sentMod = { a_form, a_mod.mod, true, false, *a_kept, { g_fall, g_fallTurn, g_landFrom, g_landTo, g_dropFloor, g_dropLayer }, 0 };   // its load put back as it comes again (TakeSentKept)
            }
            if (GetSettings().reloadLog)
                REX::INFO("reload: the queued mod {:08X} for {:08X} sent to be made: {}{}", a_mod.mod, a_form, a_why,
                    a_kept ? std::format("; the gun kept as it is: {} loaded, magazine {}, chambered {}", a_kept->kept.count, a_kept->kept.phase == Phase::In ? "in" : "out",
                                 a_kept->kept.chambered)
                           : std::string());
            auto* const task = F4SE::GetTaskInterface();
            if (!task) {
                std::scoped_lock l(g_queueMutex);
                g_sentMod.failed = true;
                return;
            }
            task->AddTask([a_form, a_mod] {
                auto* const form = RE::TESForm::GetFormByID(a_mod.mod);
                const auto result = gunmods::Change(form ? form->As<RE::BGSMod::Attachment::Mod>() : nullptr, a_mod.attach);
                REX::INFO("reload: the queued mod {:08X} for {:08X} {}: {}", a_mod.mod, a_form, result.done ? "made" : "not made", result.why);
                if (!result.done) {
                    std::scoped_lock l(g_queueMutex);
                    if (g_sentMod.form == a_form) g_sentMod.failed = true;
                }
            });
        }

        // The game thread's, each frame with a gun out and measured: a queued mod for it made once the gun's as it waits for.
        void UpdateQueuedMod(RE::PlayerCharacter* a_player, float a_dt)
        {
            const auto& s = GetSettings();
            const ModWaits waits = s.reloadQueuedModsWait ? ModWaitsFor(g_manual, g_crank || g_breech || g_single) : ModWaits::Now;
            g_modWaitsNow = static_cast<std::uint8_t>(waits);
            g_modWaitsGun = g_form;
            QueuedMod queued;
            {
                std::scoped_lock l(g_queueMutex);
                if (g_sentMod.form) {
                    g_queueReadyFor = 0;
                    return;
                }
                const auto found = g_form ? g_queuedMods.find(g_form) : g_queuedMods.end();
                if (found == g_queuedMods.end()) {
                    g_queueReadyFor = 0;
                    return;
                }
                queued = found->second;
            }
            const int count = static_cast<int>(a_player->GetCurrentAmmoCount(EquipIndex()));
            const bool magazineGun = !g_crank && !g_breech && g_gun.weapon == g_serial;
            const bool can = QueuedModCanBeMade(waits, magazineGun ? g_gun.phase : Phase::In, g_fall.active && !g_fall.free, count);
            g_queueReadyFor = can ? g_queueReadyFor + a_dt : 0;
            // An empty gun waits a moment (a round may be on its way in); a magazine out of the gun and the hands is made at once, as the
            // hand's next take at the shoulder waits for it (QueuedModHoldsTake).
            if (!can || (waits == ModWaits::Empty && g_queueReadyFor < kQueuedModStill)) return;
            g_queueReadyFor = 0;
            KeptGun kept;
            const bool keep = waits != ModWaits::Now && KeptNow(kept);
            SendQueuedMod(g_form, queued, keep ? &kept : nullptr, waits == ModWaits::Now ? "the game reloads this gun itself" :
                                                             waits == ModWaits::Empty ? "it's empty" : "its magazine's out of it and of the hands");
        }

        // The game thread's: a magazine gun with its magazine out whose queued mod is still to be made, or made and not yet back as a new
        // gun. The left grip is kept from its take at the shoulder meanwhile, so the magazine it takes is the new kind's: a grip still
        // held as the gun comes back takes then (a few frames on).
        bool QueuedModHoldsTake()
        {
            if (!GetSettings().reloadQueuedModsWait || !g_manual || g_crank || g_breech || g_single || g_gun.weapon != g_serial || g_gun.phase != Phase::Out)
                return false;
            std::scoped_lock l(g_queueMutex);
            if (g_sentMod.form) return g_sentMod.form == g_form && !g_sentMod.failed;
            return g_form && g_queuedMods.contains(g_form);
        }

        // Each frame: a sent mod's wait for its gun to come back, given up after a while or as the change fails.
        void AgeSentMod(float a_dt)
        {
            std::scoped_lock l(g_queueMutex);
            if (!g_sentMod.form) return;
            g_sentMod.age += a_dt;
            if (!g_sentMod.failed && g_sentMod.age <= kQueuedModSentSeconds) return;
            REX::INFO("reload: the queued mod {:08X} for {:08X} {}: the gun's load is as the game leaves it", g_sentMod.mod, g_sentMod.form,
                g_sentMod.failed ? "wasn't made" : "made, but the gun never came back as a new one");
            g_sentMod = {};
        }

        // A queued mod for a gun drawn whose parts aren't measured (so NGVR doesn't know how it loads): made after a while, as for a gun the
        // game reloads itself.
        void UnmeasuredQueuedMod(RE::PlayerCharacter* a_player, float a_dt)
        {
            g_unmeasuredFor += a_dt;
            if (g_unmeasuredFor < 2.0f) return;
            const auto gun = equipped::InHand(a_player);
            if (!gun) return;
            const std::uint32_t form = gun.form->GetFormID();
            QueuedMod queued;
            {
                std::scoped_lock l(g_queueMutex);
                const auto found = g_sentMod.form ? g_queuedMods.end() : g_queuedMods.find(form);
                if (found == g_queuedMods.end()) return;
                queued = found->second;
            }
            g_unmeasuredFor = 0;
            SendQueuedMod(form, queued, nullptr, "the gun's parts aren't measured");
        }

        // A gun back as a new one, drawn after its queued mod was made: what it held then, to put back whatever its ammo now.
        bool TakeSentKept(std::uint32_t a_form, KeptGun& a_out, KeptFall* a_fall = nullptr)
        {
            std::scoped_lock l(g_queueMutex);
            if (!g_sentMod.form || g_sentMod.form != a_form) return false;
            const bool have = g_sentMod.haveKept && !g_sentMod.failed;
            if (have) a_out = g_sentMod.kept;
            if (have && a_fall) {
                *a_fall = g_sentMod.fall;
                a_fall->fall.age += g_sentMod.age;   // the time it took to come back: a dropped magazine still goes after fDropSeconds
            }
            g_sentMod = {};
            return have;
        }

        void Forget()
        {
            KeepGun();
            ReturnRounds("gun put away");
            if (g_serial && GetSettings().reloadLog) REX::INFO("reload: gun put away");
            g_serial = 0;
            g_form = 0;
            g_ammo = nullptr;
            g_extraRound = GetSettings().reloadExtraRound;
            g_learnable = false;
            g_manual = false;
            g_single = false;
            g_coverOnEject = g_coverOpen = false;
            g_latchOn = false;
            g_latch = {};
            g_cell = false;
            g_cellGun = false;
            g_wellMouth = 0;
            g_crank = false;
            g_gameCount = false;
            g_gameKept = -1;
            g_ammoModel = false;
            g_nearGun = false;
            g_gateCm = 0;
            g_boltFed = false;
            g_pump = false;
            g_pumpGunNow = false;
            { std::scoped_lock l(g_pumpMutex); g_pumpSounds.clear(); }
            g_breech = false;
            g_breechState = {};
            g_flick = {};
            g_coverFlick = {};
            g_breechShare = 0;
            g_loadIn = true;
            g_ejectPending = false;
            g_breechFor = 0;
            g_breechSettle = 0;
            g_nearEnough = false;
            g_perChamber = false;
            g_loadedAtClose = 0;
            g_fallChambers = 0xFF;
            g_fallChamber = -1;
            g_openedSpent = false;
            g_ejectorAge = -1;
            g_hammer = {};
            g_hammerGun = false;
            g_hammerShots = 0;
            g_slide = {};
            g_lever = {};
            g_bolt = {};
            g_bolting = false;
            g_holdShot = false;
            g_spentCase = false;
            g_withholdTrigger = false;
            g_ownsTrigger = false;
            g_fall = {};
            g_tap = {};
            g_hold = {};
            g_pullOffset = 0;
            g_pulling = false;
            g_block = false;
            g_owns = false;
            g_latched = false;
            Update(g_gun, Frame{});
            Publish({});
        }

        void Discover(RE::PlayerCharacter* a_player, const Parts& a_parts)
        {
            const auto& s = GetSettings();
            KeepGun();
            ReturnRounds("another gun");
            g_serial = a_parts.serial;
            const auto equipped = EquippedGun(a_player);
            g_form = equipped.form ? equipped.form->GetFormID() : 0;
            g_capacity = equipped.instance ? equipped.instance->ammoCapacity : 0;
            g_ammo = a_player->GetCurrentAmmo(EquipIndex());
            if (!g_ammo && equipped.instance) g_ammo = equipped.instance->ammo;
            const std::string key = KeyOf(equipped.form);   // plugin|id, as NGVR-Weapons.ini has it
            // [Reload] sCapacities: the Flare Gun holds 0 by the game's data, which leaves it to the game's own reload. A revolver holds
            // a round a chamber, where WE2's rechambering scales its capacity (the Colt Python's .38 Special 6 to 7). Not over the 0 a mod
            // gives (the legendary Never Ending: CapacityWith).
            if (const int listed = CapacityOf(s.reloadCapacities, key); listed > 0) {
                const int base = equipped.form ? static_cast<int>(equipped.form->weaponData.ammoCapacity) : 0;
                const int capacity = CapacityWith(listed, equipped.instance ? g_capacity : base, base);   // no instance, no mod's 0
                if (capacity == listed) REX::INFO("reload: '{}': holds {} by sCapacities, where the game says {}", key, capacity, g_capacity);
                else REX::INFO("reload: '{}': sCapacities says {}, but a mod made it hold 0 where its record holds {} (unlimited): left to the game", key, listed, base);
                g_capacity = capacity;
            }
            g_graphEvents.clear();
            GraphEventsOf(s.reloadGraphEvents, key, g_graphEvents);
            const bool listed = OnKeys(s.reloadSingleWeapons, key);
            // sBoltFedWeapons: the bolt is how they're opened to load, so they need bWorkBolt too.
            const bool boltListed = OnKeys(s.reloadBoltFedWeapons, key);
            g_boltFed = s.reloadSingleRounds && s.reloadWorkBolt && a_parts.boltFed && !a_parts.complete && boltListed;
            // sAmmoModelWeapons: single rounds with no lever, listed there rather than on sSingleWeapons.
            g_ammoModel = s.reloadSingleRounds && a_parts.ammoModel && !a_parts.complete && !g_boltFed;
            g_ammoWhole = g_ammoModel && a_parts.ammoWhole;
            // bWorkPump: a pump gun's parts were found only with it on and the gun on sPumpWeapons; bSingleRounds needn't be on. The
            // stroke is two hands' ([Hands] bTwoHand): without them the gun keeps the game's reload, else it'd fire once and only click.
            g_pump = a_parts.pump && !a_parts.complete && s.twoHand;
            g_single = (s.reloadSingleRounds && a_parts.single && !a_parts.complete && (listed || g_ammoModel)) || g_boltFed || g_pump;
            // A learned sBreech, or sBreechWeapons: opened to load, by how its opener turns.
            Opening opening;
            BreechRecord record;
            // A gun listed on sAmmoModelWeapons keeps that way over a learned sBreech: the listing is the user's, the learning NGVR's own.
            // The Prototype Railway Rifle, off the user's list, was watched through the game's reload and learned its lid as an opener;
            // listed after, the learned breech still took it (prt1, batch-1895; the user's play test of 30 November, answer 45).
            const bool learnedAny = LearnedBreech(key, record);
            const bool learned = learnedAny && !g_ammoModel;
            if (learnedAny && !learned) REX::INFO("reload: '{}': its learned sBreech left aside: it's on sAmmoModelWeapons", key);
            if (learned) opening = OpeningFrom(record);
            const bool breechListed = learned || OpeningOf(s.reloadBreechWeapons, key, opening);
            g_breech = s.reloadBreeches && a_parts.breech && !a_parts.complete && breechListed;
            g_opening = opening;
            if (g_breech) g_single = g_boltFed = g_ammoModel = g_pump = false;
            // sCrankWeapons: charged by its crank, with nothing to load.
            g_crank = a_parts.crank && !a_parts.complete && !g_single && !g_breech;
            g_manual = s.reloadEnabled && (a_parts.complete || g_single || g_breech || g_crank) && g_capacity > 0 && g_ammo && Manual(s.reloadWeapons, s.reloadSkipWeapons, g_form, key);
            if (!g_manual) g_single = g_boltFed = g_breech = g_ammoModel = g_crank = g_pump = false;
            g_pumpGunNow = g_pump;
            if (g_pump) REX::INFO("reload: '{}': a pump gun: loaded a round at a time at its gate, and pumped by the off hand after every shot ([Reload] bWorkPump)", key);
            if (g_crank) REX::INFO("reload: '{}': charged by turning its crank (sCrankWeapons), a whole turn a shot, up to {}", key, g_capacity);
            if (!g_manual) g_ammoWhole = false;
            if (g_ammoModel) REX::INFO("reload: '{}': loaded {} with its ammo's model (sAmmoModelWeapons), ready as it goes in", key,
                g_ammoWhole ? "all at once, as many as there's room for" : "a round at a time");
            g_nearGun = g_ammoModel && (OnKeys(s.reloadGateNearGun, key) || a_parts.ammoAny);
            // [Reload] bCoverOnEject: the Prototype Railway Rifle's lid, opened by the eject button before a spike goes in (the user's weapon
            // test of 27 November: "the top doesn't open on A"). Not a bolt-fed gun's: its bolt is the way in.
            {
                CoverEntry coverEntry;
                g_coverOnEject = s.reloadCoverOnEject && g_single && !g_boltFed && CoverOf(s.reloadCovers, key, coverEntry);
                g_coverOpen = false;
                if (g_coverOnEject) REX::INFO("reload: '{}': its cover '{}' opened and shut by the eject button, a round in only while it's open, once it's found on the gun ([Reload] bCoverOnEject)", key, coverEntry.node);
            }
            if (g_nearGun) REX::INFO("reload: '{}': its round goes in near anywhere on the gun (sGateNearGun)", key);
            // [Reload] sGateCmWeapons: two of the user's three Kids Rocket Launcher rockets went in after about 3 s of looking, held 15 to
            // 22 cm from the gate meanwhile (the play test of 5 December: "make the snap in area more forgiving").
            g_gateCm = g_single ? PerGunNumber(s.reloadGateCmWeapons, key) : 0;
            if (g_gateCm > 0) REX::INFO("reload: '{}': its round goes in within {:.1f} cm of the gate (sGateCmWeapons), not fGateCm's {:.1f}", key, g_gateCm, s.reloadGateCm);
            // [Reload] sNoExtraRoundAmmo: no round past the magazine's capacity for the energy weapons (the user's answer, 23 Nov: the
            // Gauss Rifle held 8 of its 7 after a reload with a round left).
            const std::string ammoKey = g_ammo ? hands::FormKey(g_ammo) : std::string();
            g_extraRound = s.reloadExtraRound && !(g_ammo && OnKeys(s.reloadNoExtraRoundAmmo, ammoKey));
            if (g_manual && s.reloadExtraRound && !g_extraRound)
                REX::INFO("reload: '{}': no extra round in the chamber, its ammo {} on sNoExtraRoundAmmo: filled to {}", key, ammoKey, g_capacity);
            g_cell = g_manual && a_parts.cell && !g_single && !g_breech;
            g_cellGun = g_cell;
            g_wellMouth = g_manual ? WellMouthOf(s.reloadWellMouths, key) : 0.0f;
            if (g_wellMouth > 0) REX::INFO("reload: '{}': its well taken in from {:.1f} down its line (sWellMouths)", key, g_wellMouth.load());
            if (g_cell) REX::INFO("reload: '{}': a cell with no chamber (sCellWeapons): it fires as soon as it's seated", key);
            // sGameCountWeapons: the Gatling Laser's fusion core counts charge, not cores, so the rules' rounds aren't items: the game's own
            // reload fills it, and nothing goes in or out of the inventory by the rules.
            g_gameCount = g_cell && OnKeys(s.reloadGameCountWeapons, key);
            g_gameKept = -1;
            if (g_gameCount) REX::INFO("reload: '{}': its count is the game's own reload's as it's seated (sGameCountWeapons)", key);
            // bBreechChambers: a chamber a push only where there's a chamber for each round the gun holds.
            g_perChamber = g_breech && s.reloadBreechChambers && a_parts.chambers >= 2 && a_parts.chambers == g_capacity;
            if (s.reloadLog && g_breech && a_parts.chambers >= 2)
                REX::INFO("reload: '{}': its load is in {} chambers{}", key, a_parts.chambers, g_perChamber ? ", loaded one a push, and only the spent come out"
                    : !s.reloadBreechChambers ? ", and bBreechChambers is off: all out and in at once" : std::format(", but it holds {}: all out and in at once", g_capacity));
            // [Reload] sNearEnoughWeapons: its magazine or cell seats near its place from any side, as with bCollide off, though it's on.
            g_nearEnough = OnKeys(s.reloadNearEnoughWeapons, key);
            if (g_nearEnough) REX::INFO("reload: '{}': its magazine seats within {:.0f} cm of its place, from any side (sNearEnoughWeapons, fNearEnoughCm)", key,
                std::max(s.reloadInsertCm, s.reloadNearEnoughCm));
            // bHammers: a single-action revolver on sHammerWeapons, its hammer found: it falls with each shot and is cocked by hand.
            const bool hammerListed = s.reloadHammers && OnKeys(s.reloadHammerWeapons, key);
            g_hammerGun = g_breech && hammerListed && a_parts.hammer;
            g_hammer = {};
            g_hammerShots = 0;
            if (s.reloadLog && hammerListed && g_breech)
                REX::INFO("reload: '{}': {}", key, g_hammerGun ? "its hammer falls with each shot and is cocked by hand" : "on sHammerWeapons, but no hammer was found (sHammerNode)");
            g_block = g_manual;
            if (s.reloadLog && a_parts.single && !a_parts.ammoModel && !a_parts.pump) REX::INFO("reload: '{}' has a gate, a lever, a bolt and a round{}", key, g_single ? ": single rounds"
                : !s.reloadSingleRounds ? ", and bSingleRounds is off" : !listed ? ", but isn't on sSingleWeapons" : ", but isn't loaded by hand (see the next line)");
            if (s.reloadLog && a_parts.boltFed) REX::INFO("reload: '{}' has a gate, a bolt and a round{}", key, g_boltFed ? ": single rounds through the open bolt"
                : !s.reloadSingleRounds ? ", and bSingleRounds is off" : !s.reloadWorkBolt ? ", and bWorkBolt is off" : !boltListed ? ", but isn't on sBoltFedWeapons" : ", but isn't loaded by hand (see the next line)");
            if (s.reloadLog && a_parts.breech) REX::INFO("reload: '{}' has an opener and a load{}", key, g_breech ? std::format(": opened by hand, {:.0f} degrees about ({:.2f} {:.2f} {:.2f}), shifting ({:.2f} {:.2f} {:.2f}), {}",
                g_opening.degrees, g_opening.about.x, g_opening.about.y, g_opening.about.z, g_opening.shift.x, g_opening.shift.y, g_opening.shift.z, learned ? "as learned (sBreech)" : "from sBreechWeapons")
                : !s.reloadBreeches ? std::string(", and bBreeches is off") : !breechListed ? std::string(", but isn't on sBreechWeapons") : std::string(", but isn't loaded by hand (see the next line)"));
            // The instance's flags: WEAPON_FLAGS, the DNAM flags as xEdit lists them (bit 15 Automatic, bit 22 Bolt Action).
            const std::uint32_t flags = equipped.instance ? equipped.instance->flags.underlying() : 0;
            REX::INFO("reload: weapon {:08X}: {} its parts, capacity {}, ammo {:08X}, equip index {}, flags {:08X} (automatic {}, bolt action {}): {}", g_form, a_parts.complete ? "has" : "lacks some of", g_capacity,
                g_ammo ? g_ammo->GetFormID() : 0, EquipIndex().index, flags, (flags & 0x8000) != 0, (flags & 0x400000) != 0, g_manual ? "by hand" : "the game's reload");
            // bWorkBolt: a gun with its magazine and bolt, flagged a bolt action. The lever-action rifle has the flag too, and keeps to its lever.
            g_bolting = s.reloadWorkBolt && g_manual && ((a_parts.complete && !g_single) || g_boltFed) && (flags & 0x400000) != 0;
            if (g_boltFed && !g_bolting) g_single = g_boltFed = g_manual = g_block = false;   // not flagged a bolt action: nothing would open it
            if (g_bolting) REX::INFO("reload: a bolt action: its bolt is worked by hand after every shot");
            if (g_boltFed) {
                const auto& gt = a_parts.gate;
                const auto& b = a_parts.bolt.t;
                REX::INFO("reload:   on the gun, the gate's at ({:.1f} {:.1f} {:.1f}) and the bolt at ({:.1f} {:.1f} {:.1f})", gt.x, gt.y, gt.z, b.x, b.y, b.z);
            } else if (g_ammoModel) {
                const auto& gt = a_parts.gate;
                REX::INFO("reload:   on the gun, the gate's at ({:.1f} {:.1f} {:.1f})", gt.x, gt.y, gt.z);
            } else if (g_single) {
                const auto& gt = a_parts.gate;
                const auto& lv = a_parts.leverGrab;
                REX::INFO("reload:   on the gun, the gate's at ({:.1f} {:.1f} {:.1f}), the lever's middle at ({:.1f} {:.1f} {:.1f}), {:.1f} from its pivot", gt.x, gt.y, gt.z, lv.x, lv.y, lv.z, a_parts.leverReach);
            }
            if (a_parts.complete) {
                const auto& w = a_parts.magazine.t;
                const auto& b = a_parts.bolt.t;
                const m::Vec3 d = m::Mul(a_parts.magazine.r, a_parts.ownDown);   // the well's line, out of the gun, and how far its mouth is down it
                REX::INFO("reload:   on the gun, the well's at ({:.1f} {:.1f} {:.1f}) and the slide at ({:.1f} {:.1f} {:.1f}); the well's line runs out ({:.3f} {:.3f} {:.3f}), the mouth {:.1f} down it",
                    w.x, w.y, w.z, b.x, b.y, b.z, d.x, d.y, d.z, WellLength(a_parts.length, a_parts.geometry.get(), a_parts.ownDown));
            }
            // bLearnBreeches: the game's reload of a gun with nothing known about how it loads is watched, to learn its breech.
            g_learnable = (s.reloadEnabled && s.reloadLearnBreeches && !g_manual && !a_parts.complete && !a_parts.single && !a_parts.boltFed && !learned && g_capacity > 0
                && Manual(s.reloadWeapons, s.reloadSkipWeapons, g_form, key)) || (s.reloadWatchGameReload && s.reloadLog && !g_manual);
            if (g_learnable && s.reloadLog) REX::INFO("reload: '{}' will be watched through the game's reload, to learn how it opens", key);
            if (g_manual) {
                g_sounds = SoundsFrom(s.reloadSounds, {}, LookupSound);
                g_soundTake = FormOf(s.reloadSoundTake);
                if (const auto own = GunSoundsFor(s.reloadGunSounds, g_sounds, g_form, key, LookupSound)) g_sounds = *own;
                if (s.reloadLog) REX::INFO("reload: sounds {:X} {:X} {:X} {:X}", g_sounds.magOut, g_sounds.magIn, g_sounds.boltOpen, g_sounds.boltClose);
            }
        }

        // [Reload] sGraphEvents: the events to the gun's own animation graph, the one its biped slot's WeaponAnimationGraphManagerHolder
        // forwards the player's graph's events to, on the main thread. Both the first-person and the third-person gun, every weapon slot
        // that has one.
        void TellGunGraph(std::vector<std::string> a_events)
        {
            auto* const task = F4SE::GetTaskInterface();
            if (!task || a_events.empty()) return;
            task->AddTask([events = std::move(a_events)] {
                auto* const player = RE::PlayerCharacter::GetSingleton();
                if (!player) return;
                int told = 0;
                std::string said;
                for (auto* const biped : { player->firstPersonBipedAnim.get(), player->biped.get() }) {
                    if (!biped) continue;
                    for (auto slot = static_cast<std::uint32_t>(RE::BIPED_OBJECT::kWeaponHand); slot < static_cast<std::uint32_t>(RE::BIPED_OBJECT::kTotal); ++slot) {
                        auto* const holder = biped->object[slot].objectGraphManager.get();
                        if (!holder) continue;
                        for (const auto& e : events) {
                            const bool ok = holder->NotifyAnimationGraphImpl(RE::BSFixedString(e.c_str()));
                            said += std::format(" {}{} {}", biped == player->biped.get() ? "third person " : "first person ", slot, ok ? e : e + " refused");
                        }
                        ++told;
                    }
                }
                if (GetSettings().reloadLog) REX::INFO("reload: sGraphEvents: {} gun graphs told:{}", told, said.empty() ? std::string(" none found") : said);
            });
        }

        // The Laser Musket's effect graph (LaserMusketWeaponFXHKB): its GunFrontPartsSM states set fTarget (0 in FrontLowPowerState, 1 in
        // FrontMidPowerState and FrontIdleState), and in its ChargingState a BSInterpValueModifier carries fPercent to fTarget, so these
        // two say which state it's in and whether it charges.
        std::string GunGraphStateOf(RE::IAnimationGraphManagerHolder* a_holder)
        {
            if (!a_holder) return {};
            std::int32_t charge = -1;
            float percent = -1, target = -1;
            const bool c = a_holder->GetGraphVariableImplInt(RE::BSFixedString("iWeaponCharge"), charge);
            const bool p = a_holder->GetGraphVariableImplFloat(RE::BSFixedString("fPercent"), percent);
            const bool t = a_holder->GetGraphVariableImplFloat(RE::BSFixedString("fTarget"), target);
            if (!c && !p && !t) return {};
            return std::format("iWeaponCharge {} fPercent {:.2f} fTarget {:.2f}", c ? std::to_string(charge) : std::string("none"), p ? percent : -1.0f, t ? target : -1.0f);
        }

        // [Reload] bCrankTellsGraph: the gun's own graph told its charge, then a_events, on the main thread as TellGunGraph. The Laser Musket's
        // graph (Effects\EffectBehaviors\LaserMusketWeaponFXHKB) turns iWeaponCharge into its model's sequences with an
        // EventsFromRangeModifier: MusketFXOff with none, MusketFXLowPower from 1 (lmv3, the game's own reload), then Mid and High. It refuses
        // ReloadComplete outside the game's reload state.
        void TellGunGraphCharge(int a_charge, std::vector<std::string> a_events)
        {
            auto* const task = F4SE::GetTaskInterface();
            if (!task) return;
            task->AddTask([a_charge, events = std::move(a_events)] {
                auto* const player = RE::PlayerCharacter::GetSingleton();
                if (!player) return;
                const RE::BSFixedString charge("iWeaponCharge");
                std::string said;
                for (auto* const biped : { player->firstPersonBipedAnim.get(), player->biped.get() }) {
                    if (!biped) continue;
                    for (auto slot = static_cast<std::uint32_t>(RE::BIPED_OBJECT::kWeaponHand); slot < static_cast<std::uint32_t>(RE::BIPED_OBJECT::kTotal); ++slot) {
                        auto* const holder = biped->object[slot].objectGraphManager.get();
                        if (!holder) continue;
                        const bool set = holder->SetGraphVariableInt(charge, a_charge);
                        std::int32_t now = -1;
                        const bool read = holder->GetGraphVariableImplInt(charge, now);
                        said += std::format(" {}{}: {}", biped == player->biped.get() ? "third person " : "first person ", slot,
                            set ? (read ? std::format("reads {}", now) : std::string("set")) : std::string("refused"));
                        for (const auto& e : events) said += holder->NotifyAnimationGraphImpl(RE::BSFixedString(e.c_str())) ? " " + e : " " + e + " refused";
                        if (const auto state = GunGraphStateOf(holder); !state.empty()) said += " (" + state + ")";
                    }
                }
                if (GetSettings().reloadLog) REX::INFO("reload: the gun's graph told its charge, {} ([Reload] bCrankTellsGraph):{}", a_charge, said.empty() ? std::string(" no gun graph") : said);
            });
        }

        // ---- The game's reload ----
        // Each of the places that starts one calls PlayerControls::DoAction (0x140dda940) with the reload action. See HANDOFF for which is which.
        using DoActionFn = bool(void*, int, int);

        template <int N>
        REL::THook<DoActionFn>* g_site = nullptr;

        template <int N>
        bool StopReload(void* a_controls, int a_action, int a_how)
        {
            if (!g_block) {
                if (g_learnable) ++g_learnAsk;
                return (*g_site<N>)(a_controls, a_action, a_how);
            }
            if (GetSettings().reloadLog) REX::INFO("reload: the game's reload stopped at site {}", N);
            ++g_blocked;
            return true;
        }

        // The last round's gone, and the game reloads by itself: straight away, or after a delay on a timer. These two go straight to the action (0x140dc0250), not through DoAction.
        using RunActionFn = bool(void*);

        template <int N>
        REL::THook<RunActionFn>* g_run = nullptr;

        template <int N>
        bool StopRun(void* a_action)
        {
            if (!g_block) {
                if (g_learnable) ++g_learnAsk;
                return (*g_run<N>)(a_action);
            }
            if (GetSettings().reloadLog) REX::INFO("reload: the game's own reload after the last round stopped at site {}", N);
            ++g_blocked;
            return false;
        }

        // The trigger on a gun with nothing in it. The game would reload: here it's the empty gun's click, as it is with no ammo at all.
        REL::THook<DoActionFn>* g_dry = nullptr;
        bool FireDry(void* a_controls, int a_action, int a_how)
        {
            if (!g_block) {
                if (g_learnable) ++g_learnAsk;
                return (*g_dry)(a_controls, a_action, a_how);
            }
            ++g_blocked;
            if (!GetSettings().reloadDryFire) return true;
            const bool out = (*g_dry)(a_controls, kActionFireEmpty, a_how);
            static auto s_last = std::chrono::steady_clock::time_point{};
            const auto now = std::chrono::steady_clock::now();
            if (now - s_last > std::chrono::milliseconds(200)) {
                s_last = now;
                if (auto* const player = RE::PlayerCharacter::GetSingleton()) {
                    const auto gun = EquippedGun(player);
                    if (gun.instance) Play(gun.instance->attackFailSound);
                }
            }
            if (GetSettings().reloadLog) REX::INFO("reload: the trigger on an empty gun");
            return out;
        }
    }

    void InstallHooks()
    {
        const auto& s = GetSettings();
        if (!s.reloadEnabled) return;
        if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) { REX::WARN("reload: this version of the game isn't known, so the game keeps its own reload"); return; }
        static REL::THook<DoActionFn> s_menu{ "a menu closing on an empty gun", REL::ID{ 2224722 }, 0x20a, &StopReload<0> };
        static REL::THook<DoActionFn> s_equip{ "re-equipped while reloading", REL::ID{ 2233236 }, 0x58d, &StopReload<1> };
        static REL::THook<DoActionFn> s_button{ "the reload button", REL::ID{ 2234886 }, 0x35a, &StopReload<2> };
        g_site<0> = &s_menu;
        g_site<1> = &s_equip;
        g_site<2> = &s_button;
        s_menu.Init();
        s_equip.Init();
        s_button.Init();
        static REL::THook<RunActionFn> s_lastRound{ "the last round", REL::ID{ 2233939 }, 0x2a8, &StopRun<0> };
        static REL::THook<RunActionFn> s_timer{ "the auto-reload's timer", REL::ID{ 2232920 }, 0x1398, &StopRun<1> };
        g_run<0> = &s_lastRound;
        g_run<1> = &s_timer;
        s_lastRound.Init();
        s_timer.Init();
        const bool sites = s_menu.Enable() && s_equip.Enable() && s_button.Enable() && s_lastRound.Enable() && s_timer.Enable();
        static REL::THook<DoActionFn> s_dry{ "the trigger on an empty gun", REL::ID{ 2234796 }, 0x464, &FireDry };
        g_dry = &s_dry;
        s_dry.Init();
        REX::INFO("reload: the game's reload stopped at its 6 places: {}", sites && s_dry.Enable() ? "installed" : "FAILED");
    }

    void OnLoadStarting()
    {
        {
            std::scoped_lock l(g_queueMutex);
            g_queuedMods.clear();   // a queued change is the game's of before the load
            g_sentMod = {};
        }
        g_loading = true;
        g_block = false;
        g_owns = false;
        g_learnable = false;
    }

    namespace { std::atomic<std::uint32_t> g_forgetKept{ 0 }; }
    void ForgetKept(std::uint32_t a_form) { g_forgetKept = a_form; }

    int QueueGunMod(std::uint32_t a_gun, std::uint32_t a_mod, bool a_attach, std::string& a_said)
    {
        std::scoped_lock l(g_queueMutex);
        if (!a_mod) {
            const bool had = g_queuedMods.erase(a_gun) > 0;
            a_said = had ? "the change queued for the gun taken back" : "no change was queued for the gun";
            REX::INFO("reload: {:08X}: {}", a_gun, a_said);
            return had ? 1 : 0;
        }
        g_queuedMods[a_gun] = { a_mod, a_attach };
        a_said = std::format("made {}", g_modWaitsGun.load() == a_gun ? ModWaitsSaid(static_cast<ModWaits>(g_modWaitsNow.load())) : "as the gun's load allows");
        REX::INFO("reload: {:08X} queued for {:08X} ({}): {} ([Reload] bQueuedModsWait)", a_mod, a_gun, a_attach ? "on" : "off", a_said);
        return 1;
    }

    std::uint32_t QueuedGunMod(std::uint32_t a_gun)
    {
        std::scoped_lock l(g_queueMutex);
        const auto found = g_queuedMods.find(a_gun);
        return found != g_queuedMods.end() ? found->second.mod : 0;
    }

    void OnLoadDone()
    {
        g_kept.clear();   // what guns hold is now the save's; before the flag drops, as Update (the camera's thread) uses it once it has
        g_loading = false;
    }

    bool HoldingMagazine() { return g_holdingMagazine; }
    bool HoldingRound() { return g_holdingRound; }

    bool BoltHeld(Xform& a_boltInGun)
    {
        std::scoped_lock l(g_mutex);
        if (!g_wanted.serial || !g_wanted.boltHeld || g_wanted.serial != g_parts.serial) return false;
        a_boltInGun = BoltDrawn(g_parts.bolt, g_wanted.pull, g_wanted.boltDegrees);
        return true;
    }

    float LeverStroke()
    {
        std::scoped_lock l(g_mutex);
        return g_wanted.serial ? g_wanted.stroke : 0.0f;
    }
    bool WithholdsTrigger() { return g_withholdTrigger; }

    bool HandWorksAction() { return g_handWorksAction.load(std::memory_order_relaxed); }
    bool HammerGunInHand() { return g_hammerGunNow.load(std::memory_order_relaxed); }

    bool HoldsGraphEvent(std::string_view a_tag, std::string_view a_payload)
    {
        const auto is = [&](std::string_view a_name) {
            if (a_tag.size() != a_name.size()) return false;
            for (std::size_t i = 0; i < a_tag.size(); ++i)
                if (std::tolower(static_cast<unsigned char>(a_tag[i])) != std::tolower(static_cast<unsigned char>(a_name[i]))) return false;
            return true;
        };
        if (g_hammerGunNow.load(std::memory_order_relaxed) && is("weaponFire")) g_hammerFireAt = NowMs();   // fHammerThumbStillSeconds
        // bWorkPump: the pump gun's own pump sounds by name, whenever its graph plays them (drawn, it pumps too), for the hand's stroke.
        const bool pumpGun = g_pumpGunNow.load(std::memory_order_relaxed);
        if (pumpGun && is("SoundPlay") && NameHasAny(a_payload, GetSettings().reloadPumpHeldSounds)) {
            std::scoped_lock l(g_pumpMutex);
            if (g_pumpSounds.size() < 2 && std::find(g_pumpSounds.begin(), g_pumpSounds.end(), a_payload) == g_pumpSounds.end()) g_pumpSounds.emplace_back(a_payload);
        }
        if (!g_holdShot.load(std::memory_order_relaxed)) return false;
        if (is("weaponFire")) {
            g_shotAt = NowNs();
            g_shotDone = false;
            return false;
        }
        if (g_shotDone || !HoldingShotCycle()) return false;
        if (is("reloadEnd")) {
            g_shotDone = true;
            return false;
        }
        const auto& s = GetSettings();
        const bool held = is("EjectShellCasing") || (is("SoundPlay") && NameHasAny(a_payload, pumpGun ? s.reloadPumpHeldSounds : s.reloadBoltHeldSounds));
        if (held && s.reloadLog) REX::INFO("reload: the game's '{}' ('{}') after the shot held back ([Reload] {})", a_tag, a_payload, pumpGun ? "bWorkPump" : "bBoltHoldsShot");
        return held;
    }

    bool OwnsEjectPress(int a_hand, std::uint32_t a_bit, bool a_down)
    {
        const auto& s = GetSettings();
        Button eject;
        if (!s.reloadEjectKeepsPress || !ButtonFrom(s.reloadEjectAt, eject) || eject.hand != a_hand || eject.bit != a_bit) return false;
        static bool s_down = false, s_taken = false;
        if (a_down && !s_down) {
            // As Update's target: the game's activate target, unless the other hand's line has the pick ([Activate] bEitherHand).
            // While a vertibird flies you it's the game's: right A is Land there, and it never landed (vbro).
            s_taken = g_ejectLive && !actions::Flying() && !(SomethingToActivate() && !(hands::PickFound() && hands::PickHand() != s.gunHand));
            if (s_taken && s.reloadLog) REX::INFO("reload: the eject button's press kept from the game, nothing to activate ([Reload] bEjectKeepsPress)");
        }
        if (!a_down) s_taken = false;
        s_down = a_down;
        return s_taken;
    }
    bool HammerThumbable() { const auto at = g_hammerThumbableAt.load(); return at != 0 && NowMs() - at < 200; }
    bool HammerDownByHand() { const auto at = g_hammerDownAt.load(); return at != 0 && NowMs() - at < 200; }
    float SinceHammerGunFired() { const auto at = g_hammerFireAt.load(); return g_hammerGunNow.load() && at != 0 ? static_cast<float>(NowMs() - at) / 1000.0f : 1e9f; }
    bool HammerFireThumbHeld()
    {
        const auto at = g_hammerFireAt.load();
        return g_thumbHoldsFire.load() && at != 0 && static_cast<float>(NowMs() - at) < GetSettings().reloadHammerThumbStillSeconds * 1000.0f;
    }
    float SinceHammerFell() { const auto at = g_hammerFellAt.load(); return at != 0 ? static_cast<float>(NowMs() - at) / 1000.0f : 1e9f; }
    void ThumbHammerAsked() { g_hammerThumbAsked = true; }
    namespace
    {
        ThumbStroke StrokeNow()
        {
            const auto& s = GetSettings();
            const auto at = g_thumbStrokeAt.load();
            if (!at || !s.reloadHammerThumbStroke) return {};
            return StrokeAt(static_cast<float>(NowMs() - at) / 1000.0f, s.reloadThumbReachSeconds, s.reloadThumbPullSeconds, s.reloadThumbBackSeconds);
        }
    }
    bool ThumbStrokeNow(float& a_thumb, m::Vec3& a_spur)
    {
        const ThumbStroke st = StrokeNow();
        if (!st.on) return false;
        std::scoped_lock l(g_spurMutex);
        if (!g_spurKnown) return false;
        a_thumb = st.thumb;
        a_spur = g_spurOnGun;
        return true;
    }

    bool OwnsOffHand() { return g_owns; }
    bool OwnsOffTrigger() { return g_ownsTrigger; }

    std::string GunGraphState()
    {
        auto* const player = RE::PlayerCharacter::GetSingleton();
        auto* const biped = player ? player->firstPersonBipedAnim.get() : nullptr;
        if (!biped) return {};
        for (auto slot = static_cast<std::uint32_t>(RE::BIPED_OBJECT::kWeaponHand); slot < static_cast<std::uint32_t>(RE::BIPED_OBJECT::kTotal); ++slot) {
            auto state = GunGraphStateOf(biped->object[slot].objectGraphManager.get());
            if (state.empty()) continue;
            // What the graph drives on the model (the Laser Musket's NiControllerManager sequences MusketFXOff, MusketFXLowPower, Mid and
            // High, and its core light): the sequences not inactive, with their time, and each light's dimmer.
            std::string model;
            const auto visit = [&](auto&& a_self, RE::NiAVObject* a_object) -> void {
                if (!a_object) return;
                for (auto* c = a_object->controllers.get(); c; c = c->next.get())
                    if (auto* const manager = netimmerse_cast<RE::NiControllerManager*>(c))
                        for (std::uint16_t i = 0; i < manager->GetSequenceCount(); ++i)
                            if (auto* const q = manager->GetSequenceAt(i); q && q->state.underlying() != 0)
                                model += std::format(" '{}' {} at {:.2f} weight {:.2f};", q->name.c_str(), q->state.underlying(), q->lastTime, q->seqWeight);
                if (auto* const light = netimmerse_cast<RE::NiLight*>(a_object)) model += std::format(" light '{}' dimmer {:.2f};", a_object->name.c_str(), light->dimmer);
                if (auto* const n = a_object->IsNode())
                    for (auto& child : n->children) a_self(a_self, child.get());
            };
            visit(visit, biped->object[slot].partClone.get());
            return model.empty() ? state : state + "; the model:" + model;
        }
        return {};
    }

    void Update()
    {
        const auto& s = GetSettings();
        if (const auto forget = g_forgetKept.exchange(0); forget && std::erase_if(g_kept, [&](const auto& a_e) { return std::get<0>(a_e.first) == forget; }) && s.reloadLog)
            REX::INFO("reload: {:08X}'s kept count forgotten: a new copy was made", forget);
        static auto s_last = std::chrono::steady_clock::now();
        const auto now = std::chrono::steady_clock::now();
        const float dt = std::min(std::chrono::duration<float>(now - s_last).count(), 0.1f);
        s_last = now;

        auto* const player = RE::PlayerCharacter::GetSingleton();
        auto* const ui = RE::UI::GetSingleton();
        g_ejectLive = false;
        g_holdShot = (g_bolting && s.reloadBoltHoldsShot) || g_pump;   // bWorkPump: a pump gun's own after-shot pump waits for the hand too
        g_handWorksAction = g_bolting || g_pump;
        // [Reload] fHammerThumbStillSeconds: the gun's own WeaponFire, for the thumb. NGVR's count can miss the shot that lets the hammer
        // fall (the user's weapon test of 27 November: the Pipe Revolver read 0 loaded for its first three shots), and the game's fire
        // animation then thumbed the hammer back with no hand doing it.
        g_thumbHoldsFire = g_hammerGun && s.reloadHammerThumbStill && s.reloadHammerThumbStillSeconds > 0;
        g_hammerGunNow = g_hammerGun;
        // [Hands] fEquipAnimationSpeed reads the draw's events too, with the skip off.
        if ((s.logGraphEvents || s.skipEquipAnimation || s.equipAnimationSpeed > 1.0f || g_holdShot || g_thumbHoldsFire || (g_hammerGun && (s.reloadLog || s.reloadHammerFallsOnFire))) && player) aimblock::HookGraphEvents();   // [Debug] bLogGraphEvents; [Reload] bBoltHoldsShot
        static const RE::BSFixedString& s_loadingMenu = Forever<RE::BSFixedString>("LoadingMenu");
        AgeSentMod(dt);
        if (!s.reloadEnabled || !player || !ui || g_loading || menus::IsOpen(ui, s_loadingMenu) || !hands::GunOut()) {
            if (g_serial) Forget();
            return;
        }
        // [Throw]: a throwable in the gun hand, the gun out of sight. The reload waits as it is, and leaves the off-hand's grip to the pin.
        if (throwing::Active()) {
            g_owns = false;
            g_ownsTrigger = false;
            return;
        }
        Parts parts;
        { std::scoped_lock l(g_mutex); parts = g_parts; }
        if (!parts.measured) {
            if (g_serial) Forget();
            UnmeasuredQueuedMod(player, dt);
            return;
        }
        g_unmeasuredFor = 0;
        if (parts.serial != g_serial) Discover(player, parts);
        UpdateQueuedMod(player, dt);
        if (!g_manual) {
            g_block = false;
            g_owns = false;
            g_withholdTrigger = false;
            g_ownsTrigger = false;
            Update(g_gun, Frame{});
            // [Reload] bLog: a gun left to the game, its count and what's carried as the game changes them (the Flare Gun's capacity 0).
            if (s.reloadLog && g_ammo) {
                static int s_count = -2, s_carried = -2;
                static std::uint32_t s_gun = 0;
                const int count = static_cast<int>(player->GetCurrentAmmoCount(EquipIndex()));
                const int carried = static_cast<int>(player->GetInventoryObjectCount(g_ammo));
                if (count != s_count || carried != s_carried || s_gun != g_serial) {
                    REX::INFO("reload: the game's own: the gun's count {}, carried {} (capacity {})", count, carried, g_capacity);
                    s_count = count, s_carried = carried, s_gun = g_serial;
                }
            }
            return;
        }

        // The gun or a hand is between frames: everything stays as it is until they're back.
        Xform gunFrame, left, right;
        hands::WeaponLine line;
        const ngvr::Frame frame = GetLatestFrame();
        // left: the hand that takes magazines, the one that isn't the gun's; right: the gun's. Left-handed ([Hands] bLeftHanded) they change places.
        const int gunSide = s.gunHand, offSide = 1 - gunSide;
        if (!hands::WorldWeapon(gunFrame, line) || !hands::WorldHand(offSide, left) || !hands::WorldHand(gunSide, right) || !frame.head.valid) return;
        // Those have the camera root in them as the game left it, since this runs from the camera's update before the headset places it
        // (Camera.cpp AfterUpdate), and the arms and the gun are drawn from where the headset put it: measured 8.5 units apart in height
        // with the fake headset (ej2, ej3), and on the move the game's root trails the player. Only a magazine let go is drawn in the
        // world rather than on the gun or in the hand, so they go onto the headset's root here, as it sat off the player at the last update.
        // With [Physics] bHandsAtView, WorldHand and WorldWeapon have the shift in them already (hands::ViewShift).
        if (float off[3]; !s.handsAtView && HeadsetRootOffPlayer(off)) {
            if (auto* cam = RE::PlayerCamera::GetSingleton(); cam && cam->cameraRoot) {
                const auto& game = cam->cameraRoot->world.translate;
                const m::Vec3 shift{ player->data.location.x + off[0] - game.x, player->data.location.y + off[1] - game.y, player->data.location.z + off[2] - game.z };
                gunFrame.t = m::Add(gunFrame.t, shift);
                left.t = m::Add(left.t, shift);
                right.t = m::Add(right.t, shift);
            }
        }

        const bool inMenu = ui->GameIsPaused();
        g_ejectLive = true;   // OwnsEjectPress: from here a press of the eject button with nothing to activate ejects
        Button eject;
        ButtonFrom(s.reloadEjectAt, eject);   // the gun's hand's, left-handed with [Reload] bEjectSwaps
        const bool button = !inMenu && (input::PlayButtons(eject.hand, frame.hand[eject.hand].buttons) & eject.bit) != 0;   // [Input] bMenuLayout
        // Adjusting its hold, it stays in the hand. Taught by hand ([Reload] bLearnByHand) it goes in and out of the gun as in play, so only
        // while it's in the hand: the grip has to be pressed again to take it out of the gun.
        const bool learning = hands::LearningByHand();
        const bool gunHidden = learning && hands::LearnGunHidden();   // and nothing goes into a gun that isn't drawn
        const bool keepHeld = hands::AdjustingMagazine() && (!learning || g_gun.phase == Phase::Held);
        const bool grip = keepHeld || (!inMenu && (input::PlayButtons(offSide, frame.hand[offSide].buttons) & kGrip) != 0);
        const bool gripPressed = grip && !g_gripWas;
        g_gripWas = grip;
        // [Reload] bOffTriggerWorks: the off hand's trigger takes slides and bolts, and its grip only holds the gun and magazines.
        static bool s_offTriggerWas = false;
        const bool offTrigger = !inMenu && (input::PlayButtons(offSide, frame.hand[offSide].buttons) & kTrigger) != 0;
        const bool offTriggerPressed = offTrigger && !s_offTriggerWas;
        s_offTriggerWas = offTrigger;
        const bool works = s.reloadOffTriggerWorks ? offTrigger : grip;
        const bool worksPressed = s.reloadOffTriggerWorks ? offTriggerPressed : gripPressed;
        // [Hands] bOffHandCarries: while the other hand carries the gun, the gun's hand works the bolt with its grip, though not with a press
        // at the gun's grip, which takes the gun back.
        const bool carried = hands::Carried();
        static bool s_gunGripWas = false;
        const bool gunGrip = !inMenu && (input::PlayButtons(gunSide, frame.hand[gunSide].buttons) & kGrip) != 0;
        const bool gunGripPressed = gunGrip && !s_gunGripWas && !hands::InRetakeZone();
        s_gunGripWas = gunGrip;
        // [Activate] bEitherHand: what the off hand's line meets isn't the gun hand's to activate.
        // While a vertibird flies you it's the game's: Land, as in OwnsEjectPress.
        const bool target = button && (actions::Flying() || (SomethingToActivate() && !(hands::PickFound() && hands::PickHand() != gunSide)));
        if (button && !(s.reloadPullOut ? g_hold.down : g_tap.down) && s.reloadLog) REX::INFO("reload: the eject button, with {}", target ? "something to activate: it's the game's" : "nothing to activate");

        // Where things are.
        // The held magazine's top, which goes into the well: where it's drawn.
        m::Vec3 heldPoint = hands::Apply(left, { s.reloadPalm, 0, 0 });
        heldPoint.z += s.reloadHeldLiftCm * kUnitsPerCm;
        // [Reload] sNearEnoughWeapons: not for a listed gun. The Heavy Incinerator's tank sits on the gun's right side, open above; held
        // against the gun from that side it was pushed 4.4 to 6.0 units off the well's line and not taken, as it's taken only by the
        // mouth, along the gun, and the user wanted it "accepted like the laser rifle, just from the side" (the weapon test of 27 November,
        // 23:35:03 to 23:35:05).
        const bool collide = s.reloadCollide && parts.complete && !gunHidden && !g_nearEnough;
        static well::Memory s_well;   // the last frame's, so it goes in only by the mouth; the render thread draws from it too
        well::Placed placed;
        const float wellLength = WellLength(parts.length, parts.geometry.get(), parts.ownDown);
        const Xform wellWorld = hands::Compose(gunFrame, parts.magazine);
        Xform heldWorld;          // where the held magazine is drawn
        float heldFree = 1e9f;    // bPullOut: how far where the hand would hold one is from where the magazine sits in the gun
        float heldAlong = 0;      // and how far out along the well's line from it
        if (g_single) {
            heldWorld = HeldRound(left, parts.round);
            heldPoint = heldWorld.t;
        } else if (parts.complete) {
            Xform held = HeldBy(left, right, gunFrame, parts.magazine);
            heldFree = m::Length(m::Sub(held.t, wellWorld.t));
            heldAlong = m::Dot(m::Sub(held.t, wellWorld.t), m::Normalized(m::Mul(wellWorld.r, parts.ownDown)));
            if (g_gun.phase == Phase::Held) held = PulledBack(held, gunFrame, parts.magazine, parts.ownDown, g_pullOffset, wellLength);
            heldPoint = held.t;
            heldWorld = held;
            if (collide) {
                const Against against = AgainstGun(held, gunFrame, parts.magazine, parts.ownDown, parts.length, line, s_well, parts.geometry.get());
                heldPoint = against.where.t;
                heldWorld = against.where;
                placed = against.placed;
            }
        }
        // Held, as the collision left it; loose in the gun, as it sits there, so the hand that takes it takes it up the well.
        s_well = collide && g_gun.phase == Phase::Held ? well::Remember(placed)
               : collide && g_gun.phase == Phase::Loose ? well::Seated(parts.magazine.t, parts.magazine.r) : well::Memory{};
        if (g_gun.phase != Phase::Held || (collide && !placed.inWell)) g_pullOffset = 0;   // out of the mouth: the hand has it now
        // [Reload] fNearEnoughCm: a gun on sNearEnoughWeapons seats a magazine this near, fInsertCm if that's further. The 28 Nov weapon test
        // let the Minigun's 32 cm drum go at 13.1, 13.8 and 26.5 cm, seated at 10.8 under fInsertCm 11: "it needs to be FAR more forgiving".
        const float insertUnits = (g_nearEnough ? std::max(s.reloadInsertCm, s.reloadNearEnoughCm) : s.reloadInsertCm) * kUnitsPerCm;
        if (g_gun.phase != Phase::Held || (collide ? !placed.inWell : m::Length(m::Sub(heldPoint, wellWorld.t)) > insertUnits)) g_pulling = false;
        const Xform boltWorld = hands::Compose(gunFrame, parts.bolt);
        // bSingleRounds: the gate stands for the well, and the lever for the slide: taken at its middle, swung down by the hand going down.
        const m::Vec3 gateWorld = hands::Apply(gunFrame, parts.gate);
        const float toWell = m::Length(m::Sub(heldPoint, g_single ? gateWorld : wellWorld.t));
        // [Reload] sGateNearGun: the round goes in near anywhere on the gun, its box from its meshes standing for the gate: the Broadsider's
        // barrel end was out of reach with the other hand on the grip, even with its place moved back (the user's weapon test, 23 Nov).
        float toNear = toWell;
        bool nearGun = false;
        if (g_single && g_nearGun) {
            if (hands::HeldBounds box; hands::HeldBox(box.lo, box.hi)) {
                const float off = hands::OffBox(gunFrame, box, heldPoint);
                nearGun = off < toNear;
                toNear = std::min(toNear, off);
            }
        }
        const bool leverGun = g_single && !g_boltFed && !g_ammoModel;   // the lever stands for the slide; a bolt-fed gun's bolt is worked as a bolt action's
        // [Reload] sBoltHandleShapes: a charging handle apart from the bolt is what the hand takes, where it is at rest; the bolt locked
        // back waits for it there.
        const bool handleGun = parts.handleKnown && !leverGun && !g_pump && !g_single;
        const float toBolt = m::Length(m::Sub(hands::Apply(left, { s.reloadPalm, 0, 0 }), leverGun ? hands::Apply(gunFrame, parts.leverGrab)
            : handleGun ? hands::Apply(gunFrame, parts.handleReach) : parts.slideReachKnown ? hands::Apply(gunFrame, parts.slideReach) : boltWorld.t));
        // bWorkPump: the forend's travel, which the off hand draws back with it.
        const float pumpTravel = s.reloadPumpTravelCm * kUnitsPerCm;
        const float travel = g_pump ? pumpTravel : leverGun ? parts.leverReach * m::Rad(s.reloadLeverDegrees) : s.reloadSlideTravelCm * kUnitsPerCm;
        const m::Vec3 handInGun = hands::Apply(hands::Inverse(gunFrame), hands::Apply(left, { s.reloadPalm, 0, 0 }));
        const float handOnGun = leverGun && !g_pump ? handInGun.z : handInGun.y;

        // The left controller from the headset, in centimetres.
        m::Mat3 hmd;
        std::memcpy(hmd.m, frame.head.rot, sizeof hmd.m);
        const auto& hand = frame.hand[offSide].pose;
        const hands::FromHead from = hands::FromHeadCm({ frame.head.pos[0], frame.head.pos[1], frame.head.pos[2] }, hmd, { hand.pos[0], hand.pos[1], hand.pos[2] });
        const float fromRight = from.right, fromUp = from.up, fromForward = from.forward;
        const bool atShoulder = frame.hand[offSide].tracked && AtShoulder(fromRight, fromForward, fromUp, { s.reloadShoulderForwardCm, s.reloadShoulderBelowCm, s.reloadShoulderSideCm });

        // [Reload] sCrankWeapons, the Laser Musket's way: the left grip takes the crank near its pivot and the hand going round its axis turns
        // it, a whole turn a charge, from what's carried, up to the capacity. Nothing goes in or out, and the game's reload never runs.
        if (g_crank) {
            const RE::BGSEquipIndex index = EquipIndex();
            int count = static_cast<int>(player->GetCurrentAmmoCount(index));
            const auto carriedNow = [&] { return g_ammo ? static_cast<int>(player->GetInventoryObjectCount(g_ammo)) : 0; };
            const auto setCount = [&](int a_count) {
                player->SetCurrentAmmoCount(index, static_cast<std::uint32_t>(a_count));
                count = g_crankLast = g_said = a_count;
            };
            static int s_graphCharge = -1;   // [Reload] bCrankTellsGraph: the charge the gun's graph was last told
            if (g_crankFor != g_serial) {
                g_crankFor = g_serial;
                g_crankState = {};
                g_crankSettle = 0;
                g_crankLast = g_said = count;
                g_zeroed = 0;
                s_graphCharge = -1;
                KeptGun sent;
                const bool wasSent = TakeSentKept(g_form, sent);   // after its queued mod (QueueGunMod), whatever its ammo now
                const auto found = wasSent || !s.reloadKeepCount ? g_kept.end() : g_kept.find(KeptKeyNow());
                if (const KeptGun* keptFrom = wasSent ? &sent : found != g_kept.end() && found->second.ammo == g_ammo ? &found->second : nullptr) {
                    const int gave = count;
                    setCount(std::min(Fill(keptFrom->kept.count, carriedNow()), g_capacity));
                    g_crankSettle = kSettleSeconds;
                    REX::INFO("reload: {}: {} charged, and the game gave it {}", wasSent ? "back after its queued mod" : "drawn again", count, gave);
                }
            } else if (g_crankSettle > 0) {
                g_crankSettle -= dt;
                if (count > g_crankLast) {
                    REX::INFO("reload: the game refilled it to {}: back to {}", count, g_crankLast);
                    setCount(g_crankLast);
                }
            }
            // Put away, it's emptied a frame or so before it's gone; a shot empties it too, all its charges at once. Waited out, it's a shot.
            if (count == 0 && g_crankLast > 0 && g_zeroed < kZeroedSeconds) {
                if (g_zeroed == 0 && s.reloadLog) REX::INFO("reload: emptied from {} at once: waiting to see if it's being put away", g_crankLast);
                g_zeroed += dt;
                return;
            }
            g_zeroed = 0;
            if (count != g_said) {
                if (s.reloadLog) REX::INFO("reload: count {} to {}", g_said, count);
                g_said = count;
            }
            g_crankLast = count;
            // Round the crank on the gun, so the gun moving or turning doesn't turn it.
            const m::Vec3 palm = hands::Apply(left, { s.reloadPalm, 0, 0 });
            const m::Vec3 pivot = hands::Apply(gunFrame, parts.crankOn.t);
            const float toCrank = m::Length(m::Sub(palm, pivot));
            const bool atCrank = toCrank <= s.reloadCrankReachCm * kUnitsPerCm;
            const m::Vec3 axisOnGun = m::Mul(parts.crankOn.r, parts.crankAxis);
            float degrees = 0;
            const bool known = CrankAngle(hands::Apply(hands::Inverse(gunFrame), palm), parts.crankOn.t, axisOnGun,
                s.reloadCrankRadiusCm * kUnitsPerCm / std::max(gunFrame.s, 0.01f), degrees);
            const CrankStep cs = StepCrank(g_crankState, gripPressed, grip, atCrank, known, degrees);
            if (cs.grabbed) {
                Pulse(0, 0.5f);
                REX::INFO("reload: the crank taken, {:.1f} cm from its pivot, the hand at {:.0f} degrees round it", toCrank / kUnitsPerCm, degrees);
            } else if (gripPressed && !g_crankState.held && toCrank <= 3 * s.reloadCrankReachCm * kUnitsPerCm)
                REX::INFO("reload: the grip missed the crank, {:.1f} cm from its pivot (it's taken within {:.0f}){}", toCrank / kUnitsPerCm, s.reloadCrankReachCm,
                    known ? "" : ", the hand on its axis");
            if (cs.charges > 0) {
                const int add = Charged(count, g_capacity, carriedNow(), cs.charges);
                if (add > 0) {
                    setCount(count + add);
                    if (const std::uint32_t sound = FormOf(s.reloadCrankSound); sound != 0) Play(sound);
                    else Play(g_sounds.magIn);
                    Pulse(0, 0.7f);
                }
                REX::INFO("reload: the crank turned {} whole: {}, count {} (capacity {}, carried {})", cs.charges, add > 0 ? "charged" : count >= g_capacity ? "full already" : "nothing to charge it with",
                    count, g_capacity, carriedNow());
            }
            if (cs.letGo) REX::INFO("reload: the crank let go, {:.0f} degrees past its last whole turn", g_crankState.turned);
            if (s.reloadCrankTellsGraph && count != s_graphCharge) {
                // As the game's own reload: ReloadComplete with each charge the crank adds (its graph event after each turn, lmv1).
                std::vector<std::string> events;
                if (s_graphCharge >= 0 && count > s_graphCharge) events.emplace_back("ReloadComplete");
                s_graphCharge = count;
                TellGunGraphCharge(count, std::move(events));
            }
            Wanted out;
            out.crankDegrees = g_crankState.total;
            out.crankAxis = parts.crankAxis;
            Publish(out);
            g_withholdTrigger = false;
            g_ownsTrigger = false;
            g_owns = OwnsGrip(g_crankState.held || atCrank, grip, g_latched);
            if (s.reloadLog) {
                g_logClock += dt;
                if (g_logClock >= 0.5f) {
                    g_logClock = 0;
                    // Where the left controller would put the palm on the pivot, as the head has it: a fake hand's place for tests.
                    hands::FromHead toPivot;
                    const bool where = hands::GameMoveFromHead(m::Sub(pivot, palm), toPivot);
                    REX::INFO("reload: crank {}, turned {:.0f} in all and {:.0f} since its last whole turn, the hand at {:.0f}{}; {:.1f} cm from the pivot{}; count {}, carried {}; grip {} owns {}",
                        g_crankState.held ? "held" : "free", g_crankState.total, g_crankState.turned, degrees, known ? "" : " (on the axis)", toCrank / kUnitsPerCm,
                        where ? std::format(", for the left controller at {:.1f} right, {:.1f} up, {:.1f} forward of the head", fromRight + toPivot.right, fromUp + toPivot.up, fromForward + toPivot.forward) : std::string(),
                        count, carriedNow(), grip, g_owns.load());
                }
            }
            return;
        }

        // [Reload] bBreeches, the user's NVVR way for revolvers: the eject button opens it and what's in it falls out; a load from over the
        // shoulder goes into the open cylinder; a flick of the muzzle up, or the button again, closes it. The trigger waits while it's open.
        if (g_breech) {
            const RE::BGSEquipIndex index = EquipIndex();
            int count = static_cast<int>(player->GetCurrentAmmoCount(index));
            const auto carriedNow = [&] { return g_ammo ? static_cast<int>(player->GetInventoryObjectCount(g_ammo)) : 0; };
            const auto setCount = [&](int a_count) {
                player->SetCurrentAmmoCount(index, static_cast<std::uint32_t>(a_count));
                count = g_breechLast = g_said = a_count;
            };
            const bool newGun = g_breechFor != g_serial;
            if (newGun) {
                g_breechFor = g_serial;
                g_breechState = {};
                g_flick = {};
                g_breechShare = 0;
                g_loadIn = true;
                g_ejectPending = false;
                g_fall = {};
                g_tap = {};
                g_breechSettle = 0;
                g_breechLast = count;
                g_zeroed = 0;
                int keptClose = -1;
                KeptGun sent;
                const bool wasSent = TakeSentKept(g_form, sent);   // after its queued mod (QueueGunMod), whatever its ammo now
                const auto found = wasSent || !s.reloadKeepCount ? g_kept.end() : g_kept.find(KeptKeyNow());
                if (const KeptGun* keptFrom = wasSent ? &sent : found != g_kept.end() && found->second.ammo == g_ammo ? &found->second : nullptr) {
                    const int gave = count;
                    setCount(std::min(Fill(keptFrom->kept.count, carriedNow()), g_capacity));
                    g_breechSettle = kSettleSeconds;
                    // As it was put away: open, its load out or about to fall, the cases still in their chambers.
                    g_breechState.phase = keptFrom->breechPhase;
                    g_breechShare = g_breechState.phase == BreechPhase::Closed ? 0.0f : 1.0f;
                    g_loadIn = keptFrom->loadIn;
                    g_ejectPending = keptFrom->ejectPending;
                    keptClose = keptFrom->loadedAtClose;
                    REX::INFO("reload: {}: {} loaded, and the game gave it {}; {}, the load {}, closed with {}", wasSent ? "back after its queued mod" : "drawn again", count, gave,
                        g_breechState.phase == BreechPhase::Open ? "open" : "shut", g_ejectPending ? "about to fall" : g_loadIn ? "in" : "out", keptClose);
                } else if (g_capacity > 0 && count > g_capacity) {
                    // A gun new to NGVR comes filled to the game's capacity: That Gun's 6 in its 5 chambers (sCapacities). The rest stay
                    // carried: what's loaded is counted in the inventory too.
                    REX::INFO("reload: the game gave it {}, more than the {} it holds: {}", count, g_capacity, g_capacity);
                    setCount(g_capacity);
                    g_breechSettle = kSettleSeconds;
                }
                g_loadedAtClose = keptClose >= 0 ? std::clamp(keptClose, 0, g_capacity) : count;
                g_fallChambers = 0xFF;
                g_fallChamber = -1;
                g_openedSpent = false;
                g_ejectorAge = -1;
                g_hammer = {};   // drawn again, it's cocked
            } else if (g_breechSettle > 0) {
                g_breechSettle -= dt;
                if (count > g_breechLast) {
                    REX::INFO("reload: the game refilled it to {}: back to {}", count, g_breechLast);
                    setCount(g_breechLast);
                }
            }
            // Put away, it's emptied a frame or so before it's gone. That isn't a shot: from more than one, or from any while it's open, which
            // can't fire (run ch9 put away the double-barrel open with one live shell). Shut with one, a shot can't be told from it.
            if (count == 0 && (g_breechLast > 1 || (g_breechLast > 0 && g_breechState.phase != BreechPhase::Closed)) && !newGun && g_zeroed < kZeroedSeconds) {
                if (g_zeroed == 0 && s.reloadLog) REX::INFO("reload: emptied from {} at once: waiting to see if it's being put away", g_breechLast);
                g_zeroed += dt;
                return;
            }
            g_zeroed = 0;
            // bHammers: a shot, fewer loaded with it shut, lets the hammer fall. setCount's changes aren't shots: they set g_said too.
            if (g_hammerGun && count < g_said && g_breechState.phase == BreechPhase::Closed) {
                HammerFell(g_hammer);
                g_hammerFellAt = NowMs();
                ++g_hammerShots;
                if (s.reloadLog) REX::INFO("reload: the hammer down, from {} to {}: shot {}", g_said, count, g_hammerShots);
            }
            if (count != g_said) {
                if (s.reloadLog) REX::INFO("reload: count {} to {}", g_said, count);
                g_said = count;
            }

            const bool tap = Eject(g_tap, button, target, dt, s.reloadTapSeconds);
            // The muzzle's elevation, for the flick. The gun's frame has +y to the muzzle.
            const m::Vec3 muzzle = m::Normalized(m::Mul(gunFrame.r, m::Vec3{ 0, 1, 0 }));
            const float elevation = std::asin(std::clamp(muzzle.z, -1.0f, 1.0f)) * 57.29578f;
            const bool flicked = s.reloadFlickDegrees > 0 && StepFlick(g_flick, dt, elevation, s.reloadFlickSeconds, s.reloadFlickDegrees);
            // bBreechChambers: which chambers have a live round and which a spent case, and the one the next push fills.
            const ChamberSets sets = g_perChamber ? ChambersNow(count, g_loadedAtClose, parts.chambers) : ChamberSets{};
            const int next = g_perChamber ? sets.next : -1;
            // Where the load sits in the gun as it's open now, and where the hand holds one: by its middle, both. With chambers loaded one a
            // push, the hand holds the next one's shell by that shell's middle, and it goes in at that chamber.
            const auto onOpenerAt = [&](const m::Vec3& a_on, float a_share) {
                Xform at;
                at.t = a_on;
                return hands::Compose(gunFrame, hands::Compose(parts.opener, hands::Compose(TurnOf(g_opening.about, g_opening.degrees * a_share, m::Scale(g_opening.shift, a_share)), at)));
            };
            const auto loadAt = [&](float a_share) { return onOpenerAt(parts.loadMiddle, a_share); };
            const m::Vec3 placeOn = next >= 0 && next < parts.chambers ? parts.chamberMiddle[next] : parts.loadMiddle;
            const Xform held = HeldLoad(left, parts.opener);
            const float toLoad = m::Length(m::Sub(held.t, onOpenerAt(placeOn, 1).t));

            BreechIn bin;
            bin.tap = tap;
            bin.grip = grip;
            bin.atShoulder = atShoulder && !grab::Holding(0);
            bin.seated = g_breechShare >= 1.0f && toLoad <= s.reloadBreechCm * kUnitsPerCm;
            bin.flick = flicked;
            bin.loaded = count;
            bin.capacity = g_capacity;
            bin.carried = carriedNow();
            const BreechPhase was = g_breechState.phase;
            const BreechStep step = StepBreech(g_breechState, bin);
            const float ejectSpeed = s.reloadEjectSpeed * 100.0f * kUnitsPerCm;
            if (step.opened) {
                Play(g_sounds.boltOpen);
                Pulse(1, 0.5f);
                g_fallChamber = -1;
                if (g_perChamber) {
                    // Only the spent cases come out, together; the live rounds stay in their chambers and in the count.
                    g_fallChambers = sets.spent;
                    g_ejectPending = sets.spent != 0;
                    REX::INFO("reload: breech open: {} spent out, {} live staying in their chambers; count {}, carried {}", SpentSince(g_loadedAtClose, count), count, count, carriedNow());
                    g_loadedAtClose = count;
                } else {
                    // A load of them all comes out whole, as the game's own reload has it, live rounds and all.
                    const int live = count;
                    g_openedSpent = live == 0;
                    if (live > 0) {
                        setCount(0);
                        if (!s.reloadBreechKeepsRounds) TakeRounds(player, live);
                    }
                    g_fallChambers = 0xFF;
                    g_ejectPending = g_loadIn;
                    REX::INFO("reload: breech open: {} live rounds out{}; carried {}", live, live > 0 ? (s.reloadBreechKeepsRounds ? ", back in the inventory" : ", lost") : "", carriedNow());
                }
            }
            if (gripPressed && was == BreechPhase::Open && atShoulder && !step.taken)
                REX::INFO("reload: no load to take: {} loaded of {}, carried {}{}", count, g_capacity, bin.carried, grab::Holding(0) ? ", and the hand's holding something" : "");
            if (step.taken) {
                g_fall.active = false;
                g_openedSpent = false;
                Play(g_soundTake);
                Pulse(0, 0.7f);
                REX::INFO("reload: took {}, the hand at {:.0f} right, {:.0f} forward, {:.0f} up from the head; carried {}", g_perChamber ? std::format("a shell for chamber {}", next) : std::string("a load"),
                    fromRight, fromForward, fromUp, bin.carried);
            }
            if (step.loaded) {
                const int into = next;
                setCount(g_perChamber ? BreechLoaded(true, count, g_capacity, carriedNow()) : std::min(g_capacity, carriedNow()));
                g_loadIn = true;
                g_ejectPending = false;
                g_fall.active = false;
                Play(g_sounds.magIn);
                Pulse(0, 1.0f);
                REX::INFO("reload: the load in{}, {:.1f} cm from its place: count {} (capacity {}, carried {})", g_perChamber ? std::format(" chamber {}", into) : std::string(), toLoad / kUnitsPerCm, count, g_capacity, carriedNow());
            }
            if (step.dropped) {
                if (atShoulder) REX::INFO("reload: the load put back over the shoulder");
                else {
                    g_fall = DropFall(held.t);
                    g_fallTurn = held.r;
                    g_fallChambers = g_perChamber && next >= 0 ? static_cast<std::uint8_t>(1u << next) : std::uint8_t{ 0xFF };
                    g_fallChamber = g_perChamber ? next : -1;
                    REX::INFO("reload: let the load go, {:.1f} cm from its place{}", toLoad / kUnitsPerCm, g_breechShare < 1.0f ? ", the breech not yet open" : "");
                }
            }
            if (step.closed) {
                g_loadedAtClose = count;
                Play(g_sounds.boltClose);
                Pulse(1, 0.7f);
                REX::INFO("reload: breech closed by {}, the muzzle at {:.0f} degrees: count {}", tap ? "the eject button" : "a flick", elevation, count);
            }

            g_breechShare = Toward(g_breechShare, g_breechState.phase == BreechPhase::Closed ? 0.0f : 1.0f, dt, s.reloadBreechOpenSeconds);
            // What was in it comes out once it's all the way open, back along the opener's own line (the barrels', tipped with them) and then
            // falling; shut first, it falls from there.
            const Xform loadNow = loadAt(g_breechShare);
            if (g_ejectPending && (g_breechShare >= 1.0f || g_breechState.phase == BreechPhase::Closed)) {
                g_ejectPending = false;
                if (!g_perChamber) g_loadIn = false;
                g_fall = EjectFall(0, ejectSpeed);
                g_fallTurn = loadNow.r;
                g_ejectorAge = 0;
                Play(g_sounds.magOut);
                if (s.reloadLog) REX::INFO("reload: {} out", g_perChamber ? "the spent shells fall" : "the load falls");
            }
            if (g_fall.active && !g_fall.free) g_fallTurn = loadNow.r;
            if (StepFall(g_fall, dt, loadNow.t, m::Normalized(m::Mul(loadNow.r, m::Vec3{ 0, -1, 0 })), parts.loadLength, player->data.location.z, kGravity) && s.reloadLog)
                REX::INFO("reload: the load clear of the gun after {:.3f} s", g_fall.age);
            if (g_fall.active && g_fall.age > s.reloadDropSeconds) g_fall.active = false;

            // [Reload] bHammers, the user's NVVR design (Cock in nvvr-hands/src/Magazine.cpp): after a shot the hammer's down and the trigger
            // only clicks; the left grip within fHammerReachCm of its pivot takes it, and drawn fHammerPullCm back or down, it's cocked. Not
            // while it's open. How far it falls is the game's own, once its fire animation has shown it; sHammerTurn until then.
            HammerFall fall;
            bool hammerWants = false;
            const m::Vec3 palm = hands::Apply(left, { s.reloadPalm, 0, 0 });
            const m::Vec3 hammerAt = hands::Apply(gunFrame, parts.hammerOn.t);
            const float toHammer = m::Length(m::Sub(palm, hammerAt));
            if (g_hammerGun) {
                HammerFall seen;
                { std::scoped_lock l(g_mutex); seen = g_hammerSeen; }
                auto& known = g_hammerFall[g_form];
                if (seen.serial == static_cast<std::uint32_t>(g_serial) && seen.degrees >= 10 && seen.degrees > known.degrees + 1) {
                    known = seen;
                    REX::INFO("reload: the game's animation drops this hammer {:.0f} degrees about ({:.2f} {:.2f} {:.2f}) of its own", known.degrees, known.axis.x, known.axis.y, known.axis.z);
                }
                if (known.degrees >= 10) fall = known;
                else if (!ParseHammerTurn(s.reloadHammerTurn, fall.axis, fall.degrees)) fall.degrees = 0;
            }
            if (g_hammerGun && fall.degrees > 0) {
                const bool atHammer = toHammer <= s.reloadHammerReachCm * kUnitsPerCm && g_breechState.phase == BreechPhase::Closed;
                if (!g_hammer.held) g_hammerGrab = handInGun;
                // [Reload] bHammerFallsOnFire: the gun's own WeaponFire lets the hammer fall when the count wasn't seen to drop with it within
                // 0.3 s. In the user's weapon test of 27 November the Pipe Revolver read 0 loaded through its first three shots, so its
                // hammer stayed cocked by hand and the game's animation thumbed it back after each.
                {
                    static std::int64_t s_fireSeen = 0;
                    static bool s_firePending = false;
                    const std::int64_t fireAt = g_hammerFireAt.load();
                    if (fireAt != s_fireSeen) { s_fireSeen = fireAt; s_firePending = fireAt != 0; }
                    if (s_firePending && NowMs() - fireAt > 300) {
                        s_firePending = false;
                        if (s.reloadHammerFallsOnFire && g_hammer.cocked && !g_hammer.held && g_hammerFellAt.load() < fireAt - 500) {   // no fall by the count about it
                            HammerFell(g_hammer);
                            g_hammerFellAt = NowMs();
                            ++g_hammerShots;
                            if (s.reloadLog) REX::INFO("reload: the hammer down by the gun's own shot, the count not seen to drop ({}): shot {} ([Reload] bHammerFallsOnFire)", count, g_hammerShots);
                        }
                    }
                }
                const bool wasDown = !g_hammer.cocked;
                // bHammerFlick: the gun hand's thumb (its grip and a flick back of its stick, Input.cpp) cocks it at once.
                if (g_hammerThumbAsked.exchange(false) && s.reloadHammerFlick && g_breechState.phase == BreechPhase::Closed && ThumbHammer(g_hammer)) {
                    if (const std::uint32_t sound = FormOf(s.reloadHammerSound); sound != 0) Play(sound);
                    else Play(g_sounds.boltClose);
                    Pulse(1, 0.7f);
                    if (s.reloadHammerThumbStroke) g_thumbStrokeAt = NowMs();
                    REX::INFO("reload: the hammer thumbed back by the gun hand: ready to fire{}", s.reloadHammerThumbStroke ? "; the thumb's stroke drawn ([Reload] bHammerThumbStroke)" : "");
                }
                const HammerStep hs = StepHammer(g_hammer, gripPressed, grip, atHammer, HammerAlong(handInGun, g_hammerGrab), s.reloadHammerPullCm * kUnitsPerCm);
                if (hs.grabbed) {
                    Pulse(0, 0.5f);
                    REX::INFO("reload: the hammer taken, {:.1f} cm from it", toHammer / kUnitsPerCm);
                } else if (gripPressed && wasDown && !g_hammer.held && toHammer <= 3 * s.reloadHammerReachCm * kUnitsPerCm)
                    REX::INFO("reload: the grip missed the hammer, {:.1f} cm from it (it's taken within {:.0f})", toHammer / kUnitsPerCm, s.reloadHammerReachCm);
                if (hs.cocked) {
                    if (const std::uint32_t sound = FormOf(s.reloadHammerSound); sound != 0) Play(sound);
                    else Play(g_sounds.boltClose);
                    Pulse(0, 0.7f);
                    Pulse(1, 0.7f);
                    REX::INFO("reload: the hammer cocked: ready to fire");
                }
                if (hs.letGo) REX::INFO("reload: the hammer let go, {}", g_hammer.cocked ? "cocked" : "short of cocked: down again");
                hammerWants = g_hammer.held || (atHammer && !g_hammer.cocked);
                if (s.reloadHammerFlick && !g_hammer.cocked && !g_hammer.held && count > 0 && g_breechState.phase == BreechPhase::Closed) g_hammerThumbableAt = NowMs();
                if (!g_hammer.cocked) g_hammerDownAt = NowMs();
            } else g_hammer = {};
            const bool hammerDown = !g_hammer.cocked && count > 0;
            const bool withhold = g_breechState.phase != BreechPhase::Closed || hammerDown;
            g_withholdTrigger = withhold;
            {   // The trigger while it's open, or the hammer's down: the game's own click for a gun with nothing to fire. Not the press that
                // fired the shot that let the hammer fall.
                static bool s_was = false, s_withheldWas = false;
                const bool pulled = (input::PlayButtons(s.controlHand[0], frame.hand[s.controlHand[0]].buttons) & kTrigger) != 0;   // not a menu's click
                if (withhold && s_withheldWas && pulled && !s_was) {
                    if (const auto gun = EquippedGun(player); gun.instance) Play(gun.instance->attackFailSound);
                    if (s.reloadLog) REX::INFO("reload: the trigger with {}", g_breechState.phase != BreechPhase::Closed ? "the breech open" : "the hammer down");
                }
                s_was = pulled;
                s_withheldWas = withhold;
            }

            // A learned ejector pushes out and back as the load's thrown out, over fBreechEjectorSeconds: out in the first half, back in the second.
            float ejector = 0;
            if (g_ejectorAge >= 0) {
                g_ejectorAge += dt;
                const float whole = s.reloadBreechEjectorSeconds;
                if (whole <= 0 || g_ejectorAge >= whole) g_ejectorAge = -1;
                else ejector = 1.0f - std::fabs(2.0f * g_ejectorAge / whole - 1.0f);
            }
            Wanted out;
            out.ejector = ejector;
            out.hammerByHand = g_hammerGun && fall.degrees > 0;
            out.hammerShare = g_hammer.share;
            if (const ThumbStroke st = StrokeNow(); st.on) out.hammerShare = std::min(out.hammerShare, st.hammer);   // bHammerThumbStroke: drawn back by the thumb
            out.hammerAxis = fall.axis;
            out.hammerDegrees = fall.degrees;
            out.hammerShots = g_hammerShots;
            out.breech = g_opening.degrees * g_breechShare;
            out.breechAxis = g_opening.about;
            out.breechShift = m::Scale(g_opening.shift, g_breechShare);
            if (g_breechState.phase == BreechPhase::Held) out.magazine = Shown::kHeld;
            else if (g_fall.active) {
                out.magazine = Shown::kFalling;
                out.falling.r = g_fallTurn;
                out.falling.t = g_fall.at;
                out.falling.s = gunFrame.s;
            } else out.magazine = g_loadIn ? Shown::kInPlace : Shown::kHidden;
            if (g_perChamber) {
                // Each chamber: in place with a round or a case in it (the cases thrown out stay until they fall), the next in the hand.
                const ChamberSets inGun = ChambersNow(count, g_loadedAtClose, parts.chambers);
                out.chambersIn = static_cast<std::uint8_t>(inGun.live | inGun.spent | (g_ejectPending ? g_fallChambers : 0));
                out.chamberHeld = g_breechState.phase == BreechPhase::Held ? next : -1;
                out.chambersFalling = g_fall.active ? g_fallChambers : 0;
                out.fallingFromHand = g_fall.active && g_fallChamber >= 0;
                // Spent: the cases in the gun, and those thrown out, not a shell let go of from the hand.
                out.chambersSpent = static_cast<std::uint8_t>(inGun.spent | (g_ejectPending || (g_fall.active && g_fallChamber < 0) ? g_fallChambers : 0));
            } else {
                out.chambersIn = out.magazine == Shown::kInPlace ? 0xFF : 0;
                out.chamberHeld = -1;
                out.chambersFalling = out.magazine == Shown::kFalling ? 0xFF : 0;
                out.fallingFromHand = false;
                // A load of them all is spent shut with nothing left to fire, or opened with nothing live in it until it's thrown out.
                const bool spent = out.magazine == Shown::kInPlace ? (g_breechState.phase == BreechPhase::Closed ? count == 0 : g_ejectPending && g_openedSpent)
                    : out.magazine == Shown::kFalling && g_openedSpent;
                out.chambersSpent = spent ? 0xFF : 0;
            }
            Publish(out);

            const bool wants = g_breechState.phase == BreechPhase::Held || hammerWants
                || (g_breechState.phase == BreechPhase::Open && !grab::Holding(0) && atShoulder && count < g_capacity && carriedNow() > count);
            g_owns = OwnsGrip(wants, grip, g_latched);
            g_breechLast = static_cast<int>(player->GetCurrentAmmoCount(index));

            if (s.reloadLog) {
                g_logClock += dt;
                if (g_logClock >= 0.5f) {
                    g_logClock = 0;
                    REX::INFO("reload: breech {} open {:.2f}, count {} carried {}, load {}; {:.1f} cm from its place; muzzle at {:.0f}; left {:.0f} right {:.0f} forward {:.0f} up, shoulder {}; button {} grip {} target {} owns {}; trigger withheld {}",
                        static_cast<int>(g_breechState.phase), g_breechShare, count, carriedNow(),
                        g_perChamber ? std::format("in chambers {:08b} live, {:08b} spent, next {}{}", sets.live, sets.spent, next, g_fall.active ? ", falling" : "") : std::string(g_loadIn ? "in" : g_fall.active ? "falling" : "out"), toLoad / kUnitsPerCm, elevation,
                        fromRight, fromForward, fromUp, atShoulder, button, grip, target, g_owns.load(), withhold);
                    // Where the left controller would put a held load on its place in the open gun, as the head has it: a fake hand's place for tests.
                    hands::FromHead toPlace;
                    if (hands::GameMoveFromHead(m::Sub(onOpenerAt(placeOn, 1).t, held.t), toPlace))
                        REX::INFO("reload:   for the left controller: the load's place at {:.1f} right, {:.1f} up, {:.1f} forward of the head", fromRight + toPlace.right, fromUp + toPlace.up, fromForward + toPlace.forward);
                    // And where it would put the palm on the hammer.
                    if (g_hammerGun) {
                        hands::FromHead toHammerFrom;
                        if (hands::GameMoveFromHead(m::Sub(hammerAt, palm), toHammerFrom))
                            REX::INFO("reload:   the hammer {}{}, {:.1f} cm from the palm; for the left controller: at {:.1f} right, {:.1f} up, {:.1f} forward of the head", g_hammer.cocked ? "cocked" : "down",
                                g_hammer.held ? std::format(", held {:.2f} back", g_hammer.share) : std::string(), toHammer / kUnitsPerCm, fromRight + toHammerFrom.right, fromUp + toHammerFrom.up, fromForward + toHammerFrom.forward);
                    }
                }
            }
            return;
        }

        const RE::BGSEquipIndex index = EquipIndex();
        int count = static_cast<int>(player->GetCurrentAmmoCount(index));
        const bool newGun = g_gun.weapon != g_serial;
        if (newGun) {
            g_settle = 0;
            g_fall = {};
            g_slide = {};
            g_lever = {};
            g_bolt = {};
        } else if (g_settle > 0) {
            g_settle -= dt;
            if (count > g_gun.last) {
                REX::INFO("reload: the game refilled it to {}: back to {}", count, g_gun.last);
                player->SetCurrentAmmoCount(index, static_cast<std::uint32_t>(g_gun.last));
                count = g_gun.last;
                g_said = count;
            }
        }

        // Putting a gun away empties it a frame or so before it's gone. That isn't a shot: the rules wait a moment, and if the gun goes, it's kept as it was.
        if (count == 0 && g_gun.last > 1 && !newGun && g_zeroed < kZeroedSeconds) {
            if (g_zeroed == 0 && s.reloadLog) REX::INFO("reload: emptied from {} at once: waiting to see if it's being put away", g_gun.last);
            g_zeroed += dt;
            return;
        }
        g_zeroed = 0;

        Frame in;
        in.weapon = g_serial;
        in.manual = true;
        in.single = g_single;
        in.cell = g_cell || g_ammoModel;   // sAmmoModelWeapons: no chamber, lever or bolt between a round and the count
        in.whole = g_ammoWhole;
        // [Reload] bWorkLever: each shot leaves the lever to be worked, by the wrist, not the left hand. bWorkPump: the pump, by the off hand.
        const bool cocking = leverGun && (g_pump || s.reloadWorkLever);
        const bool bolting = g_bolting;   // bWorkBolt
        in.cocking = cocking || bolting;
        in.emptyCounts = s.reloadEmptyTubeCounts;
        // [Reload] sLatches: the off hand's grip near the latch's hinge takes it, and the hand going round the hinge's axis turns it, from shut
        // to its open, and back; let go, it stays. With it short of fLatchOpenShare open the magazine doesn't come out or go in. The user's
        // weapon test of 27 November: "It would be nice if the player had to move the 'latch' out of the way of the fusion core slot when
        // reloading. Same goes for the baseball gun".
        bool latchShut = false, atLatch = false;
        g_latchOn = parts.latch && !g_single;
        if (g_latchOn) {
            if (g_latch.serial != g_serial) g_latch = { false, 0, 0, g_serial };
            const m::Vec3 palm = hands::Apply(left, { s.reloadPalm, 0, 0 });
            const m::Vec3 pivot = hands::Apply(gunFrame, parts.latchOn.t);
            // From the hinge along the handle to its far end, turned as it's drawn: the grip's nearest point on that.
            Xform turned = parts.latchOn;
            turned.r = m::Mul(turned.r, CrankTurn(parts.latchAxis, g_latch.angle));
            const m::Vec3 far = s.reloadLatchHandle ? hands::Apply(gunFrame, hands::Apply(turned, parts.latchFar)) : pivot;   // [Reload] bLatchHandle
            const m::Vec3 along = m::Sub(far, pivot);
            const float length2 = m::Dot(along, along);
            const float share = length2 > 1e-6f ? std::clamp(m::Dot(m::Sub(palm, pivot), along) / length2, 0.0f, 1.0f) : 0.0f;
            const float toLatch = m::Length(m::Sub(palm, m::Add(pivot, m::Scale(along, share))));
            atLatch = toLatch <= s.reloadLatchReachCm * kUnitsPerCm;
            const m::Vec3 axisOnGun = m::Mul(parts.latchOn.r, parts.latchAxis);
            float degrees = 0;
            const bool known = CrankAngle(hands::Apply(hands::Inverse(gunFrame), palm), parts.latchOn.t, axisOnGun,
                s.reloadCrankRadiusCm * kUnitsPerCm / std::max(gunFrame.s, 0.01f), degrees);
            const float lo = std::min(0.0f, parts.latchDegrees), hi = std::max(0.0f, parts.latchDegrees);
            if (!g_latch.held && gripPressed && atLatch) {
                g_latch.held = true;
                g_latch.prev = degrees;
                Pulse(0, 0.5f);
                REX::INFO("reload: the latch taken, {:.1f} cm from its handle, {:.0f} % of the way from the hinge, {:.0f} of its {:.0f} degrees open ([Reload] sLatches)", toLatch / kUnitsPerCm,
                    share * 100, g_latch.angle, parts.latchDegrees);
            } else if (gripPressed && !g_latch.held && toLatch <= 3 * s.reloadLatchReachCm * kUnitsPerCm && s.reloadLog)
                REX::INFO("reload: the grip missed the latch, {:.1f} cm from its handle, {:.1f} from its hinge (it's taken within {:.0f})", toLatch / kUnitsPerCm,
                    m::Length(m::Sub(palm, pivot)) / kUnitsPerCm, s.reloadLatchReachCm);
            if (g_latch.held && !grip) {
                g_latch.held = false;
                REX::INFO("reload: the latch let go at {:.0f} of its {:.0f} degrees: {}", g_latch.angle, parts.latchDegrees,
                    std::fabs(g_latch.angle) >= s.reloadLatchOpenShare * std::fabs(parts.latchDegrees) ? "open" : "shut");
            }
            if (g_latch.held && known) {
                float d = degrees - g_latch.prev;
                while (d > 180) d -= 360;
                while (d < -180) d += 360;
                g_latch.prev = degrees;
                const float was = g_latch.angle;
                g_latch.angle = std::clamp(g_latch.angle + d, lo, hi);
                const bool openNow = std::fabs(g_latch.angle) >= s.reloadLatchOpenShare * std::fabs(parts.latchDegrees);
                if (openNow != (std::fabs(was) >= s.reloadLatchOpenShare * std::fabs(parts.latchDegrees))) {
                    Pulse(0, 0.6f);
                    REX::INFO("reload: the latch turned {} ({:.0f} of {:.0f} degrees)", openNow ? "open" : "shut", g_latch.angle, parts.latchDegrees);
                }
            }
            latchShut = std::fabs(g_latch.angle) < s.reloadLatchOpenShare * std::fabs(parts.latchDegrees);
            // Where the left controller would put the palm on the hinge, as the head has it: a fake hand's place for tests.
            static float s_latchClock = 0;
            if (s.reloadLog && (s_latchClock += dt) >= 0.5f) {
                s_latchClock = 0;
                hands::FromHead toHinge, axisHead;
                const bool where = hands::GameMoveFromHead(m::Sub(pivot, palm), toHinge) &&
                                   hands::GameMoveFromHead(m::Scale(m::Normalized(m::Mul(gunFrame.r, axisOnGun)), 10 * kUnitsPerCm), axisHead);
                REX::INFO("reload: latch {}, {:.0f} of {:.0f} degrees, the hand at {:.0f}{} round it, {:.1f} cm from the hinge{}", g_latch.held ? "held" : "free",
                    g_latch.angle, parts.latchDegrees, degrees, known ? "" : " (on the axis)", toLatch / kUnitsPerCm,
                    where ? std::format(", for the left controller at {:.1f} right, {:.1f} up, {:.1f} forward of the head, its axis ({:.2f} {:.2f} {:.2f}) right, up, forward",
                                fromRight + toHinge.right, fromUp + toHinge.up, fromForward + toHinge.forward, axisHead.right / 10, axisHead.up / 10, axisHead.forward / 10)
                          : std::string());
            }
        }
        if (g_single) {
            // The eject button does nothing on these, but open and shut a cover ([Reload] bCoverOnEject).
            if (Eject(g_tap, button, target, dt, s.reloadTapSeconds) && g_coverOnEject && g_coverSeen) {
                g_coverOpen = !g_coverOpen;
                g_coverFlick = {};
                Play(g_coverOpen ? g_sounds.boltOpen : g_sounds.boltClose);   // silent before (the user's play test of 3 December, the Railway Rifle)
                REX::INFO("reload: the cover {} by the eject button ([Reload] bCoverOnEject)", g_coverOpen ? "opened" : "shut");
            }
            // [Reload] bCoverFlickShuts: an open cover shuts with a flick of the muzzle up too, as a breech does (fFlickDegrees within
            // fFlickSeconds). "It should close with an upwards wrist flick" (the user's weapon test of 28 November, the Railway Rifle).
            if (g_coverOnEject && g_coverSeen && g_coverOpen && s.reloadCoverFlickShuts && s.reloadFlickDegrees > 0) {
                const m::Vec3 muzzle = m::Normalized(m::Mul(gunFrame.r, m::Vec3{ 0, 1, 0 }));
                const float elevation = std::asin(std::clamp(muzzle.z, -1.0f, 1.0f)) * 57.29578f;
                if (StepFlick(g_coverFlick, dt, elevation, s.reloadFlickSeconds, s.reloadFlickDegrees)) {
                    g_coverOpen = false;
                    Play(g_sounds.boltClose);
                    REX::INFO("reload: the cover shut by a flick, the muzzle up to {:.0f} degrees ([Reload] bCoverFlickShuts)", elevation);
                }
            } else {
                g_coverFlick = {};
            }
        } else if (s.reloadPullOut) {
            const HoldStep held = EjectHold(g_hold, button, target);
            in.eject = held.press;
            in.ejectHeld = held.held;
        } else {
            in.eject = Eject(g_tap, button, target, dt, s.reloadTapSeconds);
        }
        in.pullOut = s.reloadPullOut;
        in.loseDropped = s.reloadLoseDropped && !g_gameCount;   // sGameCountWeapons: a core's charge isn't rounds to take
        in.atMagazine = heldFree <= s.reloadPullReachCm * kUnitsPerCm;
        in.grip = grip && !g_latch.held;   // sLatches: the latch's grip isn't the magazine's
        // A queued mod (bQueuedModsWait) to be made with the magazine out: the take waits for it.
        static bool s_heldSaid = false;
        if (in.grip && QueuedModHoldsTake()) {
            in.grip = false;
            if (!s_heldSaid && s.reloadLog) REX::INFO("reload: the grip's take waits for the queued mod");
            s_heldSaid = true;
        } else s_heldSaid = false;
        // sLatches: with the latch shut the magazine stays in.
        if (latchShut && (in.eject || in.ejectHeld)) {
            static std::int64_t s_saidAt = 0;
            if (in.eject && NowMs() - s_saidAt > 1000) {
                s_saidAt = NowMs();
                Pulse(0, 0.3f);
                REX::INFO("reload: the eject with the latch shut ({:.0f} of {:.0f} degrees): the magazine stays in ([Reload] sLatches)", g_latch.angle, parts.latchDegrees);
            }
            in.eject = in.ejectHeld = false;
        }
        // bTakeWithBoltOpen: a bolt-fed gun's round goes in only through the open bolt, so none is taken while it's shut.
        const bool boltShut = s.reloadTakeWithBoltOpen && g_boltFed && !g_bolt.back;
        in.atShoulder = atShoulder && !boltShut;
        // [Reload] bBoltShutCue: the grip pressed over the shoulder then, with room in the gun, is answered: a long pulse in that hand and a
        // line in the log. In the user's weapon test of 27 November (the Pipe Bolt-Action, 23:39:44 to 23:39:54) the bolt was worked, let go
        // shut, and the grip pressed over the shoulder again and again, each refused with nothing to say so: "Nothing comes from over my
        // shoulder".
        {
            static bool s_cueWas = false;
            const bool cue = s.reloadBoltShutCue && boltShut && atShoulder && grip && count < g_capacity;
            if (cue && !s_cueWas) {
                if (s.reloadHaptics)
                    if (auto* const headset = GetHeadset()) headset->Haptic(1 - s.gunHand, s.reloadBoltShutCueSeconds, std::clamp(s.reloadHapticStrength, 0.0f, 1.0f));
                REX::INFO("reload: a round asked for over the shoulder with the bolt shut: none given; the bolt drawn back and let go there opens the way ([Reload] bTakeWithBoltOpen, bBoltShutCue)");
            }
            s_cueWas = cue;
        }
        // [Reload] bMagazineInCue: on a magazine gun, the grip over the shoulder with the magazine still in is answered the same way. The
        // user's play test of 2 December (the Remington Model 700, 18:29:20 to 18:29:39): eleven presses there, nine with the bolt left
        // open, the empty magazine never ejected, each refused (Phase::In) with nothing to say so.
        {
            static bool s_inCueWas = false;
            const bool cue = s.reloadMagazineInCue && !g_single && g_gun.phase == Phase::In && atShoulder && grip;
            if (cue && !s_inCueWas) {
                if (s.reloadHaptics)
                    if (auto* const headset = GetHeadset()) headset->Haptic(1 - s.gunHand, s.reloadBoltShutCueSeconds, std::clamp(s.reloadHapticStrength, 0.0f, 1.0f));
                REX::INFO("reload: a magazine asked for over the shoulder with one in the gun ({} loaded): none given; [Reload] sEject drops it first (bMagazineInCue)", count);
            }
            s_inCueWas = cue;
        }
        // bCollide: only up the well, and nearly home. Otherwise near enough is in.
        // sBoltFedWeapons: the way in is open only with the bolt back.
        in.atWell = g_single ? toNear <= (g_gateCm > 0 ? g_gateCm : s.reloadGateCm) * kUnitsPerCm && (!g_boltFed || g_bolt.back) && (!g_coverOnEject || !g_coverSeen || g_coverOpen)
                  : !g_pulling && !gunHidden && !latchShut && (collide ? placed.inWell && placed.depth <= s.reloadSeatCm * kUnitsPerCm : toWell <= insertUnits);
        // sLatches: a magazine that would have gone in but for the shut latch is answered, once a time it's there.
        {
            static bool s_latchRefusedWas = false;
            const bool refused = latchShut && g_gun.phase == Phase::Held && !g_pulling && !gunHidden &&
                                 (collide ? placed.inWell && placed.depth <= s.reloadSeatCm * kUnitsPerCm : toWell <= insertUnits);
            if (refused && !s_latchRefusedWas) {
                Pulse(0, 0.3f);
                REX::INFO("reload: the magazine at the well with the latch shut ({:.0f} of {:.0f} degrees): it doesn't go in ([Reload] sLatches)", g_latch.angle, parts.latchDegrees);
            }
            s_latchRefusedWas = refused;
        }
        in.count = count;
        in.capacity = g_capacity;
        in.extraInChamber = g_extraRound;
        in.carried = (g_single || g_gun.phase != Phase::In || in.eject) && g_ammo ? static_cast<int>(player->GetInventoryObjectCount(g_ammo)) : 0;

        if (count != g_said) {
            if (s.reloadLog) REX::INFO("reload: count {} to {}", g_said, count);
            g_said = count;
        }
        const bool shot = g_gun.weapon == g_serial && count < g_gun.last;   // as Update reads one
        const Step step = Update(g_gun, in);
        if (shot && bolting) {
            ++g_boltShots;
            g_spentCase = s.reloadBoltHoldsShot;   // bBoltHoldsShot: its case waits in the chamber for the hand
        }
        if (shot && g_pump) g_spentCase = true;   // bWorkPump: the shell's thrown out as the hand draws the forend back
        if (step.setCount >= 0) {
            player->SetCurrentAmmoCount(index, static_cast<std::uint32_t>(step.setCount));
            g_said = step.setCount;
        }
        // sGameCountWeapons: the count the core had as it came out is kept, and as one's seated it's given back and the game's own reload
        // (PlayerCharacter::ReloadWeapon, ID 2232907) loads the fullest core it carries, as its reload would: what the item's charge says.
        if (g_gameCount && (step.eject || step.loose)) g_gameKept = count;
        if (g_gameCount && step.insert) {
            const int kept = std::max(g_gameKept, 0);
            const int carriedBefore = g_ammo ? static_cast<int>(player->GetInventoryObjectCount(g_ammo)) : 0;
            player->SetCurrentAmmoCount(index, static_cast<std::uint32_t>(kept));
            const auto equipped = EquippedGun(player);
            bool reloaded = false;
            if (equipped.form) {
                const RE::BGSObjectInstanceT<RE::TESObjectWEAP> instance{ equipped.form, equipped.instance };
                reloaded = player->ReloadWeapon(std::addressof(instance), EquipIndex());
            }
            const int after = static_cast<int>(player->GetCurrentAmmoCount(index));
            g_gun.last = after;   // the game's write, made for the rules: not a shot, nor a reload of its own
            g_said = after;
            g_gameKept = -1;
            REX::INFO("reload: the game's reload for the seated core: count {} given back, {} after (it said {}); carried {} to {}", kept, after, reloaded,
                carriedBefore, g_ammo ? static_cast<int>(player->GetInventoryObjectCount(g_ammo)) : 0);
        }
        if (newGun) {
            // As it was before its queued mod was made (QueueGunMod), whatever its ammo now; else as it was put away, in the same ammo.
            KeptGun sent;
            KeptFall fell;
            const bool wasSent = TakeSentKept(g_form, sent, &fell);
            if (wasSent && fell.fall.active) {   // the magazine it dropped, still falling or lying where it fell
                g_fall = fell.fall;
                g_fallTurn = fell.turn;
                g_landFrom = fell.landFrom;
                g_landTo = fell.landTo;
                g_dropFloor = fell.floor;
                g_dropLayer = fell.layer;
            }
            const auto found = wasSent || !s.reloadKeepCount ? g_kept.end() : g_kept.find(KeptKeyNow());
            const KeptGun* keptFrom = wasSent ? &sent : found != g_kept.end() && found->second.ammo == g_ammo ? &found->second : nullptr;
            if (keptFrom) {
                const int restored = Restore(g_gun, keptFrom->kept, g_capacity, static_cast<int>(player->GetInventoryObjectCount(g_ammo)));
                player->SetCurrentAmmoCount(index, static_cast<std::uint32_t>(restored));
                g_said = restored;
                g_settle = kSettleSeconds;
                // A grip held through the change, the take at the shoulder that waited for it (QueuedModHoldsTake), takes on the next frame:
                // a new gun's first frame counts a grip already held as no press.
                if (wasSent) g_gun.gripWas = false;
                if (wasSent)
                    REX::INFO("reload: back after its queued mod: {} loaded of {:08X} (it was {:08X}), and the game gave it {}. Magazine {}, chambered {}, {} waiting", restored,
                        g_ammo ? g_ammo->GetFormID() : 0, sent.ammo ? sent.ammo->GetFormID() : 0, count, g_gun.phase == Phase::In ? "in" : "out", g_gun.chambered, g_gun.waiting);
                else
                    REX::INFO("reload: drawn again: {} loaded, and the game gave it {}. Magazine {}, {} waiting", restored, count, g_gun.phase == Phase::In ? "in" : "out", g_gun.waiting);
            }
        }

        // bLoseDropped: the rounds of a magazine out of the gun, out of the inventory and back.
        const auto carriedNow = [&] { return g_ammo ? static_cast<int>(player->GetInventoryObjectCount(g_ammo)) : 0; };
        if (step.removeRounds > 0 || step.addRounds > 0) {
            const int before = carriedNow();
            TakeRounds(player, step.removeRounds);
            GiveRounds(player, step.addRounds);
            REX::INFO("reload: {} {} rounds {} the inventory: carried {} to {}, the gun's count {}", step.removeRounds > 0 ? "took" : "put back",
                step.removeRounds > 0 ? step.removeRounds : step.addRounds, step.removeRounds > 0 ? "out of" : "into", before, carriedNow(),
                player->GetCurrentAmmoCount(index));
        }

        // The magazine leaves the gun, or the hand. Out of the gun it slides out along the well first (fEjectSpeed), with the gun.
        const float ejectSpeed = s.reloadEjectSpeed * 100.0f * kUnitsPerCm;
        if (step.eject) g_fall = EjectFall(0, ejectSpeed);
        if (step.drop) {
            if (collide && placed.inWell) g_fall = EjectFall(placed.depth, ejectSpeed);   // let go of part way up the well: out along it
            else {
                g_fall = DropFall(heldWorld.t);
                g_fallTurn = heldWorld.r;
            }
        }
        if (step.eject) {
            Play(g_sounds.magOut);
            Pulse(1, 0.5f);
            REX::INFO("reload: eject: {} loaded, now {} (chambered {}, carried {}); it drops{}", count, step.setCount, g_gun.chambered, carriedNow(),
                s.reloadLoseDropped ? ", and what was in it is lost" : "");
        }
        if (step.loose) {
            Play(g_sounds.magOut);
            Pulse(1, 0.5f);
            REX::INFO("reload: magazine freed with {} rounds: {} loaded, now {} (chambered {}); held by the eject button for the other hand", g_gun.magazine, count,
                step.setCount, g_gun.chambered);
        }
        if (step.pull) {
            g_pullOffset = heldAlong;
            g_pulling = true;
            Pulse(0, 0.7f);
            REX::INFO("reload: the loose magazine taken by the hand, {:.1f} cm from it ({:.1f} out along the well), {} rounds in it", heldFree / kUnitsPerCm,
                heldAlong / kUnitsPerCm, g_gun.magazine);
        }
        if (step.stow) {
            Play(g_soundTake);
            Pulse(0, 0.7f);
            REX::INFO("reload: {} put back over the shoulder; carried {}", g_single ? "the round" : "magazine", carriedNow());
        }
        if (step.take) {
            g_fall.active = false;
            Play(g_soundTake);
            Pulse(0, 0.7f);
            if (g_single) REX::INFO("reload: took a round, the hand at {:.0f} right, {:.0f} forward, {:.0f} up from the head; the gun's count {}, {} waiting", fromRight, fromForward, fromUp, count, g_gun.waiting);
            else REX::INFO("reload: took a magazine with {} rounds, the hand at {:.0f} right, {:.0f} forward, {:.0f} up from the head", g_gun.magazine, fromRight, fromForward, fromUp);
        }
        if (step.drop) REX::INFO("reload: let the {} go, {:.1f} cm from the {}{}; carried {}", g_single ? "round" : "magazine", toWell / kUnitsPerCm, g_single ? "gate" : "well", collide && placed.inWell ? ", in it" : "", carriedNow());
        if (step.insert) {
            g_fall.active = false;
            Play(g_sounds.magIn);
            Pulse(0, 1.0f);
            if (g_ammoModel) ++g_ammoInserts;
            if (g_ammoModel) REX::INFO("reload: {} in through the gate, {:.1f} cm from it{}: count {}, ready (capacity {}, carried {})", g_ammoWhole ? "the load" : "a round", toWell / kUnitsPerCm,
                nearGun ? std::format(", {:.1f} from the gun's box (sGateNearGun)", toNear / kUnitsPerCm) : std::string(), player->GetCurrentAmmoCount(index), g_capacity, carriedNow());
            else if (g_single) REX::INFO("reload: a round in through the gate, {:.1f} cm from it: count {}, chambered {}, {} waiting for the {} (capacity {}, carried {})", toWell / kUnitsPerCm, player->GetCurrentAmmoCount(index), g_gun.chambered, g_gun.waiting, g_boltFed ? "bolt" : g_pump ? "pump" : "lever", g_capacity, carriedNow());
            else if (g_cell) REX::INFO("reload: seated {:.1f} cm from the well: count {}, a cell with no slide (capacity {}, carried {})", toWell / kUnitsPerCm, player->GetCurrentAmmoCount(index), g_capacity, carriedNow());
            else REX::INFO("reload: seated {:.1f} cm from the well: count {}, {} waiting for the slide (capacity {}, carried {})", toWell / kUnitsPerCm, step.setCount, g_gun.waiting, g_capacity, carriedNow());
            if (!g_single && !g_ammoModel) TellGunGraph(g_graphEvents);   // [Reload] sGraphEvents
        }
        if (step.restore) { g_fall.active = false; REX::INFO("reload: magazine put back without a reload"); }
        if (step.gameReload) REX::INFO("reload: the game's count rose by itself, to {}", count);

        const m::Vec3 wellDown = m::Normalized(m::Mul(wellWorld.r, parts.ownDown));
        // [Reload] bDropLands: a magazine with a measured box (not a round, nor an ammo model) stops on what's under it and tips flat.
        const shape::Box* const dropBox = s.reloadDropLands && !g_single && !g_ammoModel && parts.geometry && !parts.geometry->magazine.Empty()
            ? &parts.geometry->magazine : nullptr;
        float floorZ = player->data.location.z;
        if (dropBox && g_fall.active && g_fall.free) {
            if (!g_fall.landed) {
                const float top = g_fall.at.z + Corner(g_fallTurn, dropBox->lo, dropBox->hi, gunFrame.s, true);
                const auto hit = rays::Cast({ g_fall.at.x, g_fall.at.y, top }, { g_fall.at.x, g_fall.at.y, top - 2000 }, rays::kPath);
                g_dropFloor = hit.hit ? hit.point.z : player->data.location.z;
                g_dropLayer = hit.hit ? hit.layer : 0xFFFFFFFFu;
            }
            floorZ = g_dropFloor - Corner(g_fallTurn, dropBox->lo, dropBox->hi, gunFrame.s, false);
        }
        if (StepFall(g_fall, dt, wellWorld.t, wellDown, wellLength, floorZ, kGravity)) {
            g_fallTurn = wellWorld.r;   // out of the mouth: turned as it was as it left
            if (s.reloadLog) REX::INFO("reload: the magazine out of the well after {:.3f} s, falling at {:.0f} cm/s", g_fall.age, m::Length(g_fall.velocity) / kUnitsPerCm);
        }
        if (dropBox && g_fall.active && g_fall.free) {
            if (!g_fall.landed && g_fall.at.z <= floorZ && g_fall.velocity.x == 0 && g_fall.velocity.y == 0 && g_fall.velocity.z == 0) {
                g_fall.landed = true;
                g_landFrom = g_fallTurn;
                g_landTo = LyingTurn(g_fallTurn, dropBox->lo, dropBox->hi);
                if (s.reloadLog) REX::INFO("reload: bDropLands: the magazine landed after {:.3f} s on z {:.1f} ({:.1f} above the player's feet), {}; lying flat in {:.2f} s",
                    g_fall.age, g_dropFloor, g_dropFloor - player->data.location.z,
                    g_dropLayer == 0xFFFFFFFFu ? std::string("nothing under it: at the player's feet") : std::format("on layer {}", g_dropLayer), s.reloadDropSettleSeconds);
            }
            if (g_fall.landed) {   // tipping onto its flat side, its lowest corner kept on the floor
                g_fall.landedAge += dt;
                const float t = s.reloadDropSettleSeconds > 0 ? std::min(g_fall.landedAge / s.reloadDropSettleSeconds, 1.0f) : 1.0f;
                g_fallTurn = m::MatOf(m::Slerp(m::QuatOf(g_landFrom), m::QuatOf(g_landTo), t));
                g_fall.velocity = {};
                g_fall.at.z = g_dropFloor - Corner(g_fallTurn, dropBox->lo, dropBox->hi, gunFrame.s, false);
            }
        }
        if (g_fall.active && g_fall.age > s.reloadDropSeconds) g_fall.active = false;

        // The slide; a lever action's lever, swung down by the left hand, unless the wrist works it (bWorkLever).
        const bool wanted = !cocking && !bolting && SlideWanted(g_gun);
        const bool atSlide = toBolt <= s.reloadSlideReachCm * kUnitsPerCm;
        // A grip pressed a moment before the hand reaches the slide still takes it, within the grace.
        if (worksPressed) { g_gripAge = 0; g_gripFromHeld = g_gun.phase == Phase::Held || (!s.reloadOffTriggerWorks && step.take); }
        else if (works) g_gripAge += dt;
        const bool tryTake = works && !g_gripFromHeld && g_gripAge <= s.reloadSlideGraceSeconds;
        if (!g_slide.held) g_slideGrabAt = handOnGun;
        if (worksPressed && wanted && !g_slide.held && g_gun.phase != Phase::Held && !atSlide) REX::INFO("reload: the grip missed the slide, {:.1f} cm from it", toBolt / kUnitsPerCm);
        // A lever isn't held open by the last shot as a slide is: it hangs shut until it's worked.
        // A charging handle starts forward though the bolt's locked: its pull is the handle's, from its rest.
        const SlideStep slid = StepSlide(g_slide, tryTake, works, atSlide, wanted, g_slideGrabAt - handOnGun, travel, g_gun.locked && !g_single && !handleGun, s.reloadRackShare);
        if (slid.grabbed) { Pulse(0, 0.5f); REX::INFO("reload: {} taken, {:.1f} cm from it", g_single ? "lever" : "slide", toBolt / kUnitsPerCm); }
        if (slid.reachedBack) { Play(g_sounds.boltOpen); Pulse(0, 0.7f); REX::INFO("reload: {}", g_single ? "lever down" : "slide back"); }
        if (slid.racked) {
            const int racked = Racked(g_gun);
            if (racked >= 0) { player->SetCurrentAmmoCount(index, static_cast<std::uint32_t>(racked)); g_said = racked; }
            Play(g_sounds.boltClose);
            Pulse(0, 1.0f);
            REX::INFO("reload: racked: count now {}", player->GetCurrentAmmoCount(index));
        } else if (slid.letGo) {
            REX::INFO("reload: slide let go before it was back");
        }

        // [Reload] bWorkLever, the user's NVVR design: both hands on the gun, the gun hand's wrist turned down fLeverWristDegrees and back up
        // works the lever, after each shot and to bring up rounds fed into an empty gun. Until it's worked the trigger doesn't reach the game.
        // [Reload] bWorkPump: the same stroke from the off hand drawn back fPumpTravelCm towards the gun hand and pushed home.
        float wrist = 0, pumpBack = 0;
        const bool twoHands = cocking && (g_pump ? hands::PalmBackOnTwoHands(pumpBack) : hands::WristOnTwoHands(wrist));
        // The pump gun's own sounds (sPumpHeldSounds) as its graph has played them: back, then forward, by name as the graph's SoundPlay
        // names them (BSAudioManager::GetSoundHandleByName; the forms keep no editor ids to look up). Until it has, sGunSounds' or sSounds'.
        const auto pumpSound = [&](std::size_t a_which, std::uint32_t a_otherwise) {
            std::string name;
            { std::scoped_lock l(g_pumpMutex); if (a_which < g_pumpSounds.size()) name = g_pumpSounds[a_which]; }
            bool played = false;
            if (auto* const audio = RE::BSAudioManager::GetSingleton(); audio && !name.empty()) {
                RE::BSSoundHandle handle;
                audio->GetSoundHandleByName(handle, name.c_str(), 0.0f, 0x10, nullptr);
                played = handle.IsValid() && handle.Play();
            }
            if (!played) Play(a_otherwise);
            if (s.reloadLog) REX::INFO("reload: the pump's sound: {}", played ? std::format("'{}', the gun's own, playing", name)
                : name.empty() ? std::string("its own not heard yet: sSounds' or sGunSounds'") : std::format("'{}' didn't play: sSounds' or sGunSounds'", name));
        };
        if (cocking) {
            const LeverStep lever = StepLever(g_lever, twoHands, g_pump ? PumpShare(pumpBack, pumpTravel) : s.reloadLeverWristDegrees > 0 ? wrist / s.reloadLeverWristDegrees : 0);
            if (lever.reachedBack && g_pump) {
                pumpSound(0, g_sounds.boltOpen);
                Pulse(0, 0.7f);
                REX::INFO("reload: pump back, the off hand drawn {:.1f} cm", pumpBack / kUnitsPerCm);
                if (g_spentCase) {   // the shot's case, held back from the game's own pump
                    g_spentCase = false;
                    EjectCasing(player);
                }
            } else if (lever.reachedBack) {
                Play(g_sounds.boltOpen);
                Pulse(1, 0.7f);
                REX::INFO("reload: lever down, the wrist turned {:.0f} degrees", wrist);
            }
            if (lever.worked) {
                const int before = static_cast<int>(player->GetCurrentAmmoCount(index));
                const Cocking c = Cocked(g_gun, before, s.reloadLoseDropped);
                if (c.setCount >= 0) {
                    player->SetCurrentAmmoCount(index, static_cast<std::uint32_t>(c.setCount));
                    g_said = c.setCount;
                }
                if (c.removeRounds > 0) TakeRounds(player, c.removeRounds);
                if (g_pump) pumpSound(1, g_sounds.boltClose);
                else Play(g_sounds.boltClose);
                Pulse(g_pump ? 0 : 1, 1.0f);
                REX::INFO("reload: {} worked{}: count {} to {}, chambered {}, carried {}", g_pump ? "pump" : "lever", c.thrown ? (s.reloadLoseDropped ? ", the chambered round thrown out and lost" : ", the chambered round thrown out") : "",
                    before, player->GetCurrentAmmoCount(index), g_gun.chambered, carriedNow());
            }
        } else g_lever = {};

        // [Reload] bWorkBolt, the user's NVVR design: the left grip at the bolt takes it; turned up about the barrel's line, drawn back, pushed
        // home and turned down, it's worked. How far it turns and comes back is the game's own, once its animation has shown this gun's.
        BoltMotion motion{ s.reloadBoltLiftDegrees, s.reloadBoltTravelCm * kUnitsPerCm };
        bool atBolt = false;
        m::Vec3 boltGrabWorld = boltWorld.t;   // where the grip takes the bolt, in the world: its origin, or bBoltGrabAtHandle's knob
        if (bolting) {
            auto& known = g_boltMotion[g_form];
            if (g_learnedSerial == static_cast<std::uint32_t>(g_serial)) {
                const float lift = g_learnedLift, back = g_learnedTravel;
                const bool more = (std::fabs(lift) >= 10 && std::fabs(lift) > std::fabs(known.lift) + 1) || (back >= 1 && back > known.travel + 0.1f);
                if (more) {
                    if (std::fabs(lift) > std::fabs(known.lift)) known.lift = lift;
                    if (back > known.travel) known.travel = back;
                    REX::INFO("reload: the game's animation turns this bolt {:.0f} degrees and brings it back {:.1f} cm", known.lift, known.travel / kUnitsPerCm);
                }
            }
            if (std::fabs(known.lift) >= 10) motion.lift = known.lift;   // each once the animation has shown enough of it
            if (known.travel >= 1) motion.travel = known.travel;
            // The hand that works it: the one that isn't the gun's, or the gun's while the other carries the gun.
            const Xform& boltHand = carried ? right : left;
            const m::Vec3 boltHandInGun = carried ? hands::Apply(hands::Inverse(gunFrame), hands::Apply(right, { s.reloadPalm, 0, 0 })) : handInGun;
            const bool boltGrip = carried ? gunGrip : works;
            const bool boltPressed = carried ? gunGripPressed : worksPressed;
            const bool boltTake = carried ? gunGripPressed : tryTake;
            // The hand about the bolt's line, in the gun's axes: its angle up from the side it took hold on, and how far back it is.
            const m::Vec3 off = m::Sub(boltHandInGun, parts.bolt.t);
            const float theta = std::atan2(off.z, off.x) * 57.29578f;
            static float s_theta = 0, s_turned = 0, s_side = 1;
            if (!g_bolt.held) {
                // The handle's side, from a hand that takes it shut; a bolt left turned up keeps the side it was turned from.
                if (g_bolt.lift < 0.1f * std::fabs(motion.lift)) s_side = off.x >= 0 ? 1.0f : -1.0f;
                s_turned = 0;
            } else {
                float d = theta - s_theta;
                if (d > 180) d -= 360;
                if (d < -180) d += 360;
                s_turned += d;
            }
            s_theta = theta;
            // Within reach of the bolt where it is now, drawn back or not.
            // [Reload] bBoltGrabAtHandle: at its handle's knob, turned and drawn back as the bolt's drawn; else at its origin.
            const m::Vec3 grabOnGun = s.reloadBoltGrabAtHandle && parts.boltHandleKnown
                ? hands::Apply(BoltDrawn(parts.bolt, g_bolt.pull, (motion.lift < 0 ? -1.0f : 1.0f) * g_bolt.lift), parts.boltHandle)
                : m::Sub(parts.bolt.t, m::Vec3{ 0, g_bolt.pull, 0 });
            boltGrabWorld = hands::Apply(gunFrame, grabOnGun);
            const float toBoltNow = m::Length(m::Sub(hands::Apply(boltHand, { s.reloadPalm, 0, 0 }), boltGrabWorld));
            atBolt = toBoltNow <= s.reloadBoltReachCm * kUnitsPerCm && (g_gun.phase == Phase::In || g_gun.phase == Phase::Out);
            const float liftMax = std::fabs(motion.lift);
            const BoltStep bolt = StepBolt(g_bolt, boltTake && atBolt, boltGrip, s_side * s_turned, -off.y, liftMax, motion.travel, 0.9f, s.reloadBoltDropShare);
            if (bolt.grabbed) { Pulse(carried ? 1 : 0, 0.5f); REX::INFO("reload: bolt taken by the {} hand, {:.1f} cm from it, on its {} side; turned {:.0f}, back {:.1f} cm", carried ? "gun's" : "other", toBoltNow / kUnitsPerCm, s_side > 0 ? "right" : "left", g_bolt.lift, g_bolt.pull / kUnitsPerCm); }
            if (boltPressed && !g_bolt.held && !atBolt && g_gun.phase == Phase::In && toBoltNow <= 2 * s.reloadBoltReachCm * kUnitsPerCm) REX::INFO("reload: the grip missed the bolt, {:.1f} cm from it", toBoltNow / kUnitsPerCm);
            if (bolt.back) {
                Play(g_sounds.boltOpen);
                Pulse(0, 0.7f);
                REX::INFO("reload: bolt back");
                if (g_spentCase) {   // bBoltHoldsShot: the shot's case, held back from the game's own bolt cycle
                    g_spentCase = false;
                    EjectCasing(player);
                }
            }
            if (bolt.letGo) REX::INFO("reload: bolt let go, turned {:.0f} and back {:.1f} cm{}", g_bolt.lift, g_bolt.pull / kUnitsPerCm, bolt.dropped ? ": dropped shut (fBoltDropShare)" : "");
            if (bolt.worked) {
                const int before = static_cast<int>(player->GetCurrentAmmoCount(index));
                const Cocking c = Cocked(g_gun, before, s.reloadLoseDropped);
                if (c.setCount >= 0) {
                    player->SetCurrentAmmoCount(index, static_cast<std::uint32_t>(c.setCount));
                    g_said = c.setCount;
                }
                if (c.removeRounds > 0) TakeRounds(player, c.removeRounds);
                Play(g_sounds.boltClose);
                Pulse(0, 1.0f);
                REX::INFO("reload: bolt worked{}: count {} to {}, chambered {}, carried {}", c.thrown ? (s.reloadLoseDropped ? ", the chambered round thrown out and lost" : ", the chambered round thrown out") : "",
                    before, player->GetCurrentAmmoCount(index), g_gun.chambered, carriedNow());
            }
        }
        const bool boltOpen = bolting && !BoltClosed(g_bolt, std::fabs(motion.lift), motion.travel);
        const int countNow = static_cast<int>(player->GetCurrentAmmoCount(index));
        const bool withhold = TriggerWithheld(g_gun, countNow, cocking || bolting) || boltOpen;
        g_withholdTrigger = withhold;
        {   // The trigger pulled before the lever's worked: the game's own click for a gun with nothing to fire.
            static bool s_was = false, s_withheldWas = false;
            const bool pulled = (input::PlayButtons(s.controlHand[0], frame.hand[s.controlHand[0]].buttons) & kTrigger) != 0;   // not a menu's click
            if (withhold && s_withheldWas && pulled && !s_was) {   // not the press that fired the shot that left it to be worked
                if (const auto gun = EquippedGun(player); gun.instance) Play(gun.instance->attackFailSound);
                if (s.reloadLog) REX::INFO("reload: the trigger before the {}'s worked{}", bolting ? "bolt" : g_pump ? "pump" : "lever", boltOpen ? ", the bolt open" : "");
            }
            s_was = pulled;
            s_withheldWas = withhold;
        }

        // A guide for finding the well: ticks in the hand, quicker as it nears.
        if (g_gun.phase == Phase::Held && s.reloadGuideCm > 0) {
            g_guide -= dt;
            if (const float interval = GuideInterval(toWell / kUnitsPerCm, s.reloadGuideCm); interval > 0 && g_guide <= 0) { Pulse(0, 0.15f); g_guide = interval; }
        }

        // What's drawn where.
        Wanted out;
        out.gunEmpty = g_ammoModel && countNow <= 0;
        out.pull = g_slide.pull;
        out.slideHeld = g_slide.held;
        if (handleGun) {   // [Reload] sBoltHandleShapes: the bolt locked back till the handle's pulled it off the catch; then the two go together
            out.handlePull = g_slide.pull;
            if (g_gun.locked) out.pull = std::max(travel, g_slide.pull);
        }
        out.well = s_well;
        out.pullOffset = g_pullOffset;
        out.byHand = cocking || bolting;
        if (bolting) {
            out.pull = g_bolt.pull;
            out.boltDegrees = (motion.lift < 0 ? -1.0f : 1.0f) * g_bolt.lift;
            out.boltHeld = g_bolt.held;
            out.boltShots = g_boltShots;
        }
        if (leverGun) {
            // The bolt goes back with the lever, as far as a slide would.
            out.lever = cocking ? g_lever.share : travel > 0 ? std::clamp(g_slide.pull / travel, 0.0f, 1.0f) : 0;
            out.pull = out.lever * s.reloadSlideTravelCm * kUnitsPerCm;
            out.stroke = cocking ? g_lever.share : 0.0f;
        }
        if (g_pump) {
            // bWorkPump: the forend (the bolt node) back as far as the hand's drawn it, and no lever, nor the gun hand going with it.
            out.pull = g_lever.share * pumpTravel;
            out.lever = out.stroke = 0;
        }
        if (g_gun.phase == Phase::Held) out.magazine = Shown::kHeld;
        else if (g_single) {
            out.magazine = g_fall.active ? Shown::kFalling : Shown::kInPlace;
            out.falling.r = g_fallTurn;
            out.falling.t = g_fall.at;
            out.falling.s = gunFrame.s;
        } else if (g_gun.phase == Phase::Out) {
            out.magazine = g_fall.active ? Shown::kFalling : Shown::kHidden;
            if (g_fall.active && !g_fall.free) {
                // Still in the well: on the gun, so it goes with it as it's drawn.
                out.fallingOnGun = true;
                out.falling = parts.magazine;
                out.falling.t = m::Add(parts.magazine.t, m::Scale(m::Normalized(m::Mul(parts.magazine.r, parts.ownDown)), g_fall.out));
            } else {
                out.falling.r = g_fallTurn;
                out.falling.t = g_fall.at;
                out.falling.s = wellWorld.s;
            }
        }
        Publish(out);

        // Whose grip it is. Something already in the hand stays there. A bolt the gun's hand works while the other carries the gun
        // ([Hands] bOffHandCarries) is that hand's, not this one's.
        const int spareFrom = g_gun.chambered ? 1 : 0;
        // bOffTriggerWorks: the slide and bolt are the trigger's, from a press made at them, till it's let go; the grip's left to hold the gun.
        const bool onTrigger = s.reloadOffTriggerWorks;
        static bool s_triggerLatched = false;
        if (!onTrigger || !offTrigger) s_triggerLatched = false;
        else if (offTriggerPressed) s_triggerLatched = (wanted && atSlide) || (!carried && atBolt);
        g_ownsTrigger = onTrigger && (s_triggerLatched || g_slide.held || (!carried && g_bolt.held));
        const bool wants = g_gun.phase == Phase::Held || (g_latchOn && (g_latch.held || atLatch)) || (!onTrigger && (g_slide.held || (!carried && (g_bolt.held || atBolt)))) ||
            (!grab::Holding(0) && ((g_gun.phase == Phase::Out && atShoulder && in.carried > spareFrom) || (!onTrigger && wanted && atSlide) || (g_gun.phase == Phase::Loose && in.atMagazine) ||
                                   (g_single && g_gun.phase == Phase::In && atShoulder && RoundRoom(g_gun, count, g_capacity, g_extraRound) > 0 && SpareRounds(g_gun, count, in.carried) > 0)));
        g_owns = OwnsGrip(wants, grip, g_latched);

        if (s.reloadLog && collide) {
            static bool s_inWell = false, s_against = false;
            const bool held = g_gun.phase == Phase::Held, inWell = held && placed.inWell, against = held && placed.pushed > 0;
            if (inWell != s_inWell)
                REX::INFO("reload: the magazine {} the well, {:.1f} up it, {:.1f} off its line, turned {:.0f} degrees from it{}", inWell ? "into" : "out of", placed.along, placed.aside,
                    placed.degrees, inWell ? std::format(", rolled {:.0f} about it from its seat{}", placed.roll, s.reloadWellStraightensRoll && !g_cellGun.load() ? " (turned to its seat as it goes in: bWellStraightensRoll)" : "") : std::string());
            if (against && !s_against) REX::INFO("reload: the magazine against the gun, pushed {:.1f} units; {:.1f} up the well's line, {:.1f} off it, turned {:.0f} degrees from it", placed.pushed, placed.along, placed.aside, placed.degrees);
            s_inWell = inWell;
            s_against = against;
        }
        if (s.reloadLog) {
            g_logClock += dt;
            if (g_logClock >= 0.5f) {
                g_logClock = 0;
                REX::INFO("reload: phase {} count {} chambered {} locked {} waiting {} pull {:.2f}; left {:.0f} right {:.0f} forward {:.0f} up, shoulder {}; well {:.1f} cm, slide {:.1f} cm; button {} grip {} target {} owns {}; blocked {}",
                    static_cast<int>(g_gun.phase), count, g_gun.chambered, g_gun.locked, g_gun.waiting, g_slide.pull, fromRight, fromForward, fromUp, atShoulder, toWell / kUnitsPerCm, toBolt / kUnitsPerCm, button, grip, target, g_owns.load(), g_blocked.load());
                if (g_pump)
                    REX::INFO("reload:   two hands {} the off hand drawn back {:.1f} cm, pump {:.2f}{}; trigger withheld {}", twoHands, pumpBack / kUnitsPerCm, g_lever.share, g_lever.back ? " (back)" : "", withhold);
                else if (leverGun)
                    REX::INFO("reload:   two hands {} wrist {:.0f} degrees, lever {:.2f}{}; trigger withheld {}", twoHands, wrist, g_lever.share, g_lever.back ? " (down)" : "", withhold);
                if (g_single && g_gun.phase == Phase::Held) {
                    // The held round's place on the gun, against the gate's: for a test's left hand to bring it there.
                    const m::Vec3 on = hands::Apply(hands::Inverse(gunFrame), heldPoint);
                    REX::INFO("reload:   the round held at ({:.1f} {:.1f} {:.1f}) on the gun, the gate at ({:.1f} {:.1f} {:.1f})", on.x, on.y, on.z, parts.gate.x, parts.gate.y, parts.gate.z);
                }
                // Where the left controller would put the palm on the gate and on the bolt, as the head has them: a fake hand's place for tests.
                static int s_fakeSaid = 0;
                hands::FromHead toGate, toBoltHere, toHandle;
                const m::Vec3 palmAt = hands::Apply(left, { s.reloadPalm, 0, 0 });
                // A pump gun's forend (bWorkPump) for its bolt: the bolt node's middle.
                const m::Vec3 boltHere = g_pump ? hands::Apply(gunFrame, parts.leverGrab) : boltWorld.t;
                if ((g_single || bolting) && ++s_fakeSaid % 4 == 1 && hands::GameMoveFromHead(m::Sub(gateWorld, palmAt), toGate)
                    && hands::GameMoveFromHead(m::Sub(boltHere, palmAt), toBoltHere))
                    REX::INFO("reload:   for the left controller: the gate at {:.1f} right, {:.1f} up, {:.1f} forward of the head; the {} at {:.1f}, {:.1f}, {:.1f}{}",
                        fromRight + toGate.right, fromUp + toGate.up, fromForward + toGate.forward, g_pump ? "forend" : "bolt", fromRight + toBoltHere.right, fromUp + toBoltHere.up, fromForward + toBoltHere.forward,
                        bolting && parts.boltHandleKnown && s.reloadBoltGrabAtHandle && hands::GameMoveFromHead(m::Sub(boltGrabWorld, palmAt), toHandle)
                            ? std::format("; its handle at {:.1f}, {:.1f}, {:.1f}", fromRight + toHandle.right, fromUp + toHandle.up, fromForward + toHandle.forward) : std::string());
                // [Reload] sBoltHandleShapes: where the left controller would put the palm on the charging handle, for tests.
                static int s_handleSaid = 0;
                if (handleGun && ++s_handleSaid % 4 == 1 && hands::GameMoveFromHead(m::Sub(hands::Apply(gunFrame, parts.handleReach), palmAt), toHandle))
                    REX::INFO("reload:   for the left controller: the charging handle at {:.1f} right, {:.1f} up, {:.1f} forward of the head; the palm {:.1f} cm from it",
                        fromRight + toHandle.right, fromUp + toHandle.up, fromForward + toHandle.forward, toBolt / kUnitsPerCm);
                // A held magazine: where the left controller would have it seated, and lined up on the well's line its whole length below
                // (the mouth bWellMouthAtParts doesn't use), as the head has them. For a test's left hand.
                static int s_magazineSaid = 0;
                if (!g_single && parts.complete && g_gun.phase == Phase::Held && ++s_magazineSaid % 4 == 1) {
                    const Xform heldNow = HeldBy(left, right, gunFrame, parts.magazine);
                    const Xform wellNow = hands::Compose(gunFrame, parts.magazine);
                    const m::Vec3 outW = m::Normalized(m::Mul(wellNow.r, parts.ownDown));
                    const float whole = WellLength(parts.length, parts.geometry.get(), parts.ownDown);
                    hands::FromHead toSeat, toBelow;
                    if (hands::GameMoveFromHead(m::Sub(wellNow.t, heldNow.t), toSeat) && hands::GameMoveFromHead(m::Sub(m::Add(wellNow.t, m::Scale(outW, whole)), heldNow.t), toBelow))
                        REX::INFO("reload:   for the left controller: the magazine seated at {:.1f} right, {:.1f} up, {:.1f} forward of the head; {:.1f} units below it at {:.1f}, {:.1f}, {:.1f}",
                            fromRight + toSeat.right, fromUp + toSeat.up, fromForward + toSeat.forward, whole, fromRight + toBelow.right, fromUp + toBelow.up, fromForward + toBelow.forward);
                }
                // [Hands] bOffHandCarries: the same for the gun's controller, while the other hand carries the gun.
                if (bolting && carried && s_fakeSaid % 4 == 1) {
                    const auto& gunPose = frame.hand[gunSide].pose;
                    const hands::FromHead g = hands::FromHeadCm({ frame.head.pos[0], frame.head.pos[1], frame.head.pos[2] }, hmd, { gunPose.pos[0], gunPose.pos[1], gunPose.pos[2] });
                    hands::FromHead toBoltGun;
                    if (hands::GameMoveFromHead(m::Sub(boltGrabWorld, hands::Apply(right, { s.reloadPalm, 0, 0 })), toBoltGun))
                        REX::INFO("reload:   for the gun's controller: the bolt at {:.1f} right, {:.1f} up, {:.1f} forward of the head", g.right + toBoltGun.right, g.up + toBoltGun.up, g.forward + toBoltGun.forward);
                }
                if (bolting)
                    REX::INFO("reload:   bolt {} turned {:.0f} of {:.0f}, back {:.1f} of {:.1f} cm{}, {:.1f} cm from it; trigger withheld {}", g_bolt.held ? "held" : "free", g_bolt.lift, motion.lift,
                        g_bolt.pull / kUnitsPerCm, motion.travel / kUnitsPerCm, g_bolt.back ? " (been back)" : "", m::Length(m::Sub(palmAt, boltGrabWorld)) / kUnitsPerCm, withhold);
                if (collide && g_gun.phase == Phase::Held)
                    REX::INFO("reload:   against the well's line: {:.1f} up it, {:.1f} off it, turned {:.0f} degrees{}; in it {}, pushed {:.1f}", placed.along, placed.aside, placed.degrees,
                        placed.inWell ? std::format(", rolled {:.0f}", placed.roll) : std::string(), placed.inWell, placed.pushed);
                // bCellAnyRoll: a round cell's length against its length seated. Under 20 degrees or so, only its roll keeps it out of the
                // well, which bCellAnyRoll takes away: for a test's hand to turn it about its length only.
                if (collide && g_gun.phase == Phase::Held && g_cell && parts.complete && parts.geometry && !parts.geometry->magazine.Empty()) {
                    const auto& mg = parts.geometry->magazine;
                    if (const int round = well::RoundAxis(mg.lo, mg.hi, s.reloadCellRoundShare); round >= 0) {
                        const m::Vec3 axis = round == 0 ? m::Vec3{ 1, 0, 0 } : round == 1 ? m::Vec3{ 0, 1, 0 } : m::Vec3{ 0, 0, 1 };
                        const Xform heldNow = HeldBy(left, right, gunFrame, parts.magazine);
                        const Xform wellNow = hands::Compose(gunFrame, parts.magazine);
                        const float c = m::Dot(m::Normalized(m::Mul(heldNow.r, axis)), m::Normalized(m::Mul(wellNow.r, axis)));
                        REX::INFO("reload:   the cell's length {:.0f} degrees from its length seated", m::Deg(std::acos(std::clamp(c, -1.0f, 1.0f))));
                    }
                }
            }
        }
    }

    void PoseParts(RE::NiAVObject* a_held, RE::NiAVObject* a_weaponNode, const Xform& a_leftHand, const Xform& a_rightHand)
    {
        static RE::NiPointer<RE::NiAVObject>& s_held = Forever<RE::NiPointer<RE::NiAVObject>>();   // kept, so a new gun can't arrive at the same address
        static RE::NiAVObject* s_magazine = nullptr;
        static RE::NiAVObject* s_bolt = nullptr;
        static RE::NiTransform s_magazineRest, s_boltRest;
        static Xform s_magazineOnGun, s_boltOnGun;
        // [Reload] iBoltCompanions: the gun's other parts that go back with the bolt, each with its rest and its place on the gun.
        struct BoltCompanion { RE::NiPointer<RE::NiAVObject> node; RE::NiTransform rest; Xform onGun; bool handle = false; bool moved = false; };
        static std::vector<BoltCompanion> s_boltCompanions;
        static bool s_companionsMoved = false;
        // [Reload] bHideMagazineCopies: copies of the magazine where it sits, hidden while it's out, each with the scale it had.
        struct MagazineCopy { RE::NiPointer<RE::NiAVObject> node; float scale = 1; };
        static std::vector<MagazineCopy> s_magazineCopies;
        static bool s_copiesHidden = false;
        static m::Vec3 s_ownDown = well::kOwnDown;
        static Xform s_fromNode;     // fHeldAtMiddleUnits: the magazine's frame (Parts' magazine) in its node's: heldAt, or nothing
        static float s_length = 8;
        static std::shared_ptr<const Geometry> s_geometry;
        static std::uint32_t s_serial = 0;
        static int s_frames = 0;
        static bool s_magazineMoved = false, s_boltMoved = false;
        // bSingleRounds
        static bool s_single = false, s_leverMoved = false, s_pump = false, s_pumpShown = false;
        static bool s_ammoModel = false;   // sAmmoModelWeapons: s_round is the ammo's model, shown only in the hand or falling
        static RE::NiAVObject* s_gate = nullptr;   // and the gun's gate, shown again after a round goes in (bShowGunRound)
        static RE::NiAVObject* s_boltGate = nullptr;   // sBoltFedWeapons: the gate, kept at its rest through the game's bolt cycle (bBoltHoldsShot)
        static RE::NiTransform s_boltGateRest;
        static std::uint32_t s_insertsSeen = 0;
        static bool s_insertsKnown = false;
        static bool s_gateHidden = false;   // bHideEmptyGate culled s_gate: shown again when a round's in
        static RE::NiAVObject* s_round = nullptr;
        static RE::NiAVObject* s_lever = nullptr;
        static RE::NiTransform s_roundRest, s_leverRest;
        static Xform s_roundOnGun;
        static std::vector<RoundShape> s_roundShapes;   // sBoltFedWeapons: the shapes drawn as the round, on its frame (s_roundOnGun)
        // bBreeches: the opener, the shapes on it that turn with it, and the load's, each on the load's frame (the opener's, from its middle)
        static bool s_breech = false, s_breechMoved = false;
        static RE::NiAVObject* s_opener = nullptr;
        static Xform s_openerOnGun;
        static std::vector<RoundShape> s_openerShapes, s_loadShapes;
        static int s_chambers = 1;
        static m::Vec3 s_ejectorPush;   // a learned ejector's push, on the opener's frame
        // bHammers: the hammer's node and its rest, cocked; what this last wrote to it; and the game's fall watched after each shot, its widest.
        static RE::NiAVObject* s_hammer = nullptr;
        static Farthest s_hammerSpur;   // bHammerThumbStroke: its spur, in its axes
        static RE::NiTransform s_hammerRest, s_hammerWritten;
        static bool s_hammerWrote = false, s_hammerMoved = false;
        static RE::NiAVObject* s_crank = nullptr;   // sCrankWeapons: the crank's node, drawn turned every frame
        static RE::NiTransform s_crankRest;
        static RE::NiAVObject* s_cover = nullptr;   // sCovers: the cover's node, drawn opened while the magazine's out
        static RE::NiTransform s_coverRest;
        static CoverEntry s_coverEntry;
        static float s_coverShare = 0;              // how far open it's drawn, 0 to 1
        static std::uint32_t s_hammerShots = 0;
        static float s_hammerWidest = 0, s_hammerPublished = 0;
        static m::Vec3 s_hammerWidestAxis{ 1, 0, 0 };
        static std::chrono::steady_clock::time_point s_hammerShotAt;
        // bLearnBreeches: the gun's plugin|id and name, and each node under it as the game's reload moves it, from the reload's start.
        struct Watched
        {
            RE::NiPointer<RE::NiAVObject> node;
            Xform rest, widest, last;   // its local when the reload began; its turn from there at its widest (Inverse(rest) after it), and at the end
            float turned = 0, travel = 0;
            m::Vec3 far;                // its origin's farthest from rest, in its parent's axes
        };
        static std::string s_key, s_name;
        static std::uint32_t s_learnAsk = 0;
        static bool s_learning = false;
        static std::chrono::steady_clock::time_point s_learnStart;
        static std::vector<Watched>& s_watched = Forever<std::vector<Watched>>();
        static std::vector<Tracked> s_tracked;

        const auto& s = GetSettings();
        g_holdingMagazine = g_holdingRound = false;   // until it's known to be held this frame
        if (!s.reloadEnabled) return;
        if (a_held != s_held.get()) {
            HideGun(nullptr, nullptr, false);
            // sCovers: a cover left open is shut on the gun it's on, which s_held still keeps, so a model drawn again doesn't measure its
            // open turn as its rest.
            if (s_cover && s_coverShare > 0 && s_held) s_cover->local = s_coverRest;
            for (auto& c : s_boltCompanions)   // put back on the model they're on, in case it's drawn again
                if (c.node && c.moved) c.node->local = c.rest;
            s_boltCompanions.clear();
            s_companionsMoved = false;
            for (auto& c : s_magazineCopies)   // shown again on the model they're on
                if (c.node && s_copiesHidden) c.node->local.scale = c.scale;
            s_magazineCopies.clear();
            s_copiesHidden = false;
            s_held.reset(a_held);
            s_magazine = s_bolt = nullptr;
            s_round = s_lever = nullptr;
            s_roundShapes.clear();
            s_single = s_leverMoved = s_ammoModel = s_pump = s_pumpShown = false;
            s_gate = s_boltGate = nullptr;
            s_insertsKnown = false;
            s_gateHidden = false;
            s_breech = s_breechMoved = false;
            s_opener = nullptr;
            s_hammer = nullptr;
            s_hammerWrote = s_hammerMoved = false;
            s_crank = nullptr;
            s_cover = nullptr;
            s_coverShare = 0;
            g_coverSeen = false;
            s_hammerShots = 0;
            s_hammerWidest = s_hammerPublished = 0;
            s_openerShapes.clear();
            s_loadShapes.clear();
            s_key.clear();
            s_name.clear();
            s_learnAsk = g_learnAsk;
            s_learning = false;
            s_watched.clear();
            s_tracked.clear();
            s_geometry.reset();
            s_frames = a_held ? kMeasureFrames : 0;
            s_magazineMoved = s_boltMoved = false;
            ++s_serial;
            std::scoped_lock l(g_mutex);
            g_parts = {};
            g_parts.serial = s_serial;
        }
        if (!a_held || !a_weaponNode) return;
        const auto chainOf = [&](RE::NiAVObject* a_node) {
            Xform chain;
            for (RE::NiAVObject* n = a_node; n && n != a_weaponNode; n = n->parent) chain = hands::Compose(hands::ToXform(n->local), chain);
            return chain;
        };
        // Measured at rest: not while the gun's being drawn or put away, nor while an animation moves WeaponMagazine. Equipped again from the
        // console with the weapon out, the double-barrel was measured 0.08 s in, its barrels at (-5.7 4.5 3.0) on the gun and its shells on
        // one spot (runs ch9, ch10), as the .44's equip animation has its crane (rm3), with the weapon state drawn all along. The frames
        // count again from when the state's settled and that node has stopped. With bHammers, a listed gun's hammer node too: its rest is taken then,
        // and the .44's was still a degree short of it at the end of the equip animation (run cm2).
        if (s_frames > 0) {
            static bool s_waiting = false;
            static RE::NiTransform s_was[3];
            static std::uint32_t s_wasFor[3]{};
            auto* const player = RE::PlayerCharacter::GetSingleton();
            const auto state = player ? player->weaponState : RE::WEAPON_STATE::kSheathed;
            bool moving = state != RE::WEAPON_STATE::kSheathed && state != RE::WEAPON_STATE::kDrawn;
            // [Reload] bMeasureAfterDraw: nor inside a draw, BeginWeaponDraw till initiateStart. With [Hands] bSkipEquipAnimation the weapon
            // state is drawn at once while the draw's animation plays on, and Combined Arms' AUG's starts with WeaponMagazine 115 units
            // below the gun, held there long enough to be measured: its well was there, and no magazine seated (the user's weapon test of
            // 10 December, 11:38: "mag won't seat in well"; tre7 measured 0.05 s into the draw; up to 8 December, before the skip, its well
            // was at (0 4.2 -4.5), as the tree has it once the draw's done).
            if (s.reloadMeasureAfterDraw && aimblock::Drawing()) moving = true;
            // Equipped in the Pip-Boy, the game's paused and the equip animation waits for it to close, so WeaponMagazine holds still in
            // the equip pose: every gun's cell and gate were measured at (-5.7 4.5 3.0) and missed (the user's play test, 2026-11-09).
            // Nothing counts as still till the game runs.
            auto* const ui = RE::UI::GetSingleton();
            const bool paused = !ui || ui->GameIsPaused();
            if (paused) moving = true;
            static const RE::BSFixedString& s_watchName = Forever<RE::BSFixedString>("WeaponMagazine");
            // Only a gun on sHammerWeapons: WeaponExtra1 is any gun's spare node, and one that moves all the time would never be measured.
            const auto* const gunForm = player ? EquippedGun(player).form : nullptr;
            const bool hammerGun = s.reloadHammers && !s.reloadHammerNode.empty() && gunForm && OnKeys(s.reloadHammerWeapons, KeyOf(gunForm));
            const RE::BSFixedString hammerName{ hammerGun ? s.reloadHammerNode.c_str() : "WeaponMagazine" };
            // [Reload] bWatchAmmoGate: a gun on sAmmoModelWeapons waits till its gate node is still too. The Harpoon Gun's WeaponExtra1, where
            // the harpoon sits, slides 33 units along the gun over 0.17 s after its model's put on with the weapon drawn, and was measured part
            // way (wth5; the user's weapon test, 2026-11-22 23:41:11). For kGateWaitFrames at most, so a gate an animation keeps moving is
            // measured anyway.
            static int s_gateFrames = 0;
            static std::uint32_t s_gateFor = 0;
            if (s_gateFor != s_serial) { s_gateFor = s_serial; s_gateFrames = 0; }
            std::string gate;
            const bool watchGate = s.reloadWatchAmmoGate && gunForm && s.reloadSingleRounds && !s.reloadAmmoModelWeapons.empty() &&
                                   AmmoModelOf(s.reloadAmmoModelWeapons, KeyOf(gunForm), gate) && !gate.empty() && ++s_gateFrames <= kGateWaitFrames;
            const RE::BSFixedString gateName{ watchGate ? gate.c_str() : "WeaponMagazine" };
            const RE::BSFixedString* const names[3]{ &s_watchName, &hammerName, &gateName };
            for (int i = 0; i < 3; ++i) {
                const auto* const watched = a_held->GetObjectByName(*names[i]);
                if (!watched) continue;
                const auto& l = watched->local;
                const auto& was = s_was[i];
                float off = std::fabs(l.translate.x - was.translate.x) + std::fabs(l.translate.y - was.translate.y) + std::fabs(l.translate.z - was.translate.z);
                for (int r = 0; r < 3; ++r)
                    off += std::fabs(l.rotate.entry[r].x - was.rotate.entry[r].x) + std::fabs(l.rotate.entry[r].y - was.rotate.entry[r].y) + std::fabs(l.rotate.entry[r].z - was.rotate.entry[r].z);
                if (s_wasFor[i] != s_serial || off > 0.01f) moving = true;
                s_was[i] = l;
                s_wasFor[i] = s_serial;
            }
            if (moving) {
                if (s.reloadLog && !s_waiting) REX::INFO("reload: '{}': waiting to measure until it's still (weapon state {}{})", a_held->name.c_str(), static_cast<int>(state), paused ? ", the game paused" : "");
                s_frames = kMeasureFrames + 1;
            } else if (s_waiting && s.reloadLog) REX::INFO("reload: '{}': still, measured in {} frames", a_held->name.c_str(), s_frames - 1);
            s_waiting = moving;
        }
        // [Reload] sLogGunNode with bLog: that node of the gun, each time it moves (the Acid Soaker's LowerBone, its jar's level, for sGraphEvents).
        if (s.reloadLog && !s.reloadLogGunNode.empty()) {
            static const RE::BSFixedString& s_nodeName = Forever<RE::BSFixedString>(s.reloadLogGunNode.c_str());
            static m::Vec3 s_was{ 1e9f, 1e9f, 1e9f };
            static int s_lines = 0;
            if (const auto* const node = a_held->GetObjectByName(s_nodeName); node && s_lines < 300) {
                const m::Vec3 at{ node->local.translate.x, node->local.translate.y, node->local.translate.z };
                if (m::Length(m::Sub(at, s_was)) > 0.02f) {
                    ++s_lines;
                    s_was = at;
                    REX::INFO("reload: the gun's '{}' at ({:.2f} {:.2f} {:.2f}) on its parent ([Reload] sLogGunNode)", s.reloadLogGunNode, at.x, at.y, at.z);
                }
            }
        }
        if (s_frames > 0 && --s_frames == 0) {
            static const RE::BSFixedString& s_magazineName = Forever<RE::BSFixedString>("WeaponMagazine");
            static const RE::BSFixedString& s_plugName = Forever<RE::BSFixedString>("P-Mag");
            static const RE::BSFixedString& s_boltName = Forever<RE::BSFixedString>("WeaponBolt");
            auto* magazine = a_held->GetObjectByName(s_magazineName);
            auto* const plug = a_held->GetObjectByName(s_plugName);
            auto* bolt = a_held->GetObjectByName(s_boltName);
            // [Reload] bMagazineOnPlug: the magazine mod hung on P-Mag away from a WeaponMagazine with nothing to see, as on the Pipe guns (P-Mag
            // on WeaponExtra3, run pp1 and magpose's pmag-facts.txt): P-Mag is what's moved. The Gauss, with its own magazine under
            // WeaponMagazine, and the Harpoon Gun, with no WeaponMagazine, stay as they were.
            if (s.reloadMagazineOnPlug && magazine && plug && !Holds(magazine, plug) && !HoldsShapes(magazine) && HoldsShapes(plug)) {
                if (s.reloadLog) REX::INFO("reload: '{}': nothing to see under WeaponMagazine, and P-Mag is on '{}': P-Mag is the magazine", a_held->name.c_str(),
                    plug->parent ? plug->parent->name.c_str() : "");
                magazine = plug;
            }
            // [Reload] bBoltByShapeName: nothing to see under WeaponBolt, and a node of the gun's whose shapes are all named as a bolt's: that
            // node is the bolt worked and locked back. Weaponsmith Extended 2's All American hangs its 'TGunBolt:0' and 'M4Bolt' on
            // WeaponExtra2 and leaves WeaponBolt empty (kam3), the Survivalist's Rifle too (bze1); with this both show their side handles
            // locked back after the last shot (bze1, bze2). Before, the lock moved nothing to see (the weapon test of 8 December, 18:45: "if you
            // work it, it acts properly, it's just visual").
            if (s.reloadBoltByShapeName && bolt && !HoldsShapes(bolt))
                if (auto* const named = BoltByShapeName(a_held, magazine)) {
                    if (s.reloadLog) REX::INFO("reload: '{}': nothing to see under WeaponBolt, and '{}' holds only a bolt's shapes: '{}' is the bolt ([Reload] bBoltByShapeName)",
                        a_held->name.c_str(), named->name.c_str(), named->name.c_str());
                    bolt = named;
                }
            // [Reload] sCellWeapons: a gun listed with its cell's shape under WeaponMagazine has that shape moved as its magazine. The rest of
            // WeaponMagazine stays: the Gatling Laser's arms and claws. A gun with no WeaponBolt (the Plasma) has no slide to work, nor needs one.
            CellEntry cellEntry;
            bool cell = false;
            if (!s.reloadCellWeapons.empty() && magazine)
                if (auto* const player = RE::PlayerCharacter::GetSingleton())
                    if (auto* const form = EquippedGun(player).form; form && CellOf(s.reloadCellWeapons, KeyOf(form), cellEntry)) {
                        RE::NiAVObject* found = nullptr;
                        const auto look = [&](auto&& a_self, RE::NiAVObject* a_object) -> void {
                            if (!a_object || found) return;
                            if (NameStarts(a_object->name.c_str(), cellEntry.shape)) { found = a_object; return; }
                            if (auto* const node = a_object->IsNode())
                                for (auto& child : node->children) a_self(a_self, child.get());
                        };
                        look(look, magazine);
                        if (s.reloadLog) REX::INFO("reload: '{}': on sCellWeapons, its cell '{}' {}", a_held->name.c_str(), cellEntry.shape, found ? std::format("is '{}'", found->name.c_str()) : std::string("isn't under WeaponMagazine"));
                        if (found) { magazine = found; cell = true; }
                    }
            if (s.reloadLogTree) {
                int budget = 400;
                const auto tree = [&](auto&& a_self, RE::NiAVObject* a_object, int a_depth) -> void {
                    if (!a_object || budget-- <= 0 || a_depth > 40) return;
                    const auto& t = a_object->local.translate;
                    const auto& r = a_object->local.rotate;
                    REX::INFO("reload: tree {:{}}{} '{}' culled {} at ({:.2f} {:.2f} {:.2f}) rows ({:.3f} {:.3f} {:.3f}) ({:.3f} {:.3f} {:.3f}) ({:.3f} {:.3f} {:.3f}) scale {:.2f} radius {:.1f}", "", a_depth,
                        a_object->GetRTTI() ? a_object->GetRTTI()->GetName() : "?", a_object->name.c_str(), a_object->GetAppCulled(), t.x, t.y, t.z, r.entry[0].x, r.entry[0].y, r.entry[0].z,
                        r.entry[1].x, r.entry[1].y, r.entry[1].z, r.entry[2].x, r.entry[2].y, r.entry[2].z, a_object->local.scale, a_object->worldBound.fRadius);
                    if (auto* const node = a_object->IsNode())
                        for (auto& child : node->children) a_self(a_self, child.get(), a_depth + 1);
                };
                tree(tree, a_held, 0);
            }
            // [Reload] sAmmoModelWeapons wins over a magazine: the Broadsider with its Multi Shot Canister has all three nodes, but what
            // they'd move as its magazine is the barrels (run bdr5).
            bool ammoListed = false;
            if (!cell && s.reloadSingleRounds && !s.reloadAmmoModelWeapons.empty())
                if (auto* const player = RE::PlayerCharacter::GetSingleton())
                    if (auto* const form = EquippedGun(player).form) {
                        std::string unused;
                        ammoListed = AmmoModelOf(s.reloadAmmoModelWeapons, KeyOf(form), unused);
                    }
            // [Reload] sMagazineWithoutPlug: a gun listed has WeaponMagazine taken out as its magazine with no P-Mag, as some mods' pistols
            // and rifles with a box magazine have none (Weaponsmith Extended 2's Glock 20 and FN Five-seveN; the 2026-11-29 sweep, wsw).
            bool withoutPlug = false;
            if (!cell && magazine && !plug && bolt && !s.reloadMagazineWithoutPlug.empty())
                if (auto* const player = RE::PlayerCharacter::GetSingleton())
                    if (auto* const form = EquippedGun(player).form; form && OnKeys(s.reloadMagazineWithoutPlug, KeyOf(form))) {
                        withoutPlug = true;
                        if (s.reloadLog) REX::INFO("reload: '{}': no P-Mag, but on sMagazineWithoutPlug: WeaponMagazine is its magazine", a_held->name.c_str());
                    }
            Parts parts;
            parts.serial = s_serial;
            parts.measured = true;
            parts.cell = cell;
            parts.complete = cell || (magazine && (plug || withoutPlug) && bolt && !ammoListed);
            if (cell && !bolt) bolt = magazine;   // no slide: where it would be is never wanted
            g_learnedLift = 0;   // bWorkBolt: nothing seen of this gun's bolt yet
            g_learnedTravel = 0;
            g_learnedSerial = s_serial;
            if (s.reloadLog) REX::INFO("reload: '{}': magazine {}, plug {}, bolt {}", a_held->name.c_str(), magazine != nullptr, plug != nullptr, bolt != nullptr);
            if (parts.complete) {
                s_magazine = magazine;
                s_bolt = bolt;
                s_magazineRest = magazine->local;
                s_boltRest = bolt->local;
                s_magazineOnGun = parts.magazine = chainOf(magazine);
                s_boltOnGun = parts.bolt = chainOf(bolt);
                // [Reload] iBoltCompanions: what else goes back with the bolt (Weaponsmith Extended 2's Patriot: its WeaponBolt is the charging
                // handle, and M4Bolt on WeaponExtra2 stayed shut on the lock, the weapon test of 10 December, 11:36: "no"; the FAL's left handle
                // on WeaponExtra3 stayed put, 11:46-11:52).
                if (s.reloadBoltCompanions > 0) {
                    std::vector<RE::NiAVObject*> found;
                    BoltCompanions(a_held, bolt, magazine, s.reloadBoltCompanionShapes, found);
                    for (auto* const c : found) {
                        // [Reload] sBoltHandleShapes: a charging handle, every shape of it so named, which doesn't ride with the bolt (the
                        // FAL's left handle, the user's answer of 10 December: the real way). Reached for where it is at rest.
                        bool handle = !s.reloadBoltHandleShapes.empty();
                        if (auto* const n = c->IsNode())
                            for (auto& k : n->children) if (k && !CompanionShape(k->name.c_str(), s.reloadBoltHandleShapes)) handle = false;
                        const Xform onGun = chainOf(c);
                        s_boltCompanions.push_back({ RE::NiPointer<RE::NiAVObject>(c), c->local, onGun, handle });
                        if (handle && !parts.handleKnown) {
                            shape::Box box;
                            const m::Vec3 middle = MiddleOnGun(c, onGun, &box);
                            if (!box.Empty()) {
                                parts.handleKnown = true;
                                parts.handleReach = middle;
                            }
                        }
                        if (s.reloadLog) {
                            std::string shapes;
                            if (auto* const n = c->IsNode())
                                for (auto& k : n->children) if (k && shapes.size() < 120) shapes += std::format("{}'{}'", shapes.empty() ? "" : ", ", k->name.c_str());
                            if (handle)
                                REX::INFO("reload: '{}': '{}' ({}) is the charging handle of the bolt '{}': it stays forward on the lock, and the hand takes it{} "
                                          "([Reload] sBoltHandleShapes)", a_held->name.c_str(), c->name.c_str(), shapes, bolt->name.c_str(),
                                    parts.handleKnown ? std::format(" at ({:.1f} {:.1f} {:.1f}) on the gun", parts.handleReach.x, parts.handleReach.y, parts.handleReach.z) : std::string(" where the bolt is"));
                            else
                                REX::INFO("reload: '{}': '{}' ({}) goes back with the bolt '{}' ([Reload] iBoltCompanions {})", a_held->name.c_str(), c->name.c_str(), shapes,
                                    bolt->name.c_str(), s.reloadBoltCompanions);
                        }
                    }
                }
                // [Reload] fSlideOffShapesUnits: a slide whose node's origin is that far off its shapes is reached for at their box's middle.
                // Weaponsmith Extended 2's Survivalist's Rifle has its bolt on WeaponExtra2 (bBoltByShapeName), whose origin is 16.1 units off
                // its shapes' box, 8 under the gun: "it's visually right, but the place where I have to put my hand is below where it is
                // visually" (the user's weapon test of 10 December, 11:40). Reached for at (-0.8 22.1 4.7) on the gun since (svx1).
                if (s.reloadSlideOffShapes > 0) {
                    shape::Box box;
                    const m::Vec3 middle = MiddleOnGun(bolt, parts.bolt, &box);
                    if (!box.Empty()) {
                        const m::Vec3 out{ std::max({ box.lo.x, -box.hi.x, 0.0f }), std::max({ box.lo.y, -box.hi.y, 0.0f }), std::max({ box.lo.z, -box.hi.z, 0.0f }) };
                        const float off = m::Length(out);
                        if (off > s.reloadSlideOffShapes) {
                            parts.slideReachKnown = true;
                            parts.slideReach = middle;
                        }
                        if (s.reloadLog) REX::INFO("reload: '{}': the slide '{}' has its origin {:.1f} units off its shapes' box{} ([Reload] fSlideOffShapesUnits)", a_held->name.c_str(),
                            bolt->name.c_str(), off, parts.slideReachKnown ? std::format(": reached for at their middle, ({:.1f} {:.1f} {:.1f}) on the gun", middle.x, middle.y, middle.z) : std::string());
                    }
                }
                // Its bound is a sphere on its origin, its top, so the radius is about its length: 8 units on the 10mm (run mg2).
                s_length = parts.length = magazine->worldBound.fRadius > 1 ? magazine->worldBound.fRadius : 8.0f;
                // Measured for bLog too, so the log can say whether the capsules let it into the gun.
                // [Reload] bHideMagazineCopies: a second magazine where the magazine sits, which the game's own reload swaps in.
                std::vector<RE::NiAVObject*> copies;
                if (s.reloadHideMagazineCopies) {
                    shape::Box seated;
                    MeasureMagazine(magazine, magazine, seated);
                    if (!seated.Empty()) MagazineCopies(a_held, a_weaponNode, magazine, bolt, hands::Inverse(s_magazineOnGun), seated, copies);
                    for (auto* const c : copies) {
                        s_magazineCopies.push_back({ RE::NiPointer<RE::NiAVObject>(c), c->local.scale });
                        if (s.reloadLog) {
                            std::string shapes;
                            if (auto* const n = c->IsNode())
                                for (auto& k : n->children) if (k && shapes.size() < 120) shapes += std::format("{}'{}'", shapes.empty() ? "" : ", ", k->name.c_str());
                            REX::INFO("reload: '{}': '{}' ({}) is a copy of the magazine where it sits: hidden while the magazine's out, and no part of the well's walls "
                                      "([Reload] bHideMagazineCopies)", a_held->name.c_str(), c->name.c_str(), shapes.empty() ? std::string("a shape") : shapes);
                        }
                    }
                }
                if (s.reloadCollide && (s.reloadMeasureShapes || s.reloadLog)) parts.geometry = s_geometry = Measure(a_held, a_weaponNode, magazine, s_magazineOnGun, cell, copies);
                // fHeldAtMiddleUnits: an origin well outside the magazine's box (Combined Arms' AUG's, 15.6 units in front of it) is no place
                // to hold it, turn it about or run it up the well from. Its box's middle stands in: the frame the reload keeps for it moves
                // there and its box with it, and the node is put back by as much where it's drawn (PoseParts).
                parts.heldAt = parts.geometry && !parts.geometry->magazine.Empty()
                    ? well::HeldPoint(s.reloadHeldAtMiddle, parts.geometry->magazine.lo, parts.geometry->magazine.hi) : m::Vec3{};
                s_fromNode = Xform{};
                if (parts.heldAt.x != 0 || parts.heldAt.y != 0 || parts.heldAt.z != 0) {
                    s_fromNode.t = parts.heldAt;
                    s_magazineOnGun = parts.magazine = hands::Compose(parts.magazine, s_fromNode);
                    auto moved = std::make_shared<Geometry>(*parts.geometry);
                    moved->magazine.lo = m::Sub(moved->magazine.lo, parts.heldAt);
                    moved->magazine.hi = m::Sub(moved->magazine.hi, parts.heldAt);
                    parts.geometry = s_geometry = moved;
                    if (s.reloadLog)
                        REX::INFO("reload: '{}': its origin is outside its magazine: its box's middle, ({:.2f} {:.2f} {:.2f}) in its axes, stands in for it ([Reload] fHeldAtMiddleUnits)",
                            a_held->name.c_str(), parts.heldAt.x, parts.heldAt.y, parts.heldAt.z);
                }
                // bMagazineOnPlug: P-Mag's magazine may load from the side, as the Pipe's does: it runs out to its box's farthest face. Any other
                // magazine runs down -z, as every gun's proven so far does.
                // sCellWeapons: a cell runs out the way listed, or to its box's farthest face as P-Mag's does.
                if (cell && cellEntry.way) parts.ownDown = cellEntry.down;
                else if ((magazine == plug || cell) && parts.geometry && !parts.geometry->magazine.Empty())
                    parts.ownDown = well::FarthestFace(parts.geometry->magazine.lo, parts.geometry->magazine.hi);
                // sMagazineWays: WeaponMagazine itself in another way, as listed. The Assault Rifle's goes in from its left: its standard
                // magazine's box reaches 13.2 units out along its -x and 1.1 down its -z, and in up -z it slid up into the gun from below
                // (the user's weapon test, 2026-11-22 23:06 and 23:07, the drum and the quick eject magazine: "it slides up rather than
                // clicks in horizontally").
                // An entry may name a magazine mod as well as a gun, and the mod's comes first: Combined Arms' M249 takes its box magazines and
                // drum in from its left, 36 degrees below level, and its belt boxes from below (the user's weapon test of 8 December, 15:28:55,
                // the drum: "should go in at 45 degrees, not straight from below").
                else if (magazine != plug && !cell && !s.reloadMagazineWays.empty()) {
                    auto* const player = RE::PlayerCharacter::GetSingleton();
                    auto* const form = player ? EquippedGun(player).form : nullptr;
                    m::Vec3 way{};
                    std::string by;
                    if (form)
                        for (const std::string& mod : scope::ModKeysOf(player, form))
                            if (MagazineWayOf(s.reloadMagazineWays, mod, way)) { by = "its mod " + mod; break; }
                    if (by.empty() && form && MagazineWayOf(s.reloadMagazineWays, KeyOf(form), way)) by = "the gun";
                    if (!by.empty()) {
                        parts.ownDown = way;
                        if (s.reloadLog) REX::INFO("reload: '{}': its magazine runs out along ({:.2f} {:.2f} {:.2f}) in its axes, as sMagazineWays says for {}", a_held->name.c_str(), way.x, way.y, way.z, by);
                    }
                }
                s_ownDown = parts.ownDown;
                if (s.reloadLog && (magazine == plug || cell))
                    REX::INFO("reload: the {} runs out along ({:.2f} {:.2f} {:.2f}) in its axes{}", cell ? "cell" : "P-Mag's magazine", parts.ownDown.x, parts.ownDown.y, parts.ownDown.z,
                        cell && cellEntry.way ? ", as sCellWeapons says" : "");
                if (s.reloadLog && cell && parts.geometry && !parts.geometry->magazine.Empty()) {
                    const auto& g = parts.geometry->magazine;
                    REX::INFO("reload: the cell's box in its axes ({:.1f} {:.1f} {:.1f}) to ({:.1f} {:.1f} {:.1f})", g.lo.x, g.lo.y, g.lo.z, g.hi.x, g.hi.y, g.hi.z);
                }
                if (s.reloadLog) {
                    const auto& r = parts.magazine.r;
                    REX::INFO("reload: the magazine on the gun at ({:.2f} {:.2f} {:.2f}), its axes x ({:.2f} {:.2f} {:.2f}) y ({:.2f} {:.2f} {:.2f}) z ({:.2f} {:.2f} {:.2f}); its bound {:.1f} across",
                        parts.magazine.t.x, parts.magazine.t.y, parts.magazine.t.z, r.m[0][0], r.m[1][0], r.m[2][0], r.m[0][1], r.m[1][1], r.m[2][1], r.m[0][2], r.m[1][2], r.m[2][2],
                        2 * magazine->worldBound.fRadius);
                }
            }
            // The [Reload] lists of guns name them plugin|id: the gun in the hand's. Only for a gun without a magazine.
            std::string key;
            s_key.clear();
            s_name.clear();
            if (!parts.complete)
                if (auto* const player = RE::PlayerCharacter::GetSingleton())
                    if (auto* const form = EquippedGun(player).form) {
                        key = s_key = KeyOf(form);
                        s_name = std::string(RE::TESFullName::GetFullName(*form));
                    }
            if (parts.complete && s.reloadWatchGameReload)   // dev: named for the watch of the game's reload alone; key stays empty
                if (auto* const player = RE::PlayerCharacter::GetSingleton())
                    if (auto* const form = EquippedGun(player).form) {
                        s_key = KeyOf(form);
                        s_name = std::string(RE::TESFullName::GetFullName(*form));
                    }
            Opening opening;
            BreechRecord record;
            // On sAmmoModelWeapons, a learned sBreech is left aside here as in Discover: the gun's loaded a round at a time (prt1, prt2).
            const bool learned = !parts.complete && !ammoListed && LearnedBreech(key, record);
            if (!parts.complete && (learned || OpeningOf(s.reloadBreechWeapons, key, opening))) {
                // A learned sBreech, or sBreechWeapons, found with bBreeches off too, so Discover can say why it's the game's reload: the opener
                // by name, and on it the load: the record's shapes by name, or sBreechWeapons' by parts of their names. The rest turn with it.
                const RE::BSFixedString openerName{ learned ? record.opener.c_str() : s.reloadBreechOpenerNode.c_str() };
                auto* const opener = a_held->GetObjectByName(openerName);
                std::vector<RoundShape> all;
                if (opener) CollectShapes(opener, opener, all);
                s_openerShapes.clear();
                s_loadShapes.clear();
                const auto isLoad = [&](const char* a_name) {
                    if (!learned) return NameHasAny(a_name, s.reloadBreechLoadShapes);
                    return std::find(record.load.begin(), record.load.end(), std::string_view(a_name)) != record.load.end();
                };
                for (auto& r : all) (isLoad(r.node->name.c_str()) ? s_loadShapes : s_openerShapes).push_back(r);
                // A load the gun keeps hidden by scale, as it might a speedloader it shows only in its own reload, is held and falls at full size.
                for (auto& r : s_loadShapes) {
                    if (s.reloadLog) REX::INFO("reload:   the load: '{}', its scale {:.3f}, on the opener {:.3f}, in the world {:.3f}, culled {}", r.node->name.c_str(), r.rest.scale, r.chain.s, r.node->world.scale, r.node->GetAppCulled());
                    if (r.chain.s < 0.05f) r.chain.s = 1;
                }
                if (s.reloadLog) REX::INFO("reload: '{}': opener '{}' {}, {} shapes on it, {} of them the load{}", a_held->name.c_str(), openerName.c_str(), opener != nullptr, all.size(), s_loadShapes.size(),
                    learned ? ", as its sBreech has them" : "");
                if (opener && !s_loadShapes.empty()) {
                    parts.breech = s_breech = true;
                    s_opener = opener;
                    s_openerOnGun = parts.opener = chainOf(opener);
                    // A learned ejector: the shapes turning with the opener that are under it, pushed along record.push (on the opener's frame).
                    s_ejectorPush = {};
                    if (learned && !record.ejector.empty()) {
                        const RE::BSFixedString ejectorName{ record.ejector.c_str() };
                        if (const auto* const ejector = opener->GetObjectByName(ejectorName)) {
                            int marked = 0;
                            for (auto& r : s_openerShapes)
                                for (const RE::NiAVObject* n = r.node; n && n != opener; n = n->parent)
                                    if (n == ejector) { r.ejector = true; ++marked; break; }
                            s_ejectorPush = record.push;
                            if (s.reloadLog) REX::INFO("reload:   the ejector '{}': {} shapes on it, pushed ({:.2f} {:.2f} {:.2f}) on the opener", record.ejector, marked, record.push.x, record.push.y, record.push.z);
                        } else if (s.reloadLog) REX::INFO("reload:   the ejector '{}' isn't on the opener", record.ejector);
                    }
                    // bHammers: a gun on sHammerWeapons, its hammer: sHammerNode, or the node holding a shape with "Hammer" in its name. As it
                    // sits now, at rest, it's cocked (runs cm1, cm2).
                    if (s.reloadHammers && OnKeys(s.reloadHammerWeapons, key)) {
                        RE::NiAVObject* hammer = s.reloadHammerNode.empty() ? nullptr : a_held->GetObjectByName(RE::BSFixedString{ s.reloadHammerNode.c_str() });
                        const char* how = "sHammerNode";
                        if (!hammer) {
                            const auto find = [&](auto&& self, RE::NiAVObject* a_node, int a_depth) -> RE::NiAVObject* {
                                if (!a_node || a_depth > 12) return nullptr;
                                if (a_node->IsGeometry()) return NameHasAny(a_node->name.c_str(), "Hammer") ? a_node->parent : nullptr;
                                if (auto* const node = a_node->IsNode())
                                    for (auto& child : node->children)
                                        if (auto* const found = self(self, child.get(), a_depth + 1)) return found;
                                return nullptr;
                            };
                            hammer = find(find, a_held, 0);
                            how = "its shape's name";
                        }
                        if (hammer && hammer != a_held && hammer->parent) {
                            s_hammer = hammer;
                            s_hammerRest = hammer->local;
                            parts.hammer = true;
                            parts.hammerOn = chainOf(hammer);
                            s_hammerSpur = {};
                            MeasurePoints(hammer, hammer, s_hammerSpur);
                            if (s.reloadLog) {
                                std::vector<RoundShape> on;
                                CollectShapes(hammer, hammer, on);
                                std::string names;
                                for (const auto& r : on) names += std::format("{}'{}'", names.empty() ? "" : ", ", r.node->name.c_str());
                                const auto& l = hammer->local;
                                REX::INFO("reload:   the hammer '{}', by {}, with {}: on the gun at ({:.2f} {:.2f} {:.2f}), its local ({:.3f} {:.3f} {:.3f}) rows ({:.3f} {:.3f} {:.3f}) ({:.3f} {:.3f} {:.3f}) ({:.3f} {:.3f} {:.3f})",
                                    hammer->name.c_str(), how, names.empty() ? "no shapes" : names, parts.hammerOn.t.x, parts.hammerOn.t.y, parts.hammerOn.t.z, l.translate.x, l.translate.y, l.translate.z,
                                    l.rotate.entry[0].x, l.rotate.entry[0].y, l.rotate.entry[0].z, l.rotate.entry[1].x, l.rotate.entry[1].y, l.rotate.entry[1].z, l.rotate.entry[2].x, l.rotate.entry[2].y, l.rotate.entry[2].z);
                                REX::INFO("reload:   the hammer's spur {} ([Reload] bHammerThumbStroke)", s_hammerSpur.Found()
                                    ? std::format("at ({:.2f} {:.2f} {:.2f}) in its axes, {:.2f} from its pivot, of {} points", s_hammerSpur.at.x, s_hammerSpur.at.y, s_hammerSpur.at.z, std::sqrt(s_hammerSpur.r2), s_hammerSpur.points)
                                    : std::format("not read, {} points", s_hammerSpur.points));
                            }
                        } else if (s.reloadLog) REX::INFO("reload:   on sHammerWeapons, but no hammer: no '{}', nor a shape named with Hammer", s.reloadHammerNode);
                    }
                    // Held, and found in the gun, by its middle; and in chambers, by where each shape's box is on the opener.
                    shape::Box box;
                    std::vector<LoadBox> boxes;
                    for (const auto& r : s_loadShapes) {
                        shape::Box own, onOpener;
                        MeasureMagazine(r.node, r.node, own);
                        if (own.Empty()) onOpener.Add(r.chain.t);
                        else for (int c = 0; c < 8; ++c) onOpener.Add(hands::Apply(r.chain, m::Vec3{ c & 1 ? own.hi.x : own.lo.x, c & 2 ? own.hi.y : own.lo.y, c & 4 ? own.hi.z : own.lo.z }));
                        boxes.push_back({ onOpener.lo, onOpener.hi });
                        if (own.Empty()) continue;
                        box.Add(onOpener.lo);
                        box.Add(onOpener.hi);
                    }
                    const m::Vec3 middle = box.Empty() ? m::Vec3{} : m::Scale(m::Add(box.lo, box.hi), 0.5f);
                    // Chambers in the order of their shapes' names (ShotgunShellL before ShotgunShellR), as NVVR orders them by number.
                    std::vector<int> chamber = ChambersOf(boxes, s.reloadBreechChamberGap);
                    int chambers = 0;
                    for (const int c : chamber) chambers = std::max(chambers, c + 1);
                    if (chambers > kMaxChambers || chambers < 1) { chambers = 1; std::fill(chamber.begin(), chamber.end(), 0); }
                    std::vector<std::string> first(chambers);
                    for (std::size_t i = 0; i < s_loadShapes.size(); ++i) {
                        const std::string name = s_loadShapes[i].node->name.c_str();
                        if (first[chamber[i]].empty() || name < first[chamber[i]]) first[chamber[i]] = name;
                    }
                    std::vector<int> order(chambers), place(chambers);
                    for (int c = 0; c < chambers; ++c) order[c] = c;
                    std::sort(order.begin(), order.end(), [&](int a, int b) { return first[a] < first[b]; });
                    for (int k = 0; k < chambers; ++k) place[order[k]] = k;
                    shape::Box each[kMaxChambers];
                    for (std::size_t i = 0; i < s_loadShapes.size(); ++i) {
                        chamber[i] = place[chamber[i]];
                        each[chamber[i]].Add(boxes[i].lo);
                        each[chamber[i]].Add(boxes[i].hi);
                    }
                    parts.chambers = chambers;
                    for (int c = 0; c < chambers; ++c) parts.chamberMiddle[c] = chambers == 1 ? middle : each[c].Centre();
                    for (std::size_t i = 0; i < s_loadShapes.size(); ++i) {
                        auto& r = s_loadShapes[i];
                        r.chamber = chamber[i];
                        r.inChamber = r.chain;
                        r.inChamber.t = m::Sub(r.chain.t, parts.chamberMiddle[r.chamber]);
                        r.chain.t = m::Sub(r.chain.t, middle);
                        r.bullet = NameMatches(r.node->name.c_str(), s.reloadBreechBulletShapes);
                    }
                    s_chambers = chambers;
                    parts.loadMiddle = middle;
                    parts.loadLength = box.Empty() ? 4.0f : std::max(1.0f, box.hi.y - box.lo.y);
                    if (s.reloadLog)
                        for (std::size_t i = 0; i < s_loadShapes.size(); ++i) {
                            const auto& r = s_loadShapes[i];
                            const auto& c = parts.chamberMiddle[r.chamber];
                            REX::INFO("reload:   '{}' in chamber {} of {}, its middle at ({:.2f} {:.2f} {:.2f}) on the opener{}", r.node->name.c_str(), r.chamber, chambers, c.x, c.y, c.z, r.bullet ? "; a bullet" : "");
                        }
                    if (s.reloadLog) {
                        REX::INFO("reload:   the load's middle at ({:.2f} {:.2f} {:.2f}) on the opener, {:.1f} long; the opener on the gun at ({:.1f} {:.1f} {:.1f})", middle.x, middle.y, middle.z,
                            parts.loadLength, parts.opener.t.x, parts.opener.t.y, parts.opener.t.z);
                        for (const auto& r : s_openerShapes) REX::INFO("reload:   turning with it: '{}'", r.node->name.c_str());
                    }
                }
            }
            // [Reload] bWorkPump: a gun on sPumpWeapons, its gate (sPumpGateNode), the round its own reload shows (sPumpRoundNode) and its bolt,
            // which carries the forend: the SPAS-12's Pump_Mesh and the China Lake's and Holorifle's pump are on WeaponBolt, which the game's
            // own pump draws 5.87 and 6.68 units straight back (pmp0, pmp3, pmp4). No lever: the off hand draws the forend.
            if (!parts.complete && !parts.breech && s.reloadWorkPump && s.twoHand && !ammoListed && OnKeys(s.reloadPumpWeapons, key)) {
                const RE::BSFixedString gateName{ s.reloadPumpGateNode.c_str() }, roundName{ s.reloadPumpRoundNode.c_str() };
                auto* const gate = a_held->GetObjectByName(gateName);
                auto* const round = a_held->GetObjectByName(roundName);
                if (s.reloadLog) REX::INFO("reload: '{}': a pump gun: gate {}, round {}, forend (its bolt) {}", a_held->name.c_str(), gate != nullptr, round != nullptr, bolt != nullptr);
                if (gate && round && bolt) {
                    parts.single = parts.pump = s_single = s_pump = true;
                    s_bolt = bolt;
                    s_boltRest = bolt->local;
                    s_boltOnGun = parts.bolt = chainOf(bolt);
                    s_round = round;
                    s_roundRest = round->local;
                    s_roundOnGun = parts.round = chainOf(round);
                    // The round in the hand by its shapes' middle, as a bolt-fed gun's: the SPAS-12's shell is under WeaponMagazineChild1, 18
                    // units back from WeaponMagazine's origin; the China Lake's grenade and the Holorifle's cell are straight under it.
                    s_roundShapes.clear();
                    CollectShapes(round, round, s_roundShapes);
                    shape::Box all;
                    for (const auto& r : s_roundShapes) {
                        shape::Box box;
                        MeasureMagazine(r.node, r.node, box);
                        if (box.Empty()) continue;
                        for (int c = 0; c < 8; ++c) {
                            const m::Vec3 corner{ c & 1 ? box.hi.x : box.lo.x, c & 2 ? box.hi.y : box.lo.y, c & 4 ? box.hi.z : box.lo.z };
                            all.Add(hands::Apply(r.chain, corner));
                        }
                    }
                    const m::Vec3 middle = all.Empty() ? m::Vec3{} : m::Scale(m::Add(all.lo, all.hi), 0.5f);
                    for (auto& r : s_roundShapes) r.chain.t = m::Sub(r.chain.t, middle);
                    parts.gate = MiddleOnGun(gate, chainOf(gate));
                    parts.leverGrab = MiddleOnGun(bolt, parts.bolt);   // the forend's middle
                    if (s.reloadLog) {
                        const m::Vec3 size = all.Empty() ? m::Vec3{} : m::Sub(all.hi, all.lo);
                        REX::INFO("reload:   the gate on the gun at ({:.1f} {:.1f} {:.1f}), the forend's middle at ({:.1f} {:.1f} {:.1f}); the round {} shapes, ({:.1f} {:.1f} {:.1f}) across, held by its middle ({:.2f} {:.2f} {:.2f}) on '{}'",
                            parts.gate.x, parts.gate.y, parts.gate.z, parts.leverGrab.x, parts.leverGrab.y, parts.leverGrab.z, s_roundShapes.size(), size.x, size.y, size.z,
                            middle.x, middle.y, middle.z, round->name.c_str());
                    }
                }
            }
            // sAmmoModelWeapons wins over a lever gun's parts too: the Salvaged Assaultron Head has nodes by those names (run cse3).
            if (!parts.complete && !parts.single && !parts.breech && s.reloadSingleRounds && !ammoListed) {
                // A gun loaded a round at a time: its gate, its lever and the round its own reload shows, by name, and its bolt.
                const RE::BSFixedString gateName{ s.reloadGateNode.c_str() }, leverName{ s.reloadLeverNode.c_str() }, roundName{ s.reloadRoundNode.c_str() };
                auto* const gate = a_held->GetObjectByName(gateName);
                auto* const lever = a_held->GetObjectByName(leverName);
                auto* const round = a_held->GetObjectByName(roundName);
                if (s.reloadLog) REX::INFO("reload: '{}': gate {}, lever {}, round {}", a_held->name.c_str(), gate != nullptr, lever != nullptr, round != nullptr);
                if (gate && lever && round && bolt) {
                    parts.single = s_single = true;
                    s_bolt = bolt;
                    s_boltRest = bolt->local;
                    s_boltOnGun = parts.bolt = chainOf(bolt);
                    s_lever = lever;
                    s_leverRest = lever->local;
                    parts.lever = chainOf(lever);
                    s_round = round;
                    s_roundRest = round->local;
                    s_roundOnGun = parts.round = chainOf(round);
                    shape::Box gateBox, leverBox, roundBox;
                    parts.gate = MiddleOnGun(gate, chainOf(gate), &gateBox);
                    parts.leverGrab = MiddleOnGun(lever, parts.lever, &leverBox);
                    MiddleOnGun(round, parts.round, &roundBox);
                    const m::Vec3 arm = m::Sub(parts.leverGrab, parts.lever.t);
                    parts.leverReach = std::max(1.0f, std::sqrt(arm.y * arm.y + arm.z * arm.z));
                    if (s.reloadLog) {
                        const auto size = [](const shape::Box& b) { return b.Empty() ? m::Vec3{} : m::Sub(b.hi, b.lo); };
                        const m::Vec3 g = size(gateBox), l = size(leverBox), r = size(roundBox);
                        REX::INFO("reload:   sizes in their own axes: the gate ({:.1f} {:.1f} {:.1f}), the lever ({:.1f} {:.1f} {:.1f}), the round ({:.1f} {:.1f} {:.1f}); the round on the gun at ({:.1f} {:.1f} {:.1f})",
                            g.x, g.y, g.z, l.x, l.y, l.z, r.x, r.y, r.z, parts.round.t.x, parts.round.t.y, parts.round.t.z);
                    }
                }
            }
            if (!parts.complete && !parts.single && !parts.breech && s.reloadSingleRounds && OnKeys(s.reloadBoltFedWeapons, key)) {
                // sBoltFedWeapons: loaded through the open bolt, no lever: where the round goes in, the round its own reload shows, the bolt.
                const RE::BSFixedString gateName{ s.reloadBoltFedGateNode.c_str() }, roundName{ s.reloadRoundNode.c_str() };
                auto* const gate = a_held->GetObjectByName(gateName);
                auto* const round = a_held->GetObjectByName(roundName);
                if (s.reloadLog) REX::INFO("reload: '{}': through the bolt: gate {}, round {}, bolt {}", a_held->name.c_str(), gate != nullptr, round != nullptr, bolt != nullptr);
                if (gate && round && bolt) {
                    parts.boltFed = s_single = true;   // drawn as a single-round gun's round, with a bolt action's bolt
                    s_bolt = bolt;
                    s_boltRest = bolt->local;
                    s_boltOnGun = parts.bolt = chainOf(bolt);
                    // The round in the hand is the cartridge the gun shows in its chamber: every shape under the gate, its case and its bullet
                    // (the Pipe Bolt-Action's PipeRifleCasing:0 and, under WeaponMagazineChild1, PipeRifleBullet:0). The bullet alone is 1.8 units
                    // long and sat inside the palm, out of sight (runs br6 to br9; drawn six times its size in bs1, it was in the palm). The shapes
                    // are moved, not their nodes: the game puts WeaponMagazineChild1 back at its rest every frame before this draws (br5), and
                    // the shapes it leaves alone, as it does the bolt.
                    s_round = round;
                    s_roundRest = round->local;
                    s_roundOnGun = parts.round = chainOf(gate);
                    s_boltGate = gate;
                    s_boltGateRest = gate->local;
                    s_roundShapes.clear();
                    CollectShapes(gate, gate, s_roundShapes);
                    // Held by its middle: the gate's origin is the case's mouth (the case runs 3.66 units back from it, the bullet 0.9 ahead,
                    // run bc1), so the round sat mostly back inside the hand.
                    shape::Box all;
                    for (const auto& r : s_roundShapes) {
                        shape::Box box;
                        MeasureMagazine(r.node, r.node, box);
                        if (box.Empty()) continue;
                        for (int c = 0; c < 8; ++c) {
                            const m::Vec3 corner{ c & 1 ? box.hi.x : box.lo.x, c & 2 ? box.hi.y : box.lo.y, c & 4 ? box.hi.z : box.lo.z };
                            all.Add(hands::Apply(r.chain, corner));
                        }
                    }
                    const m::Vec3 middle = all.Empty() ? m::Vec3{} : m::Scale(m::Add(all.lo, all.hi), 0.5f);
                    for (auto& r : s_roundShapes) r.chain.t = m::Sub(r.chain.t, middle);
                    if (s.reloadLog) REX::INFO("reload: its round held by its middle, ({:.2f} {:.2f} {:.2f}) on the gate", middle.x, middle.y, middle.z);
                    if (s.reloadLog) {
                        for (const auto& r : s_roundShapes) {
                            shape::Box box;
                            MeasureMagazine(r.node, r.node, box);
                            REX::INFO("reload: its round drawn by '{}' at ({:.2f} {:.2f} {:.2f}) on the gate, in its own axes from ({:.2f} {:.2f} {:.2f}) to ({:.2f} {:.2f} {:.2f})", r.node->name.c_str(),
                                r.chain.t.x, r.chain.t.y, r.chain.t.z, box.lo.x, box.lo.y, box.lo.z, box.hi.x, box.hi.y, box.hi.z);
                        }
                    }
                    parts.gate = MiddleOnGun(gate, chainOf(gate));
                }
            }
            // [Reload] sAmmoModelWeapons: what's loaded isn't in the gun's model, so the round in the hand is the ammo's own (its MODL), loaded
            // once and copied onto the gate, where it sits when it goes in. There's no lever: each round is ready as it goes in. The bolt, if
            // there is one, stays as it is.
            std::string ammoGate;
            bool ammoWhole = false;
            bool ammoFromGun = false;   // the entry's "gun": the round is a copy of the gate as the gun's model has it
            bool ammoTaken = !parts.complete && !parts.single && !parts.breech && s.reloadSingleRounds && AmmoModelOf(s.reloadAmmoModelWeapons, key, ammoGate, &ammoWhole, &ammoFromGun);
            // [Reload] bHandReloadAll: a gun on no list that lacks what a reload by hand needs is loaded as an "all" entry is, at the first of
            // sHandReloadAllGates it has, its ammo's model taken anywhere near the gun (as sGateNearGun). The user's play test of 4 December:
            // "Everything that can use a hand reload, should"; five guns in the play logs had the game's reload.
            // Never a gun on sCrankWeapons, read below: from 4 to 14 December this took the Laser Musket, whose crank then did nothing.
            bool ammoAny = false;
            CellEntry cranked;
            if (!ammoTaken && s.reloadHandReloadAll && !CellOf(s.reloadCrankWeapons, key, cranked) && !parts.complete && !parts.single && !parts.breech && s.reloadSingleRounds && !OnKeys(s.reloadSkipWeapons, key)) {
                std::string_view names = s.reloadHandReloadAllGates;
                while (!names.empty() && !ammoTaken) {
                    const auto comma = names.find(',');
                    std::string name(names.substr(0, comma));
                    names.remove_prefix(comma == std::string_view::npos ? names.size() : comma + 1);
                    while (!name.empty() && name.front() == ' ') name.erase(name.begin());
                    while (!name.empty() && name.back() == ' ') name.pop_back();
                    auto* const node = name.empty() ? nullptr : a_held->GetObjectByName(RE::BSFixedString{ name.c_str() });
                    if (node && node != a_held && node->IsNode()) {
                        ammoGate = name;
                        ammoWhole = ammoTaken = ammoAny = true;
                    }
                }
                if (s.reloadLog) REX::INFO("reload: '{}': on no list and short of a hand reload's parts: {} ([Reload] bHandReloadAll)", key,
                    ammoAny ? std::format("loaded all at once at '{}' with its ammo's model, anywhere near the gun", ammoGate) : std::string("none of sHandReloadAllGates, the game's reload"));
            }
            if (ammoTaken) {
                auto* const gateNode = a_held->GetObjectByName(RE::BSFixedString{ ammoGate.c_str() });
                auto* const gate = gateNode ? gateNode->IsNode() : nullptr;
                auto* const player = RE::PlayerCharacter::GetSingleton();
                const auto equipped = player ? EquippedGun(player) : Equipped{};
                RE::TESAmmo* ammo = player ? player->GetCurrentAmmo(EquipIndex()) : nullptr;
                if (!ammo && equipped.instance) ammo = equipped.instance->ammo;
                const char* const path = ammo ? static_cast<RE::TESModel*>(ammo)->GetModel() : nullptr;
                RE::NiAVObject* round = nullptr;
                static const RE::BSFixedString& s_roundName = Forever<RE::BSFixedString>("NGVRAmmoRound");
                // Hung on the gun's root, at the gate: the game hides the gate's own node once it's fired (the Fat Man's
                // WeaponMagazineChild2), and a child of a hidden node isn't drawn (the user, 2026-11-09: the Fat Man's hand empty, run fm3).
                auto* const holder = a_held->IsNode();
                if (holder)
                    for (auto& child : holder->children)
                        if (child && child->name == s_roundName) round = child.get();   // put there when this gun was last found
                if (gate && holder && !round && (ammoFromGun || (path && *path))) {
                    RE::NiPointer<RE::NiNode> loaded;
                    auto error = RE::BSResource::ErrorCode::kNone;
                    if (!ammoFromGun) {
                        RE::BSModelDB::DBTraits::ArgsType args{};
                        args.prepareAfterLoad = 1;
                        args.performProcess = 1;
                        args.loadTextures = 1;
                        error = RE::BSModelDB::Demand(path, std::addressof(loaded), args);
                    }
                    // The model database keeps the one it loaded for everyone: the round is a copy of it. With "gun", a copy of the gate
                    // and what it holds: the Fat Man's WeaponMagazineChild2 has the MIRV's pack of nukes in it, where its ammo's model is
                    // one mini nuke (the user's play test, 2026-11-11; run mv1's tree).
                    auto* const copy = ammoFromGun ? static_cast<RE::NiAVObject*>(gate->Clone()) : loaded ? static_cast<RE::NiAVObject*>(loaded->Clone()) : nullptr;
                    // With "gun", the copy's origin is the gate's, its shapes off it along the gun: the MIRV's pack 9 to 39 units ahead (mvg5),
                    // where an ammo's model has its origin in its middle. A round's held by its origin (HeldRound), so the pack in the hand
                    // was out past the fingers and not seen in mvg5's still, the hand empty. Its children move so the middle of its shapes is
                    // its origin, and the copy moves back by as much, so on the gun it's where it was (mvg6: the pack in the hand).
                    m::Vec3 middle{};
                    if (copy && ammoFromGun) {
                        const bool culled = copy->GetAppCulled();
                        copy->SetAppCulled(false);
                        shape::Box box;
                        MeasureMagazine(copy, copy, box);
                        copy->SetAppCulled(culled);
                        if (!box.Empty()) middle = m::Scale(m::Add(box.lo, box.hi), 0.5f);
                        if (auto* const node = copy->IsNode())
                            for (auto& child : node->children)
                                if (child) { child->local.translate.x -= middle.x; child->local.translate.y -= middle.y; child->local.translate.z -= middle.z; }
                        if (s.reloadLog) REX::INFO("reload: '{}': the copy's shapes span ({:.1f} {:.1f} {:.1f}) to ({:.1f} {:.1f} {:.1f}) of its origin: moved to their middle",
                            key, box.lo.x, box.lo.y, box.lo.z, box.hi.x, box.hi.y, box.hi.z);
                    }
                    if (copy) {
                        copy->name = s_roundName;
                        // CommonLibF4's NiMatrix3 starts all zeros: {} alone made the round a point, measured (0 0 0) and drawn in the hand
                        // as nothing (the user's play test, 2026-11-09: the Broadsider's hand empty; run bsr5's rows all 0).
                        copy->local = {};
                        copy->local.rotate.MakeIdentity();
                        Xform onGun = hands::Compose(hands::Inverse(hands::ToXform(holder->world)), hands::ToXform(gate->world));
                        onGun.t = m::Add(onGun.t, m::Scale(m::Mul(onGun.r, middle), onGun.s));
                        hands::FromXform(onGun, copy->local);
                        // Without its collision: the round in the hand is only drawn, and the Fat Man's nuke has a body (run fm8).
                        int bodies = 0;
                        const auto strip = [&](auto&& a_self, RE::NiAVObject* a_object) -> void {
                            if (!a_object) return;
                            if (a_object->collisionObject) { a_object->collisionObject.reset(); ++bodies; }
                            if (auto* const node = a_object->IsNode())
                                for (auto& child : node->children) a_self(a_self, child.get());
                        };
                        strip(strip, copy);
                        if (bodies && s.reloadLog) REX::INFO("reload: '{}': its round's copy had {} collision objects, taken off", key, bodies);
                        copy->SetAppCulled(true);
                        holder->AttachChild(copy, true);
                        round = copy;
                    }
                    if (ammoFromGun) {
                        std::vector<RoundShape> shapes;
                        CollectShapes(gate, gate, shapes);
                        REX::INFO("reload: '{}': its round is a copy of '{}' as the gun has it, {} shapes: {}", key, ammoGate, shapes.size(), copy ? "put on the gate" : "not copied");
                    }
                    else REX::INFO("reload: '{}': its round is the ammo's model 'meshes\\{}': {}", key, path, copy ? "loaded onto the gate" : std::format("not loaded (error {})", static_cast<int>(error)));
                }
                if (s.reloadLog) REX::INFO("reload: '{}': on sAmmoModelWeapons, gate '{}' {}, round {}", a_held->name.c_str(), ammoGate, gate != nullptr, round != nullptr);
                if (gate && round) {
                    parts.single = parts.ammoModel = s_single = s_ammoModel = true;
                    s_gate = gate;
                    parts.ammoWhole = ammoWhole;
                    parts.ammoAny = ammoAny;
                    auto* const slide = bolt ? bolt : gate;
                    s_bolt = slide;
                    s_boltRest = slide->local;
                    s_boltOnGun = parts.bolt = chainOf(slide);
                    s_lever = nullptr;
                    s_round = round;
                    s_roundRest = round->local;
                    s_roundOnGun = parts.round = chainOf(round);
                    s_roundShapes.clear();
                    shape::Box roundBox;
                    // Measured shown: MeasureMagazine skips what's culled, and the round's culled till it's held, so it measured (0 0 0).
                    const bool roundCulled = round->GetAppCulled();
                    round->SetAppCulled(false);
                    parts.gate = MiddleOnGun(round, parts.round, &roundBox);
                    round->SetAppCulled(roundCulled);
                    if (s.reloadLog) {
                        const m::Vec3 size = roundBox.Empty() ? m::Vec3{} : m::Sub(roundBox.hi, roundBox.lo);
                        REX::INFO("reload:   the round ({:.1f} {:.1f} {:.1f}) in its own axes, its middle on the gun at ({:.1f} {:.1f} {:.1f})", size.x, size.y, size.z, parts.gate.x, parts.gate.y, parts.gate.z);
                    }
                    // [Reload] sGateShifts: where the round goes in, away from where it sits: the Broadsider's ball sits inside the barrel,
                    // and the user's had to be pushed through the gun to reach it; the Harpoon's goes in where the game's own reload brings it.
                    if (m::Vec3 shift; GateShiftOf(s.reloadGateShifts, key, shift)) {
                        parts.gate = m::Add(parts.gate, shift);
                        if (s.reloadLog) REX::INFO("reload:   the round goes in at ({:.1f} {:.1f} {:.1f}) on the gun, moved ({:.1f} {:.1f} {:.1f}) from its seat ([Reload] sGateShifts)",
                            parts.gate.x, parts.gate.y, parts.gate.z, shift.x, shift.y, shift.z);
                    }
                }
            }
            // [Reload] sCovers: a cover by its node's name, opened about its own origin and the axis listed while the magazine's out.
            s_cover = nullptr;
            s_coverShare = 0;
            g_coverSeen = false;
            std::string coverKey = key;   // key is only a gun's without a magazine; a cover is on one with
            if (coverKey.empty() && (!s.reloadCovers.empty() || !s.reloadLatches.empty()))
                if (auto* const player = RE::PlayerCharacter::GetSingleton())
                    if (auto* const form = EquippedGun(player).form) coverKey = KeyOf(form);
            if (CoverEntry coverEntry; CoverOf(s.reloadCovers, coverKey, coverEntry)) {
                auto* const cover = a_held->GetObjectByName(RE::BSFixedString{ coverEntry.node.c_str() });
                if (cover && cover != a_held && cover->parent) {
                    s_cover = cover;
                    s_coverRest = cover->local;
                    s_coverEntry = coverEntry;
                    g_coverSeen = true;
                }
                if (s.reloadLog) REX::INFO("reload: '{}': on sCovers, its cover '{}' {}", a_held->name.c_str(), coverEntry.node, s_cover ? std::format("opens {:.0f} degrees about ({:.2f} {:.2f} {:.2f}) of its own while the magazine's out",
                    coverEntry.degrees, coverEntry.axis.x, coverEntry.axis.y, coverEntry.axis.z) : std::string("isn't there"));
            }
            // [Reload] sLatches: a cover the off hand moves, found as sCovers' are; its place on the gun for the hand.
            if (CoverEntry latchEntry; !s_cover && CoverOf(s.reloadLatches, coverKey, latchEntry)) {
                auto* const latch = a_held->GetObjectByName(RE::BSFixedString{ latchEntry.node.c_str() });
                if (latch && latch != a_held && latch->parent) {
                    s_cover = latch;
                    s_coverRest = latch->local;
                    s_coverEntry = latchEntry;
                    parts.latch = true;
                    parts.latchOn = chainOf(latch);
                    parts.latchAxis = latchEntry.axis;
                    parts.latchDegrees = latchEntry.degrees;
                    // The handle's length: its bound's centre in its own axes, and as far again from the hinge. The 28 Nov weapon test's
                    // grip on the Gatling Laser's handle was 17.4 cm from the hinge.
                    if (latch->worldBound.fRadius > 0) {
                        const Xform own = hands::Inverse(hands::ToXform(latch->world));
                        const m::Vec3 c = hands::Apply(own, { latch->worldBound.center.x, latch->worldBound.center.y, latch->worldBound.center.z });
                        parts.latchFar = m::Scale(c, 2.0f);
                    }
                }
                if (s.reloadLog) {
                    const m::Vec3 axis = m::Mul(parts.latchOn.r, parts.latchAxis);
                    REX::INFO("reload: '{}': on sLatches, its latch '{}' {}", a_held->name.c_str(), latchEntry.node, parts.latch
                        ? std::format("hinged on the gun at ({:.2f} {:.2f} {:.2f}), turning {:.0f} degrees about ({:.2f} {:.2f} {:.2f}) of the gun; its handle reaches ({:.2f} {:.2f} {:.2f}) on the gun",
                              parts.latchOn.t.x, parts.latchOn.t.y, parts.latchOn.t.z, latchEntry.degrees, axis.x, axis.y, axis.z, hands::Apply(parts.latchOn, parts.latchFar).x,
                              hands::Apply(parts.latchOn, parts.latchFar).y, hands::Apply(parts.latchOn, parts.latchFar).z)
                        : std::string("isn't there"));
                }
            }
            // [Reload] sCrankWeapons: the crank by its node's name, turned about its own origin and the axis listed.
            s_crank = nullptr;
            if (CellEntry crankEntry; !parts.complete && !parts.single && !parts.breech && CellOf(s.reloadCrankWeapons, key, crankEntry)) {
                auto* const crank = a_held->GetObjectByName(RE::BSFixedString{ crankEntry.shape.c_str() });
                if (crank && crank != a_held && crank->parent) {
                    s_crank = crank;
                    s_crankRest = crank->local;
                    parts.crank = true;
                    parts.crankOn = chainOf(crank);
                    parts.crankAxis = crankEntry.way ? crankEntry.down : m::Vec3{ 1, 0, 0 };
                }
                if (s.reloadLog) {
                    const m::Vec3 axis = m::Mul(parts.crankOn.r, parts.crankAxis);
                    REX::INFO("reload: '{}': on sCrankWeapons, its crank '{}' {}", a_held->name.c_str(), crankEntry.shape, crank ? std::format("on the gun at ({:.2f} {:.2f} {:.2f}), turning about ({:.2f} {:.2f} {:.2f}) of the gun",
                        parts.crankOn.t.x, parts.crankOn.t.y, parts.crankOn.t.z, axis.x, axis.y, axis.z) : std::string("isn't there"));
                }
            }
            // [Reload] bBoltGrabAtHandle: the bolt's handle, where the grip takes it.
            if (s.reloadBoltGrabAtHandle && ((parts.complete && !parts.cell) || parts.boltFed) && s_bolt && s_bolt != s_magazine) {
                BoltHandle handle;
                MeasureBoltHandle(s_bolt, s_bolt, handle);
                parts.boltHandleKnown = handle.Found();
                parts.boltHandle = handle.at;
                if (s.reloadLog) {
                    const m::Vec3 on = hands::Apply(parts.bolt, handle.at);
                    REX::INFO("reload: '{}': the bolt '{}' {}", a_held->name.c_str(), s_bolt->name.c_str(), handle.Found()
                        ? std::format("has its handle at ({:.2f} {:.2f} {:.2f}) in its axes, {:.2f} units from its line, of {} points; on the gun at ({:.2f} {:.2f} {:.2f}) (bBoltGrabAtHandle)",
                            handle.at.x, handle.at.y, handle.at.z, handle.FromLine(), handle.points, on.x, on.y, on.z)
                        : std::format("has no handle to be read, {} points: taken at its origin", handle.points));
                }
            }
            std::scoped_lock l(g_mutex);
            g_parts = parts;
        }
        // bLearnBreeches: the game's own reload of this gun has begun (g_learnAsk). Every node under it is watched for fLearnSeconds against
        // where it was then, and what turned and what travelled out and back (LearnBreech) is kept as its sBreech. Then the gun is found
        // again, as if just drawn, so the breech is used from now on.
        if (const std::uint32_t ask = g_learnAsk; ask != s_learnAsk) {
            s_learnAsk = ask;
            if (!s_learning && !s_key.empty() && ((!s_breech && !s_single && !s_magazine) || s.reloadWatchGameReload)) {
                s_watched.clear();
                s_tracked.clear();
                const auto walk = [&](auto&& self, RE::NiAVObject* a_node, int a_parent, int a_depth) -> void {
                    if (!a_node || a_depth > 16 || s_watched.size() >= 512) return;
                    if (a_node->IsGeometry()) {
                        if (a_parent >= 0) {
                            ++s_tracked[a_parent].shapes;
                            if (NameHasAny(a_node->name.c_str(), s.reloadBreechLoadShapes)) s_tracked[a_parent].named = true;
                        }
                        return;
                    }
                    const int me = static_cast<int>(s_watched.size());
                    Watched w;
                    w.node.reset(a_node);
                    w.rest = w.last = hands::ToXform(a_node->local);
                    w.widest = {};
                    s_watched.push_back(std::move(w));
                    Tracked t;
                    t.parent = a_parent;
                    s_tracked.push_back(t);
                    if (auto* const node = a_node->IsNode())
                        for (auto& child : node->children) self(self, child.get(), me, a_depth + 1);
                };
                walk(walk, a_held, -1, 0);
                s_learning = true;
                s_learnStart = std::chrono::steady_clock::now();
                REX::INFO("reload: '{}' ({}): the game's reload began: watching {} nodes for {:.0f} seconds, to learn how it opens", s_key, s_name, s_watched.size(), s.reloadLearnSeconds);
            }
        }
        if (s_learning) {
            for (auto& w : s_watched) {
                const Xform now = hands::ToXform(w.node->local);
                const Xform d = hands::Compose(hands::Inverse(w.rest), now);
                m::Vec3 axis;
                if (const float turned = AxisOfTurn(d.r, axis); turned > w.turned) { w.turned = turned; w.widest = d; }
                const m::Vec3 moved = m::Sub(now.t, w.rest.t);
                if (const float travel = m::Length(moved); travel > w.travel) { w.travel = travel; w.far = moved; }
                w.last = d;
            }
            if (std::chrono::steady_clock::now() - s_learnStart >= std::chrono::duration<float>(s.reloadLearnSeconds)) {
                s_learning = false;
                for (std::size_t i = 0; i < s_watched.size(); ++i) {
                    const auto& w = s_watched[i];
                    auto& t = s_tracked[i];
                    m::Vec3 axis;
                    t.turned = w.turned;
                    t.slid = m::Length(w.widest.t) * w.rest.s;
                    t.travel = w.travel;
                    t.endOff = m::Length(w.last.t) * w.rest.s;
                    t.endTurn = AxisOfTurn(w.last.r, axis);
                }
                if (s.reloadWatchGameReload) {
                    // Watched only: each node that turned 5 degrees or moved 0.2 units, the axis of its widest turn in its own frame and where
                    // it went then, on its parent.
                    int said = 0;
                    for (std::size_t i = 0; i < s_watched.size() && said < 40; ++i) {
                        const auto& w = s_watched[i];
                        const auto& t = s_tracked[i];
                        if (t.turned < 5 && t.travel < 0.2f) continue;
                        ++said;
                        m::Vec3 axis{};
                        const float widest = AxisOfTurn(w.widest.r, axis);
                        REX::INFO("reload: watched '{}' under '{}': its widest turn {:.0f} degrees about ({:.2f} {:.2f} {:.2f}) of its own, then moved ({:.2f} {:.2f} {:.2f}); "
                                  "travelled {:.2f} at most, along ({:.2f} {:.2f} {:.2f}); ended {:.2f} units and {:.0f} degrees from where it began; {} shapes on it ([Reload] bWatchGameReload)",
                            std::string(w.node->name.c_str()), t.parent >= 0 ? std::string(s_watched[t.parent].node->name.c_str()) : std::string("-"), widest, axis.x, axis.y, axis.z,
                            w.widest.t.x, w.widest.t.y, w.widest.t.z, t.travel, w.far.x, w.far.y, w.far.z, t.endOff, t.endTurn, t.shapes);
                    }
                    REX::INFO("reload: '{}' ({}): the game's reload watched for {:.0f} s, {} of {} nodes moved ([Reload] bWatchGameReload)", s_key, s_name, s.reloadLearnSeconds, said, s_watched.size());
                    return;
                }
                LearnLimits limits;
                limits.turn = s.reloadLearnTurnDegrees;
                limits.slide = s.reloadLearnSlideUnits;
                limits.travel = s.reloadLearnTravelUnits;
                const Learned found = LearnBreech(s_tracked, limits);
                const auto nameOf = [&](int i) { return std::string(s_watched[i].node->name.c_str()); };
                const auto unique = [&](int i) {
                    const std::string name = nameOf(i);
                    if (name.empty()) return false;
                    int same = 0;
                    for (std::size_t j = 0; j < s_watched.size(); ++j) same += nameOf(static_cast<int>(j)) == name;
                    return same == 1;
                };
                if (s.reloadLog || found.opener < 0) {
                    // What moved, for a gun that didn't learn and for anyone checking one that did.
                    int said = 0;
                    for (std::size_t i = 0; i < s_watched.size() && said < 16; ++i) {
                        const auto& t = s_tracked[i];
                        if (t.turned < 10 && t.travel < 0.3f) continue;
                        ++said;
                        REX::INFO("reload:   '{}' under '{}': turned {:.0f} (drifting {:.2f}), travelled {:.2f}, ended {:.2f} and {:.0f} from where it began; {} shapes on it{}", nameOf(static_cast<int>(i)),
                            t.parent >= 0 ? nameOf(t.parent) : std::string("-"), t.turned, t.slid, t.travel, t.endOff, t.endTurn, t.shapes, t.named ? ", named as a load" : "");
                    }
                }
                std::string why = found.why;
                if (found.opener >= 0 && !unique(found.opener)) why = "the node that turned, '" + nameOf(found.opener) + "', hasn't a name of its own to find it by";
                BreechRecord record;
                if (why.empty()) {
                    auto* const opener = s_watched[found.opener].node.get();
                    record.opener = nameOf(found.opener);
                    const auto& widest = s_watched[found.opener].widest;
                    record.degrees = AxisOfTurn(widest.r, record.axis);
                    record.shift = m::Scale(widest.t, s_watched[found.opener].rest.s);
                    for (const int i : found.load) {
                        std::vector<RoundShape> shapes;
                        CollectShapes(s_watched[i].node.get(), s_watched[i].node.get(), shapes);
                        for (const auto& r : shapes)
                            if (std::string name = r.node->name.c_str(); !name.empty() && std::find(record.load.begin(), record.load.end(), name) == record.load.end()) record.load.push_back(std::move(name));
                    }
                    if (found.ejector >= 0 && unique(found.ejector) && s_watched[found.ejector].node->parent) {
                        const Xform chain = ChainTo(s_watched[found.ejector].node->parent, opener);
                        record.ejector = nameOf(found.ejector);
                        record.push = m::Scale(m::Mul(chain.r, s_watched[found.ejector].far), chain.s);
                    }
                    if (record.load.empty()) why = "the load's shapes have no names to find them by";
                }
                if (!why.empty()) {
                    REX::INFO("reload: '{}' ({}): nothing learned from its reload: {}", s_key, s_name, why);
                } else {
                    const std::string text = BreechText(record);
                    REX::INFO("reload: '{}' ({}): learned from its reload: sBreech={}{}", s_key, s_name, text, found.byName ? " (the load by sBreechLoadShapes: nothing travelled)" : "");
                    hands::SaveBreech(s_key, s_name, text);
                    s_held.reset();   // found again from the next frame, with its sBreech
                    return;
                }
            }
        }
        // The bolt where Update says, turned as bWorkBolt has it; and what the game's own animation does to it, learned. Both paths.
        const auto DrawBolt = [&](const Wanted& wanted, const Xform& gun, RE::NiUpdateData& data) {
            // bWorkBolt: the game's own fire animation still turns the bolt and draws it back after each shot. What it has written since this drew
            // the bolt last is how far this gun's bolt goes: the turn about the barrel's line (+y) against its rest, signed, and how far back.
            static RE::NiTransform s_boltWritten;
            static bool s_boltWrote = false;
            // [Reload] fBoltLearnSeconds: only for a while after a shot. The game writes it at other times too: closing the Pip-Boy or taking a
            // Stealth Boy put the Hunting Rifle's bolt in a pose read as -180 degrees and 17.7 cm (the user's play test, 2026-11-16; sbw1).
            static std::uint32_t s_boltShotsSeen = 0, s_boltShotsFor = 0;
            static std::chrono::steady_clock::time_point s_boltShotAt{};
            const auto boltNow = std::chrono::steady_clock::now();
            if (wanted.serial == s_serial && wanted.byHand) {
                if (s_boltShotsFor != s_serial) s_boltShotsFor = s_serial, s_boltShotsSeen = wanted.boltShots;   // shots before this gun don't count
                else if (wanted.boltShots != s_boltShotsSeen) s_boltShotsSeen = wanted.boltShots, s_boltShotAt = boltNow;
            }
            const float learnFor = s.reloadBoltLearnSeconds;
            const bool afterShot = learnFor <= 0 || (s_boltShotAt.time_since_epoch().count() != 0 && boltNow - s_boltShotAt < std::chrono::duration<float>(learnFor));
            if (wanted.byHand && s_boltWrote && std::memcmp(&s_bolt->local, &s_boltWritten, sizeof s_boltWritten) != 0 && !afterShot && s.reloadLog) {
                static auto s_skipSaid = std::chrono::steady_clock::time_point{};
                const RE::NiMatrix3 turn = s_boltRest.rotate.Transpose() * s_bolt->local.rotate;
                const float degrees = std::atan2(-turn.entry[0].z, turn.entry[0].x) * 57.29578f, back = s_boltRest.translate.y - s_bolt->local.translate.y;
                if ((std::fabs(degrees) >= 10 || back >= 1) && boltNow - s_skipSaid > std::chrono::seconds(1)) {   // what would have been learned
                    s_skipSaid = boltNow;
                    REX::INFO("reload: the game wrote the bolt, turned {:.0f} and back {:.1f} units, not after a shot: not learned ([Reload] fBoltLearnSeconds)", degrees, back);
                }
            }
            if (afterShot && wanted.byHand && s_boltWrote && std::memcmp(&s_bolt->local, &s_boltWritten, sizeof s_boltWritten) != 0) {
                const RE::NiMatrix3 turn = s_boltRest.rotate.Transpose() * s_bolt->local.rotate;
                const float degrees = std::atan2(-turn.entry[0].z, turn.entry[0].x) * 57.29578f;
                const float back = s_boltRest.translate.y - s_bolt->local.translate.y;
                if (std::fabs(degrees) > std::fabs(g_learnedLift.load())) g_learnedLift = degrees;
                if (back > g_learnedTravel) g_learnedTravel = back;
            }
            static bool s_lockSaid = false;   // bLog: the lock's slide said since it was last let go
            // [Reload] iBoltCompanions: put back at their rests, or carried as the bolt is (its move on the gun, about its own origin).
            const auto restCompanions = [&] {
                s_companionsMoved = false;
                for (auto& c : s_boltCompanions)
                    if (c.node && c.moved) {
                        c.moved = false;
                        c.node->local = c.rest;
                        c.node->UpdateDownwardPass(data, 0);
                    }
            };
            // One companion carried by a move of the bolt on the gun (target against its rest), or put back with no move.
            const auto carry = [&](BoltCompanion& c, const Xform* a_target) {
                if (!c.node || !c.node->parent || (!a_target && !c.moved)) return;
                c.moved = a_target != nullptr;
                if (a_target) hands::FromXform(hands::Compose(hands::Inverse(hands::ToXform(c.node->parent->world)), hands::Compose(gun, hands::Compose(hands::Compose(*a_target, hands::Inverse(s_boltOnGun)), c.onGun))), c.node->local);
                else c.node->local = c.rest;
                c.node->UpdateDownwardPass(data, 0);
            };
            if (wanted.pull <= 0 && !wanted.byHand) {
                s_lockSaid = false;
                s_boltWrote = false;
                if (s_boltMoved) {
                    s_boltMoved = false;
                    s_bolt->local = s_boltRest;
                    s_bolt->UpdateDownwardPass(data, 0);
                }
                restCompanions();
            } else {
                s_boltMoved = true;
                const Xform target = BoltDrawn(s_boltOnGun, wanted.pull, wanted.boltDegrees);
                hands::FromXform(hands::Compose(hands::Inverse(hands::ToXform(s_bolt->parent->world)), hands::Compose(gun, target)), s_bolt->local);
                s_bolt->UpdateDownwardPass(data, 0);
                // [Reload] iBoltCompanions: the bolt's companions as it moves (1: only in the hand); a charging handle (sBoltHandleShapes)
                // as far back as its own pull, which a locked bolt doesn't have.
                const bool ride = s.reloadBoltCompanions >= 2 || (s.reloadBoltCompanions == 1 && (wanted.byHand || wanted.slideHeld));
                const Xform handleTarget = BoltDrawn(s_boltOnGun, wanted.handlePull, 0);
                bool any = false;
                for (auto& c : s_boltCompanions) {
                    const bool moves = c.handle ? wanted.handlePull > 0 : ride;
                    carry(c, moves ? (c.handle ? &handleTarget : &target) : nullptr);
                    any = any || moves;
                }
                s_companionsMoved = any;
                s_boltWritten = s_bolt->local;
                s_boltWrote = wanted.byHand;
                // bLog: the slide held back for the lock, once as it starts, with what's drawn under the bolt's node and how far it went.
                if (!wanted.byHand && s.reloadLog && !s_lockSaid) {
                    const m::Vec3 moved = m::Sub(hands::ToXform(s_bolt->world).t, hands::Apply(gun, s_boltOnGun.t));
                    std::string under;
                    if (auto* const n = s_bolt->IsNode())
                        for (auto& c : n->children)
                            if (c && under.size() < 160) under += std::format("{}'{}'", under.empty() ? "" : ", ", c->name.c_str());
                    std::string with;
                    for (auto& c : s_boltCompanions)
                        if (c.node && c.moved) with += std::format("{}'{}'", with.empty() ? "; with it " : ", ", c.node->name.c_str());
                    for (auto& c : s_boltCompanions)
                        if (c.node && c.handle && wanted.handlePull <= 0) with += std::format("; its handle '{}' left forward", c.node->name.c_str());
                    REX::INFO("reload: the slide held back for the lock: '{}' {:.2f} units back ({:.2f} drawn from its rest); under it {}{}", s_bolt->name.c_str(), wanted.pull,
                        m::Length(moved), under.empty() ? std::string("nothing") : under, with);
                }
                s_lockSaid = !wanted.byHand;
                if (wanted.byHand && s.reloadLog) {
                    static auto s_said = std::chrono::steady_clock::now();
                    if (const auto now = std::chrono::steady_clock::now(); now - s_said > std::chrono::milliseconds(500)) {
                        s_said = now;
                        const auto& l = s_bolt->local;
                        const m::Vec3 palm = hands::Apply(hands::Inverse(hands::Compose(gun, target)), hands::Apply(a_leftHand, { s.reloadPalm, 0, 0 }));   // bHandOnBolt keeps it still
                        REX::INFO("reload: the bolt drawn turned {:.0f} and back {:.2f} units: local ({:.2f} {:.2f} {:.2f}), first row ({:.2f} {:.2f} {:.2f}); the left palm at ({:.2f} {:.2f} {:.2f}) in its frame", wanted.boltDegrees, wanted.pull,
                            l.translate.x, l.translate.y, l.translate.z, l.rotate.entry[0].x, l.rotate.entry[0].y, l.rotate.entry[0].z, palm.x, palm.y, palm.z);
                    }
                }
            }
        };
        // [Reload] sCovers: the cover drawn open while the magazine's out of the gun (held, falling or gone), shut as it's seated, each over
        // fCoverSeconds. The Alien Blaster's side cover swings out on its hinge as the game's reload opens it, so the cell isn't drawn
        // through it (the user's weapon test, 23 Nov).
        if (s_cover && s_cover->parent) {
            Wanted wanted;
            { std::scoped_lock l(g_mutex); wanted = g_wanted; }
            const bool open = wanted.serial == s_serial && (wanted.coverOnEject ? wanted.coverOpen : wanted.magazine != Shown::kInPlace);
            // sLatches: where the off hand has it, every frame it's off its rest.
            if (wanted.serial == s_serial && wanted.latchOn) {
                static float s_latchDrawn = 0;
                if (wanted.latchAngle != 0 || s_latchDrawn != 0) {
                    Xform l = hands::ToXform(s_coverRest);
                    l.r = m::Mul(l.r, CrankTurn(s_coverEntry.axis, wanted.latchAngle));
                    hands::FromXform(l, s_cover->local);
                    RE::NiUpdateData data;
                    s_cover->UpdateDownwardPass(data, 0);
                    s_latchDrawn = wanted.latchAngle;
                }
            } else {
                static auto s_coverLast = std::chrono::steady_clock::now();
                const auto coverNow = std::chrono::steady_clock::now();
                const float coverDt = std::min(std::chrono::duration<float>(coverNow - s_coverLast).count(), 0.1f);
                s_coverLast = coverNow;
                const float was = s_coverShare;
                const float step = s.reloadCoverSeconds > 1e-3f ? coverDt / s.reloadCoverSeconds : 1.0f;
                s_coverShare = std::clamp(s_coverShare + (open ? step : -step), 0.0f, 1.0f);
                if (s_coverShare > 0 || was > 0) {
                    Xform l = hands::ToXform(s_coverRest);
                    l.r = m::Mul(l.r, CrankTurn(s_coverEntry.axis, s_coverEntry.degrees * s_coverShare));
                    hands::FromXform(l, s_cover->local);
                    RE::NiUpdateData data;
                    s_cover->UpdateDownwardPass(data, 0);
                }
                if (s.reloadLog && (s_coverShare == 1) != (was == 1)) {
                    // Where a point a little behind the hinge (the Alien Blaster's cover's middle in its rest is 1.8 behind it) is drawn on the gun.
                    const Xform onGun = hands::Compose(hands::Inverse(hands::ToXform(s_cover->parent->world)), hands::ToXform(s_cover->world));
                    const m::Vec3 middle = hands::Apply(onGun, hands::Apply(hands::Inverse(hands::ToXform(s_coverRest)), m::Vec3{ -3.85f, 4.75f, 2.54f }));
                    REX::INFO("reload: the cover '{}' drawn {}: the point at (-3.85 4.75 2.54) in its rest drawn at ({:.2f} {:.2f} {:.2f}) on its parent (sCovers)",
                        s_cover->name.c_str(), s_coverShare == 1 ? "open" : "shutting", middle.x, middle.y, middle.z);
                }
            }
        }
        // sCrankWeapons: the crank drawn as far round as the hand's turned it, every frame, so the game's own turning of it doesn't show.
        if (s_crank) {
            if (!s_crank->parent) return;
            Wanted wanted;
            { std::scoped_lock l(g_mutex); wanted = g_wanted; }
            if (wanted.serial != s_serial) return;
            Xform l = hands::ToXform(s_crankRest);
            l.r = m::Mul(l.r, CrankTurn(wanted.crankAxis, wanted.crankDegrees));
            hands::FromXform(l, s_crank->local);
            RE::NiUpdateData data;
            s_crank->UpdateDownwardPass(data, 0);
            return;
        }
        if (s_breech) {
            if (!s_opener || !s_opener->parent) return;
            Wanted wanted;
            { std::scoped_lock l(g_mutex); wanted = g_wanted; }
            if (wanted.serial != s_serial) wanted = {};
            g_holdingRound = wanted.magazine == Shown::kHeld;   // the adjust mode moves its hold as a round's
            RE::NiUpdateData data;
            // bHammers: the hammer as the game thread has it, drawn every frame while it's cocked by hand, over the game's own thumbing of it.
            // And how far the game's fire animation drops it: its widest turn from rest in the second after each shot, read in a frame the game
            // wrote it (it differs from what this wrote last), as bWorkBolt learns the bolt's. Given to the game thread as that second ends.
            if (s_hammer && s_hammer->parent) {
                const auto now = std::chrono::steady_clock::now();
                if (wanted.hammerShots != s_hammerShots) {
                    s_hammerShots = wanted.hammerShots;
                    s_hammerShotAt = now;
                }
                const bool watching = s_hammerShots > 0 && now - s_hammerShotAt < std::chrono::seconds(1);
                if (watching && (!s_hammerWrote || std::memcmp(&s_hammer->local, &s_hammerWritten, sizeof s_hammerWritten) != 0)) {
                    const Xform d = hands::Compose(hands::Inverse(hands::ToXform(s_hammerRest)), hands::ToXform(s_hammer->local));
                    m::Vec3 axis;
                    if (const float turned = AxisOfTurn(d.r, axis); turned <= 120 && turned > s_hammerWidest) {
                        s_hammerWidest = turned;
                        s_hammerWidestAxis = axis;
                    }
                }
                if (!watching && s_hammerWidest > s_hammerPublished) {
                    s_hammerPublished = s_hammerWidest;
                    std::scoped_lock l(g_mutex);
                    g_hammerSeen = { s_hammerWidestAxis, s_hammerWidest, s_serial };
                }
                if (wanted.hammerByHand) {
                    Xform l = hands::ToXform(s_hammerRest);
                    l.r = m::Mul(l.r, AxisTurn(wanted.hammerAxis, wanted.hammerDegrees * (1 - std::clamp(wanted.hammerShare, 0.0f, 1.0f))));
                    hands::FromXform(l, s_hammer->local);
                    s_hammer->UpdateDownwardPass(data, 0);
                    s_hammerWritten = s_hammer->local;
                    s_hammerWrote = s_hammerMoved = true;
                    std::scoped_lock sl(g_spurMutex);   // bHammerThumbStroke: where the thumb goes
                    g_spurKnown = s_hammerSpur.Found();
                    // On the gun's node, from the locals just written: the nodes' worlds are the game's last pose of the gun, not where
                    // NGVR draws it (the thumb's tip was 58 units from a spur placed by them, trx1).
                    g_spurOnGun = hands::Apply(chainOf(s_hammer), s_hammerSpur.at);
                } else {
                    s_hammerWrote = false;
                    if (s_hammerMoved) {
                        s_hammerMoved = false;
                        s_hammer->local = s_hammerRest;
                        s_hammer->UpdateDownwardPass(data, 0);
                    }
                }
            }
            const std::uint8_t allChambers = static_cast<std::uint8_t>((1u << std::clamp(s_chambers, 1, kMaxChambers)) - 1u);
            if (wanted.breech == 0 && wanted.magazine == Shown::kInPlace && (wanted.chambersIn & allChambers) == allChambers && (wanted.chambersSpent & allChambers) == 0 && wanted.ejector == 0) {
                if (s_breechMoved) {
                    s_breechMoved = false;
                    for (auto* list : { &s_openerShapes, &s_loadShapes })
                        for (auto& r : *list) {
                            r.node->local = r.rest;
                            r.node->UpdateDownwardPass(data, 0);
                        }
                }
                return;
            }
            s_breechMoved = true;
            // The shapes are moved, not the opener: the game may put its animated nodes back after this, as it did the Pipe Bolt-Action's
            // round (br5), and it leaves shapes alone. Each turns about the opener's origin, from where the nodes between have it now (the
            // cylinder turns a chamber a shot).
            const Xform turn = TurnOf(wanted.breechAxis, wanted.breech, wanted.breechShift);
            // A learned ejector's shapes are pushed along the crane before it's turned, so a cylinder turned by a shot doesn't change the push.
            Xform push;
            push.t = m::Scale(s_ejectorPush, wanted.ejector);
            const Xform pushedTurn = hands::Compose(turn, push);
            const auto onOpener = [&](RoundShape& r) {
                if (!r.node->parent) return;
                const Xform chain = ChainTo(r.node->parent, s_opener);
                hands::FromXform(hands::Compose(hands::Inverse(chain), hands::Compose(r.ejector ? pushedTurn : turn, hands::Compose(chain, hands::ToXform(r.rest)))), r.node->local);
                r.node->UpdateDownwardPass(data, 0);
            };
            for (auto& r : s_openerShapes) onOpener(r);
            // Each of the load's shapes by its chamber: in the hand (by the load's middle, or by its own chamber's), falling, in place turned
            // with the opener, or hidden.
            Xform heldWhere, fallWhere;
            if (wanted.magazine == Shown::kHeld) heldWhere = HeldLoad(a_leftHand, s_openerOnGun);
            if (wanted.magazine == Shown::kFalling) {
                auto* const player = RE::PlayerCharacter::GetSingleton();
                fallWhere = wanted.falling;   // the world, into first-person space
                if (player) fallWhere.t = m::Sub(fallWhere.t, m::Vec3{ player->data.location.x, player->data.location.y, player->data.location.z });
            }
            const auto at = [&](RoundShape& r, const Xform& a_where, const Xform& a_onIt) {
                if (!r.node->parent) return;
                hands::FromXform(hands::Compose(hands::Inverse(hands::ToXform(r.node->parent->world)), hands::Compose(a_where, a_onIt)), r.node->local);
                r.node->UpdateDownwardPass(data, 0);
            };
            int spentBullets = 0;
            for (auto& r : s_loadShapes) {
                const std::uint8_t bit = static_cast<std::uint8_t>(1u << r.chamber);
                const bool spentBullet = r.bullet && (wanted.chambersSpent & bit);   // the case is empty: its bullet isn't drawn
                spentBullets += spentBullet ? 1 : 0;
                if (wanted.magazine == Shown::kHeld && (wanted.chamberHeld < 0 || wanted.chamberHeld == r.chamber))
                    at(r, heldWhere, wanted.chamberHeld < 0 ? r.chain : r.inChamber);
                else if (wanted.magazine == Shown::kFalling && (wanted.chambersFalling & bit) && !spentBullet)
                    at(r, fallWhere, wanted.fallingFromHand ? r.inChamber : r.chain);
                else if ((wanted.chambersIn & bit) && !spentBullet) onOpener(r);
                else {
                    r.node->local = r.rest;
                    r.node->local.scale = kHiddenScale;
                    r.node->UpdateDownwardPass(data, 0);
                }
            }
            {   // The ejector as drawn, on the opener, as its push passes half way out and as it's back.
                static float s_ejectorWas = 0;
                if (s.reloadLog && ((wanted.ejector >= 0.5f) != (s_ejectorWas >= 0.5f) || (wanted.ejector == 0 && s_ejectorWas > 0)))
                    for (const auto& r : s_openerShapes)
                        if (r.ejector) {
                            const Xform drawn = hands::Compose(hands::Inverse(hands::ToXform(s_opener->world)), hands::ToXform(r.node->world));
                            REX::INFO("reload: the ejector {:.2f} out: '{}' at ({:.2f} {:.2f} {:.2f}) on the opener", wanted.ejector, r.node->name.c_str(), drawn.t.x, drawn.t.y, drawn.t.z);
                            break;
                        }
                s_ejectorWas = wanted.ejector;
            }
            if (s.reloadLog) {
                static auto s_said = std::chrono::steady_clock::now();
                if (const auto now = std::chrono::steady_clock::now(); now - s_said > std::chrono::milliseconds(500) && !s_openerShapes.empty()) {
                    s_said = now;
                    // As the node log has the game's own: the turn's rows, of the first shape turning with the opener, against the opener.
                    const auto& r = s_openerShapes.front();
                    RE::NiTransform t;
                    hands::FromXform(turn, t);
                    const Xform drawn = hands::Compose(hands::Inverse(hands::ToXform(s_opener->world)), hands::ToXform(r.node->world));
                    REX::INFO("reload: the opener drawn turned {:.0f} about ({:.2f} {:.2f} {:.2f}), shifted ({:.2f} {:.2f} {:.2f}): rows ({:.2f} {:.2f} {:.2f}) ({:.2f} {:.2f} {:.2f}) ({:.2f} {:.2f} {:.2f}); '{}' at ({:.2f} {:.2f} {:.2f}) on it; load {}, {} spent bullets hidden",
                        wanted.breech, wanted.breechAxis.x, wanted.breechAxis.y, wanted.breechAxis.z, wanted.breechShift.x, wanted.breechShift.y, wanted.breechShift.z, t.rotate.entry[0].x, t.rotate.entry[0].y, t.rotate.entry[0].z, t.rotate.entry[1].x, t.rotate.entry[1].y, t.rotate.entry[1].z,
                        t.rotate.entry[2].x, t.rotate.entry[2].y, t.rotate.entry[2].z, r.node->name.c_str(), drawn.t.x, drawn.t.y, drawn.t.z, static_cast<int>(wanted.magazine), spentBullets);
                }
            }
            return;
        }
        if (s_single) {
            if (!s_round || !s_bolt || !s_round->parent || !s_bolt->parent || (s_lever && !s_lever->parent)) return;
            Wanted wanted;
            { std::scoped_lock l(g_mutex); wanted = g_wanted; }
            if (wanted.serial != s_serial) wanted = {};
            g_holdingRound = wanted.magazine == Shown::kHeld;   // a round, not a magazine: the adjust mode moves its own hold
            RE::NiUpdateData data;
            const Xform gun = hands::ToXform(a_weaponNode->world);
            // [Reload] bBoltHoldsShot: the game's bolt cycle after a shot throws the cartridge shown at the gate (sBoltFedGateNode) out of the
            // gun and back by moving the gate node: the Pipe Bolt-Action's WPNBoltChargeReady and Sighted take WeaponMagazine 41 units out at
            // 1.27 s and back by their end, 2.7 s. Held, it stays at its rest through the cycle; the hand drawing the bolt back throws the
            // case (EjectCasing). Before the round's shapes are drawn, which are placed through the gate's frame.
            if (s_boltGate && !s_lever && s_boltGate->parent && HoldingShotCycle() && std::memcmp(&s_boltGate->local, &s_boltGateRest, sizeof s_boltGateRest) != 0) {
                s_boltGate->local = s_boltGateRest;
                s_boltGate->UpdateDownwardPass(data, 0);
                if (static int s_said = 0; s.reloadLog && s_said < 20 && ++s_said) REX::INFO("reload: the game's bolt cycle moved '{}': kept at its rest ([Reload] bBoltHoldsShot)", s_boltGate->name.c_str());
            }
            // The round: where the gun's own reload keeps it, in the hand, or falling in the world.
            if (s_ammoModel) s_round->SetAppCulled(wanted.magazine != Shown::kHeld && wanted.magazine != Shown::kFalling);
            // bShowGunRound: the game hides the gate as the gun fires and shows it in its own reload only. A round in by hand shows it.
            if (s_ammoModel && s_gate && wanted.serial) {
                if (!s_insertsKnown) { s_insertsKnown = true; s_insertsSeen = wanted.inserts; }
                else if (wanted.inserts != s_insertsSeen) {
                    s_insertsSeen = wanted.inserts;
                    if (s.reloadShowGunRound && s_gate->GetAppCulled()) {
                        s_gate->SetAppCulled(false);
                        if (s.reloadLog) REX::INFO("reload: the round in; '{}', hidden since the gun fired, shown again (bShowGunRound)", s_gate->name.c_str());
                    }
                }
            }
            // [Reload] bHideEmptyGate: the game shows the gate (the round in the gun) till its own reload, unless the gun's fire hides it as the
            // Fat Man's does. The Kids Rocket Launcher's doesn't: it still had its rocket in after the shot (the user's play test of 4 December).
            // Hidden while the gun's empty; shown again as a round goes in, if hidden here.
            if (s_ammoModel && s_gate && wanted.serial && s.reloadHideEmptyGate) {
                if (wanted.gunEmpty && !s_gate->GetAppCulled()) {
                    s_gate->SetAppCulled(true);
                    s_gateHidden = true;
                    if (s.reloadLog) REX::INFO("reload: the gun's empty: '{}' hidden ([Reload] bHideEmptyGate)", s_gate->name.c_str());
                } else if (!wanted.gunEmpty && s_gateHidden) {
                    s_gateHidden = false;
                    if (s_gate->GetAppCulled()) {
                        s_gate->SetAppCulled(false);
                        if (s.reloadLog) REX::INFO("reload: loaded again: '{}' shown ([Reload] bHideEmptyGate)", s_gate->name.c_str());
                    }
                }
            }
            // bWorkPump: the round in the hand is shown though the game has it hidden: 1.2 to 1.3 s after each shot the China Lake's and
            // Holorifle's graph culls WeaponMagazine for 0.4 s (CullBone, UncullBone), and a round taken then was nothing in the hand (pne1,
            // pnf1, png1). Left shown after: the game's UncullBone comes at the end anyway, whether or not the round goes in.
            if (s_pump && wanted.magazine == Shown::kHeld && s_round->GetAppCulled()) {
                s_round->SetAppCulled(false);
                if (s.reloadLog && !s_pumpShown) REX::INFO("reload: the round in the hand, '{}', hidden since the gun fired: shown ([Reload] bWorkPump)", s_round->name.c_str());
                s_pumpShown = true;
            } else if (wanted.magazine != Shown::kHeld) s_pumpShown = false;
            if (wanted.magazine == Shown::kInPlace || wanted.magazine == Shown::kHidden) {
                if (s_magazineMoved) {
                    s_magazineMoved = false;
                    if (s_roundShapes.empty()) {
                        s_round->local = s_roundRest;
                        s_round->UpdateDownwardPass(data, 0);
                    }
                    for (auto& r : s_roundShapes) {
                        r.node->local = r.rest;
                        r.node->UpdateDownwardPass(data, 0);
                    }
                }
            } else {
                s_magazineMoved = true;
                Xform where;
                if (static bool s_heldWas = false; s.reloadLog && s_ammoModel && (wanted.magazine == Shown::kHeld) != s_heldWas) {
                    s_heldWas = wanted.magazine == Shown::kHeld;
                    std::string hidden;
                    for (auto* n = s_round->parent; n && n != a_weaponNode->parent; n = n->parent) if (n->GetAppCulled()) hidden += std::format(" '{}'", n->name.c_str());
                    if (s_heldWas) REX::INFO("reload: the round held, under '{}'; hidden above it:{}", s_round->parent->name.c_str(), hidden.empty() ? " none" : hidden);
                }
                if (wanted.magazine == Shown::kHeld) where = HeldRound(a_leftHand, s_roundOnGun);
                else {
                    auto* const player = RE::PlayerCharacter::GetSingleton();
                    where = wanted.falling;   // the world, into first-person space
                    if (player) where.t = m::Sub(where.t, m::Vec3{ player->data.location.x, player->data.location.y, player->data.location.z });
                }
                if (s_roundShapes.empty()) {
                    hands::FromXform(hands::Compose(hands::Inverse(hands::ToXform(s_round->parent->world)), where), s_round->local);
                    s_round->UpdateDownwardPass(data, 0);
                    if (static int s_logged = 0; s.reloadLog && s_ammoModel && wanted.magazine == Shown::kHeld && s_logged++ % 90 == 0) {
                        shape::Box box;
                        MeasureMagazine(s_round, s_round, box);
                        const auto& w = s_round->world.translate;
                        const auto& pw = s_round->parent->world.translate;
                        const auto& l = s_round->local.translate;
                        REX::INFO("reload: the held round at ({:.1f} {:.1f} {:.1f}), wanted at ({:.1f} {:.1f} {:.1f}), the left hand at ({:.1f} {:.1f} {:.1f}); its parent '{}' at ({:.1f} {:.1f} {:.1f}) scale {:.2f}, its local ({:.1f} {:.1f} {:.1f}) scale {:.2f}; flags {:x}; box ({:.1f} {:.1f} {:.1f}) to ({:.1f} {:.1f} {:.1f})",
                            w.x, w.y, w.z, where.t.x, where.t.y, where.t.z, a_leftHand.t.x, a_leftHand.t.y, a_leftHand.t.z, s_round->parent->name.c_str(), pw.x, pw.y, pw.z, s_round->parent->world.scale,
                            l.x, l.y, l.z, s_round->local.scale, s_round->flags.flags, box.lo.x, box.lo.y, box.lo.z, box.hi.x, box.hi.y, box.hi.z);
                    }
                }
                for (auto& r : s_roundShapes) {
                    if (!r.node->parent) continue;
                    hands::FromXform(hands::Compose(hands::Inverse(hands::ToXform(r.node->parent->world)), hands::Compose(where, r.chain)), r.node->local);
                    r.node->UpdateDownwardPass(data, 0);
                }
            }
            // sBoltFedWeapons: no lever; the bolt as a bolt action's. A pump gun (bWorkPump) has none either: its bolt, the forend, comes
            // straight back as the lever gun's does.
            if (!s_lever && !s_pump) {
                DrawBolt(wanted, gun, data);
                return;
            }
            // The lever turned down about its origin, the rear going down; the bolt back with it.
            if (s_lever && (wanted.lever > 0 || wanted.byHand)) {
                s_leverMoved = true;
                Xform lever = hands::ToXform(s_leverRest);
                lever.r = m::Mul(lever.r, m::RotX(m::Rad(s.reloadLeverDegrees) * wanted.lever));
                hands::FromXform(lever, s_lever->local);
                s_lever->UpdateDownwardPass(data, 0);
            } else if (s_lever && s_leverMoved) {
                s_leverMoved = false;
                s_lever->local = s_leverRest;
                s_lever->UpdateDownwardPass(data, 0);
            }
            if (wanted.pull <= 0 && !wanted.byHand) {
                if (s_boltMoved) {
                    s_boltMoved = false;
                    s_bolt->local = s_boltRest;
                    s_bolt->UpdateDownwardPass(data, 0);
                }
            } else {
                s_boltMoved = true;
                Xform target = s_boltOnGun;
                target.t.y -= wanted.pull;
                hands::FromXform(hands::Compose(hands::Inverse(hands::ToXform(s_bolt->parent->world)), hands::Compose(gun, target)), s_bolt->local);
                s_bolt->UpdateDownwardPass(data, 0);
            }
            // bLog: a pump gun as drawn, twice a second: its forend's place on the gun against its rest, and the round in the hand and what
            // above it is hidden (the game culls WeaponMagazine as it fires).
            if (s_pump && s.reloadLog) {
                static auto s_at = std::chrono::steady_clock::time_point{};
                if (const auto now = std::chrono::steady_clock::now(); now - s_at >= std::chrono::milliseconds(500)) {
                    s_at = now;
                    const Xform onGun = hands::Compose(hands::Inverse(gun), hands::ToXform(s_bolt->world));
                    std::string hidden;
                    for (RE::NiAVObject* n = s_round; n && n != a_weaponNode->parent; n = n->parent)
                        if (n->GetAppCulled()) hidden += std::format(" '{}'", n->name.c_str());
                    // The round's middle as drawn: its first shape's box, in that shape's frame, carried by the shape's world.
                    RE::NiAVObject* const shown = s_roundShapes.empty() ? s_round : s_roundShapes.front().node;
                    shape::Box box;
                    MeasureMagazine(shown, shown, box);
                    const m::Vec3 middle = hands::Apply(hands::ToXform(shown->world), box.Empty() ? m::Vec3{} : box.Centre());
                    REX::INFO("reload: the pump gun as drawn: its forend {:.2f} units back of its rest (wanted {:.2f}); the round {}; hidden from the round up:{}",
                        s_boltOnGun.t.y - onGun.t.y, wanted.pull,
                        wanted.magazine == Shown::kHeld ? std::format("held, its first shape's middle {:.1f} units from the left hand", m::Length(m::Sub(middle, a_leftHand.t)))
                                                        : std::string("in place"),
                        hidden.empty() ? std::string(" none") : hidden);
                }
            }
            return;
        }
        if (!s_magazine || !s_bolt || !s_magazine->parent || !s_bolt->parent) return;

        Wanted wanted;
        { std::scoped_lock l(g_mutex); wanted = g_wanted; }
        if (wanted.serial != s_serial) wanted = {};
        g_holdingMagazine = wanted.magazine == Shown::kHeld;
        HideGun(s_held.get(), s_magazine, hands::LearningByHand() && hands::LearnGunHidden());
        // [Reload] bHideMagazineCopies: hidden while the magazine's anywhere but in the gun, every frame, as the magazine is.
        if (!s_magazineCopies.empty()) {
            const bool hide = wanted.magazine != Shown::kInPlace;
            if (hide || s_copiesHidden) {
                for (auto& c : s_magazineCopies) {
                    if (!c.node) continue;
                    c.node->local.scale = hide ? kHiddenScale : c.scale;
                    RE::NiUpdateData d;
                    c.node->UpdateDownwardPass(d, 0);
                }
                if (hide != s_copiesHidden && s.reloadLog)
                    REX::INFO("reload: the magazine's {} cop{} {} ([Reload] bHideMagazineCopies)", s_magazineCopies.size(), s_magazineCopies.size() == 1 ? "y" : "ies", hide ? "hidden" : "shown again");
                s_copiesHidden = hide;
            }
        }

        RE::NiUpdateData data;
        const Xform gun = hands::ToXform(a_weaponNode->world);
        if (wanted.magazine == Shown::kInPlace) {
            if (s_magazineMoved) {
                s_magazineMoved = false;
                s_magazine->local = s_magazineRest;
                s_magazine->UpdateDownwardPass(data, 0);
            }
        } else {
            s_magazineMoved = true;
            if (wanted.magazine == Shown::kHidden) {
                s_magazine->local = s_magazineRest;
                s_magazine->local.scale = kHiddenScale;
            } else {
                Xform where;
                if (wanted.magazine == Shown::kHeld) {
                    where = HeldBy(a_leftHand, a_rightHand, gun, s_magazineOnGun);
                    if (hands::LearningByHand() && hands::LearnGunHidden()) {
                        where = LearnByHand(a_leftHand, a_rightHand, s_magazineOnGun, where);   // nothing to pull it back up or push against
                    } else {
                        where = PulledBack(where, gun, s_magazineOnGun, s_ownDown, wanted.pullOffset, WellLength(s_length, s_geometry.get(), s_ownDown));
                        if (s.reloadCollide) {
                            Xform unused;
                            hands::WeaponLine line;
                            hands::WorldWeapon(unused, line);
                            where = AgainstGun(where, gun, s_magazineOnGun, s_ownDown, s_length, line, wanted.well, s_geometry.get()).where;
                        }
                    }
                } else if (wanted.fallingOnGun) {
                    where = hands::Compose(gun, wanted.falling);   // still in the well, going out with the gun as it's drawn
                } else {
                    // The world, into first-person space, where this skeleton lives.
                    auto* const player = RE::PlayerCharacter::GetSingleton();
                    where = wanted.falling;
                    if (player) where.t = m::Sub(where.t, m::Vec3{ player->data.location.x, player->data.location.y, player->data.location.z });
                }
                hands::FromXform(hands::Compose(hands::Inverse(hands::ToXform(s_magazine->parent->world)), hands::Compose(where, hands::Inverse(s_fromNode))), s_magazine->local);
            }
            s_magazine->UpdateDownwardPass(data, 0);
            // bLog: a falling magazine against the gun's parts, drawn, each frame of its first 60: it should be in none once it's out of the
            // well (in it, it's in the well's hole, which the boxes don't have).
            static int s_fallFrames = 0;
            if (wanted.magazine != Shown::kFalling) s_fallFrames = 0;
            else if (s.reloadLog && s_geometry && s_fallFrames < 60) {
                ++s_fallFrames;
                const Xform drawn = hands::Compose(hands::Compose(hands::Inverse(gun), hands::ToXform(s_magazine->world)), s_fromNode);
                const well::Box3 box = well::BoxOf(s_geometry->magazine.lo, s_geometry->magazine.hi, drawn.r, drawn.t, drawn.s);
                int in = 0;
                for (const auto& part : s_geometry->parts) in += well::Overlap(box, part) ? 1 : 0;
                const m::Vec3 down = m::Mul(s_magazineOnGun.r, s_ownDown);
                REX::INFO("reload: falling, frame {}: {:.1f} out along the well's line, {:.1f} off it; in {} of the gun's parts{}", s_fallFrames,
                    m::Dot(m::Sub(drawn.t, s_magazineOnGun.t), down), m::Length(m::Sub(m::Sub(drawn.t, s_magazineOnGun.t), m::Scale(down, m::Dot(m::Sub(drawn.t, s_magazineOnGun.t), down)))),
                    in, wanted.fallingOnGun ? ", in the well" : "");
            }
            if (s.reloadLog && wanted.magazine == Shown::kHeld) {
                // Where it's drawn, read back from its node after the update: against the well's line, as the collision sees it.
                static int s_said = 0;
                if (++s_said % 20 == 0) {
                    const Xform drawn = hands::Compose(hands::Compose(hands::Inverse(gun), hands::ToXform(s_magazine->world)), s_fromNode);
                    const m::Vec3 down = m::Mul(s_magazineOnGun.r, s_ownDown), from = m::Sub(drawn.t, s_magazineOnGun.t);
                    const float up = m::Dot(from, down);
                    // And how many of the gun's parts its box, as drawn, is in.
                    int in = -1;
                    if (s_geometry) {
                        in = 0;
                        const well::Box3 box = well::BoxOf(s_geometry->magazine.lo, s_geometry->magazine.hi, drawn.r, drawn.t, drawn.s);
                        for (const auto& part : s_geometry->parts) in += well::Overlap(box, part) ? 1 : 0;
                    }
                    // And how far it's turned from how it sits seated.
                    const m::Mat3 by = m::Mul(m::Transpose(s_magazineOnGun.r), drawn.r);
                    const float turned = m::Deg(std::acos(std::clamp((by.m[0][0] + by.m[1][1] + by.m[2][2] - 1) * 0.5f, -1.0f, 1.0f)));
                    REX::INFO("reload: drawn: the magazine's top {:.1f} up the well's line and {:.1f} off it, at ({:.1f} {:.1f} {:.1f}) on the gun, turned {:.0f} degrees from seated, in {} of its parts{}", up,
                        m::Length(m::Sub(from, m::Scale(down, up))), drawn.t.x, drawn.t.y, drawn.t.z, turned, in, wanted.well.inWell ? ", in the well" : "");
                }
            }
        }
        DrawBolt(wanted, gun, data);
    }
}
