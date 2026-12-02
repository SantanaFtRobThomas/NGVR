#pragma once
// PlanckLogic.h - what NGVR takes from PLANCK as code: plain formulas with no game or Havok types, so they're tested.
//
// Ported from PLANCK (https://github.com/adamhynek/activeragdoll), Skyrim VR's active ragdoll and physical melee, at commit e5f62cc.
// Copyright (C) Adam Hynek and PLANCK's contributors.
// PLANCK is under the GNU General Public License version 3, and so is this file: GPL-3.0-only, not "or later" like the rest of NGVR.
// Keep NGVR's own code out of it.
//
// What's here, and where it is in PLANCK:
//   YankSpeedChange: src/main.cpp CalculateYankImpulse and ApplyYankImpulse (the decay by yankImpulseDecayExponent for each joint from
//   the part held, up to yankImpulseBoneRadius joints), and yankImpulseHorizontalMultiplier, yankImpulseUpwardsMultiplier and
//   yankImpulseDownwardsMultiplier in include/config.h. PLANCK's impulse is the hand's velocity times the body's mass, so the change of
//   velocity it makes is the hand's velocity, scaled; that's what's returned.
//   IsYank: src/main.cpp GetDesiredGrabbedActorAction, the let-go case: the hand let go faster than yankRequiredHandSpeedRoomspace.
//   BoneDisplacement, IsFootYank: src/main.cpp GetBoneDisplacement (the hand's place on the body against its place on the animated
//   pose) and ShouldRagdollOnGrabOrFootYank (footYankRequiredStressAmount).
//   ThrownDamage: src/main.cpp GetPhysicsDamage, the parts the game's own leaves at nothing: a thing lighter than fPhysicsDamage1Mass
//   does fPhysicsDamage1Damage by its share of that mass, and one slower than fPhysicsDamageSpeedMin gets fPhysicsDamageSpeedBase by
//   its share of that speed. PLANCK uses them for what the player threw (collisionDamageMinMassPlayerInflicted and
//   collisionDamageMinSpeedPlayerInflicted in include/config.h, ApplyPhysicsDamage's floors).
//   StepAggression, AfterAssault: src/main.cpp NPCData::StateUpdate's accumulatedGrabbedTime and moods, without its lines, and the
//   aggression* settings with shoveAggressionImpact and ragdollAggressionImpact in include/config.h.
//   BottomRingRise: src/main.cpp, the player's controller shape rebuilt with its rings pulled in (playerCharControllerRadius), its
//   bottom ring moved to keep the slope up from the bottom point (adjustPlayerCharControllerBottomRingHeightToMaintainSlope,
//   playerCharControllerBottomRingMaxHeightAdjustment 0.25 in include/config.h).
//   SolvePlanarYaw: src/math_utils.cpp SolvePlanarYaw (its struct PlanarFit2D in include/math_utils.h), the fit of the held actor's
//   ragdoll to its animation pose that UpdateGrabbedActorMovementState in src/main.cpp walks it by.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <span>

namespace ngvr::planck
{
    struct Vec { float x = 0, y = 0, z = 0; };

    // The change of velocity a yank gives a body a_joints joints from the part held, from the hand's velocity at the let-go. PLANCK's are
    // 0.45 across, 0.35 up and down, 0.9 a joint, 8 joints at most. Past a_mostJoints, none.
    inline Vec YankSpeedChange(const Vec& a_hand, int a_joints, float a_across, float a_up, float a_down, float a_decay, int a_mostJoints)
    {
        if (a_joints < 0 || a_joints > a_mostJoints) return {};
        const float fade = std::pow(a_decay, static_cast<float>(a_joints));
        return { a_hand.x * a_across * fade, a_hand.y * a_across * fade, a_hand.z * (a_hand.z >= 0 ? a_up : a_down) * fade };
    }

    // A let-go is a yank when the hand was going faster than a_least (PLANCK's 4 metres a second, in the room).
    inline bool IsYank(float a_handSpeed, float a_least) { return a_handSpeed > a_least; }

    // PLANCK's GetBoneDisplacement: the held point a_held less where it would be with its bone where the animation has it. a_inBone is
    // the held point in the bone's own frame; a_at the animated bone's origin and a_axes its three axes.
    inline Vec BoneDisplacement(const Vec& a_held, const Vec& a_inBone, const Vec& a_at, const Vec (&a_axes)[3])
    {
        const Vec on{ a_at.x + a_axes[0].x * a_inBone.x + a_axes[1].x * a_inBone.y + a_axes[2].x * a_inBone.z,
                      a_at.y + a_axes[0].y * a_inBone.x + a_axes[1].y * a_inBone.y + a_axes[2].y * a_inBone.z,
                      a_at.z + a_axes[0].z * a_inBone.x + a_axes[1].z * a_inBone.y + a_axes[2].z * a_inBone.z };
        return { a_held.x - on.x, a_held.y - on.y, a_held.z - on.z };
    }

    // ShouldRagdollOnGrabOrFootYank: a held foot further than a_least from its animated place trips them (PLANCK's
    // footYankRequiredStressAmount, 22).
    inline bool IsFootYank(float a_displacement, float a_least) { return a_displacement > a_least; }

    // The physics damage of a thing of a_kg at a_speed (game units a second). By mass: a_damage1 by its share of a_mass1 under a_mass1,
    // a_heavy from there (the game's own by mass, given). By speed: a_speedBase by its share of a_speedLeast, up to all of it, and
    // a_speedMult a unit a second. At a_mass1 or more and a_speedLeast or faster it's the game's own.
    inline float ThrownDamage(float a_kg, float a_speed, float a_mass1, float a_damage1, float a_heavy, float a_speedBase, float a_speedMult, float a_speedLeast)
    {
        if (!(a_kg > 0) || !(a_speed > 0) || !(a_mass1 > 0) || !(a_speedLeast > 0)) return 0;
        const float byMass = a_kg < a_mass1 ? a_damage1 * a_kg / a_mass1 : a_heavy;
        const float bySpeed = a_speedBase * std::fmin(1.0f, a_speed / a_speedLeast) + a_speedMult * a_speed;
        return byMass * bySpeed;
    }

    // PLANCK's NPCData::StateUpdate without its lines: how put out someone is at being held, shoved or knocked down by the player.
    // Normal, then somewhat miffed past a_low seconds (a bump now and then, not in furniture), very miffed past a_high (bumps in
    // furniture too), and past a_assault the assault alarm; already hostile, nothing. Seconds held add up, a shove adds a_shove and a
    // knock-down a_ragdoll; a_stopDelay seconds after the last, it goes back down a second a second, to a_most at most.
    enum class Mood { kNormal, kSomewhatMiffed, kVeryMiffed, kAssaulted, kHostile };

    struct AggressionSettings
    {
        float low = 0.5f, high = 4.5f, assault = 9, most = 20;   // aggressionRequiredGrabTimeLow, High, Assault, aggressionMaxAccumulatedGrabTime
        float stopDelay = 10;                                    // aggressionStopDelay
        float shove = 2.5f, ragdoll = 10;                        // shoveAggressionImpact, ragdollAggressionImpact
        float bumpCooldown = 2;                                  // aggressionBumpCooldownTime
        float forgiveDistance = 1600;                            // aggressionStopCombatAlarmDistance, game units; 0 never
    };

    struct Aggression
    {
        Mood  mood = Mood::kNormal;
        float accumulated = 0;          // seconds
        float lastInteraction = 0;      // a_now of the last
        float bumpTime = -1e9f;
    };

    struct AggressionInput
    {
        float now = 0, dt = 0;          // seconds
        bool  interacted = false;       // held, where the player can aggress (no menu, not knocked down)
        bool  shoved = false, ragdolled = false;
        bool  exempt = false;           // PLANCK's isSpecial and isCalmed: nothing adds up
        bool  hostile = false;          // to the player
        bool  canBump = false;          // ShouldBumpActor: not in combat, a ghost or a ragdoll
        bool  inFurniture = false;
        float distance = 0;             // from the player, game units
    };

    struct AggressionOutput
    {
        bool bump = false, bumpLeavesFurniture = false;
        bool assault = false;           // send the assault alarm, then AfterAssault
        bool forgive = false;           // stop the player's combat alarm: assaulted, and far enough away now
    };

    inline AggressionOutput StepAggression(Aggression& a_a, const AggressionSettings& a_s, const AggressionInput& a_in)
    {
        AggressionOutput out;
        const bool accumulate = (a_in.interacted || a_in.shoved || a_in.ragdolled) && !a_in.exempt;
        if (accumulate) {
            a_a.accumulated += a_in.ragdolled ? a_s.ragdoll : a_in.shoved ? a_s.shove : a_in.dt;
            a_a.lastInteraction = a_in.now;
        } else if (a_in.now - a_a.lastInteraction >= a_s.stopDelay) {
            a_a.accumulated -= a_in.dt;
        }
        a_a.accumulated = std::fmin(std::fmax(a_a.accumulated, 0.0f), a_s.most);
        const auto tryBump = [&](bool a_leave) {
            if (!a_in.canBump || a_in.now - a_a.bumpTime <= a_s.bumpCooldown) return;
            out.bump = true;
            out.bumpLeavesFurniture = a_leave;
            a_a.bumpTime = a_in.now;
        };
        if (a_a.mood == Mood::kNormal) {
            if (a_in.hostile) a_a.mood = Mood::kHostile;
            else if (a_a.accumulated > a_s.low) a_a.mood = Mood::kSomewhatMiffed;
        }
        if (a_a.mood == Mood::kSomewhatMiffed) {
            if (a_in.hostile) a_a.mood = Mood::kHostile;
            else if (a_a.accumulated <= a_s.low) a_a.mood = Mood::kNormal;
            else if (a_a.accumulated > a_s.high) a_a.mood = Mood::kVeryMiffed;
            else if (accumulate && !a_in.inFurniture) tryBump(false);
        }
        if (a_a.mood == Mood::kVeryMiffed) {
            if (a_in.hostile) a_a.mood = Mood::kHostile;
            else if (a_a.accumulated <= a_s.high) a_a.mood = Mood::kSomewhatMiffed;
            else if (a_a.accumulated > a_s.assault) out.assault = true;
            else if (accumulate) tryBump(true);
        }
        if (a_a.mood == Mood::kHostile && !a_in.hostile) {
            a_a.accumulated = 0;
            a_a.mood = Mood::kNormal;
        }
        if (a_a.mood == Mood::kAssaulted) {
            if (!a_in.hostile) {
                a_a.accumulated = 0;
                a_a.mood = Mood::kNormal;
            } else if (a_s.forgiveDistance > 0 && a_in.distance >= a_s.forgiveDistance) {
                out.forgive = true;
                a_a.accumulated = 0;
                a_a.mood = Mood::kNormal;
            }
        }
        return out;
    }

    // How high the controller's bottom ring sits above its bottom point once the ring's radius goes from a_radiusOld to a_radiusNew:
    // on the old slope from the point to the ring, so it climbs steps as before, but moved by at most a_maxAdjust (PLANCK's 0.25).
    inline float BottomRingRise(float a_riseOld, float a_radiusOld, float a_radiusNew, float a_maxAdjust)
    {
        if (!(a_radiusOld > 0)) return a_riseOld;
        const float riseNew = a_radiusNew * (a_riseOld / a_radiusOld);
        return a_riseOld + std::clamp(riseNew - a_riseOld, -a_maxAdjust, a_maxAdjust);
    }

    // PLANCK's SolvePlanarYaw, something like the Kabsch algorithm in the plane only: the turn about z (radians, counter-clockwise) and
    // the move in x and y that best take a_rest onto a_phys, each pair weighted by a_weights. All three the same size, or nothing's
    // fitted; weights that sum to nothing, nothing either. z is left out of the fit.
    struct PlanarFit
    {
        float yaw = 0;
        Vec   offset{};         // x and y
        Vec   restCentroid{};
        Vec   physCentroid{};
        bool  fitted = false;   // NGVR's: whether there was anything to fit
    };

    inline PlanarFit SolvePlanarYaw(std::span<const Vec> a_rest, std::span<const Vec> a_phys, std::span<const float> a_weights)
    {
        PlanarFit out;
        const std::size_t n = a_rest.size();
        if (n == 0 || a_phys.size() != n || a_weights.size() != n) return out;
        float sum = 0;
        Vec cp{}, cq{};
        for (std::size_t i = 0; i < n; ++i) {
            const float w = a_weights[i];
            sum += w;
            cp = { cp.x + a_rest[i].x * w, cp.y + a_rest[i].y * w, cp.z + a_rest[i].z * w };
            cq = { cq.x + a_phys[i].x * w, cq.y + a_phys[i].y * w, cq.z + a_phys[i].z * w };
        }
        if (sum <= std::numeric_limits<float>::epsilon()) return out;
        cp = { cp.x / sum, cp.y / sum, cp.z / sum };
        cq = { cq.x / sum, cq.y / sum, cq.z / sum };
        double a = 0, b = 0;   // the sums of w (dx dx' + dy dy') and w (dx dy' - dy dx')
        for (std::size_t i = 0; i < n; ++i) {
            const double w = a_weights[i];
            const double dx = a_rest[i].x - cp.x, dy = a_rest[i].y - cp.y;
            const double ex = a_phys[i].x - cq.x, ey = a_phys[i].y - cq.y;
            a += w * (dx * ex + dy * ey);
            b += w * (dx * ey - dy * ex);
        }
        const float theta = static_cast<float>(std::atan2(b, a));
        const float c = std::cos(theta), s = std::sin(theta);
        out.yaw = theta;
        out.offset = { cq.x - (c * cp.x - s * cp.y), cq.y - (s * cp.x + c * cp.y), 0 };
        out.restCentroid = cp;
        out.physCentroid = cq;
        out.fitted = true;
        return out;
    }

    // After the assault alarm StepAggression asked for: hostile to the player now, they've been assaulted. Not, and the next step asks
    // again.
    inline void AfterAssault(Aggression& a_a, bool a_hostileNow)
    {
        if (a_hostileNow) a_a.mood = Mood::kAssaulted;
    }
}
