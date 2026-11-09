#pragma once
// RecoilLogic.h - how hard the gun kicks in the hand for each kind of gun and hold ([Hands] bRecoilProfiles). ROCK's recoil profiles
// (GPL-3.0-only) are the idea: a strength for each family of gun, held in one hand or two, with lasers and power armour apart. None of
// its code, and its numbers scale FO4VR's own recoil, not NGVR's kick, so the strengths here are NGVR's: 1 is the kick as it was.
// Pure, tested in RecoilTests.cpp.
#include <algorithm>
#include <array>
#include <string_view>

namespace ngvr::recoil
{
    enum class Family { kDefault, kPistol, kRifle, kShotgun, kHeavy, kLaser, kCount };

    inline const char* Name(Family a_family)
    {
        switch (a_family) {
        case Family::kPistol: return "pistol";
        case Family::kRifle: return "rifle";
        case Family::kShotgun: return "shotgun";
        case Family::kHeavy: return "heavy";
        case Family::kLaser: return "laser";
        default: return "other";
        }
    }

    // What a gun's WeaponType keywords (Fallout4.esm's, by editor ID) say it is, as they're seen one at a time.
    struct Seen
    {
        bool laser = false, heavy = false, shotgun = false, pistol = false, rifle = false;

        void Add(std::string_view a_editorID)
        {
            if (a_editorID == "WeaponTypeLaser" || a_editorID == "WeaponTypeLaserMusket" || a_editorID == "WeaponTypeGatlingLaser") laser = true;
            else if (a_editorID == "WeaponTypeHeavyGun") heavy = true;
            else if (a_editorID == "WeaponTypeShotgun") shotgun = true;
            else if (a_editorID == "WeaponTypePistol") pistol = true;
            // A gun whose own record has no WeaponTypeRifle but is one: Fallout4.esm's assault rifle, Gauss rifle and pipe bolt-action.
            else if (a_editorID == "WeaponTypeRifle" || a_editorID == "WeaponTypeAssaultRifle" || a_editorID == "WeaponTypeGaussRifle" || a_editorID == "WeaponTypeSniper") rifle = true;
        }

        // The most particular wins: a combat shotgun is a rifle and a shotgun, a laser musket a rifle and a laser, a gatling laser
        // heavy and a laser. A laser's beam kicks least whatever carries it, so it comes first.
        Family Of() const
        {
            if (laser) return Family::kLaser;
            if (heavy) return Family::kHeavy;
            if (shotgun) return Family::kShotgun;
            if (pistol) return Family::kPistol;
            if (rifle) return Family::kRifle;
            return Family::kDefault;
        }
    };

    struct Profiles
    {
        std::array<float, static_cast<std::size_t>(Family::kCount)> oneHand{ 1, 1, 1.5f, 1.5f, 1.5f, 1 };
        std::array<float, static_cast<std::size_t>(Family::kCount)> twoHands{ 1, 1, 1, 1, 1, 1 };
        float laser = 0.3f;        // any hold
        float powerArmor = 0.5f;   // any hold, not a laser
    };

    // The kick's scale for a shot: a laser's own, else power armour's, else the family's for the hold.
    inline float ScaleFor(const Profiles& a_p, Family a_family, bool a_twoHands, bool a_powerArmor)
    {
        if (a_family == Family::kLaser) return a_p.laser;
        if (a_powerArmor) return a_p.powerArmor;
        const auto i = static_cast<std::size_t>(a_family);
        return a_twoHands ? a_p.twoHands[i] : a_p.oneHand[i];
    }
}
