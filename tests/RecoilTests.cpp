// RecoilTests.cpp - which family a gun's keywords make it, and the kick's scale for each family, hold and power armour.
#include "RecoilLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    bool Near(float a, float b) { return std::fabs(a - b) < 1e-5f; }
    ngvr::recoil::Family Of(std::initializer_list<std::string_view> a_names)
    {
        ngvr::recoil::Seen seen;
        for (auto n : a_names) seen.Add(n);
        return seen.Of();
    }
}

int main()
{
    using namespace ngvr::recoil;
    // Fallout4.esm's guns as their keywords have them, in any order.
    CHECK(Of({ "WeaponTypePistol", "WeaponTypeBallistic" }) == Family::kPistol);   // 10mm
    CHECK(Of({ "WeaponTypeRifle" }) == Family::kRifle);                             // hunting rifle
    CHECK(Of({ "WeaponTypeBallistic", "WeaponTypeAssaultRifle" }) == Family::kRifle);  // assault rifle: no WeaponTypeRifle of its own
    CHECK(Of({ "WeaponTypeBallistic", "WeaponTypeGaussRifle" }) == Family::kRifle);
    CHECK(Of({ "WeaponTypeBallistic", "WeaponTypeSniper" }) == Family::kRifle);        // pipe bolt-action
    CHECK(Of({ "WeaponTypePistol", "WeaponTypeSniper" }) == Family::kPistol);          // a pistol grip on it
    CHECK(Of({ "WeaponTypeBallistic" }) == Family::kDefault);                          // a pipe gun before its mods say
    CHECK(Of({ "WeaponTypeShotgun", "WeaponTypeRifle" }) == Family::kShotgun);      // combat shotgun
    CHECK(Of({ "WeaponTypeRifle", "WeaponTypeShotgun" }) == Family::kShotgun);
    CHECK(Of({ "WeaponTypeRifle", "WeaponTypeLaserMusket" }) == Family::kLaser);    // laser musket
    CHECK(Of({ "WeaponTypeHeavyGun", "WeaponTypeGatlingLaser" }) == Family::kLaser);
    CHECK(Of({ "WeaponTypeHeavyGun", "WeaponTypeMinigun" }) == Family::kHeavy);
    CHECK(Of({ "WeaponTypePistol", "WeaponTypeLaser" }) == Family::kLaser);         // laser pistol
    CHECK(Of({ "WeaponTypeMelee1H" }) == Family::kDefault);
    CHECK(Of({}) == Family::kDefault);
    CHECK(Of({ "weapontypepistol" }) == Family::kDefault);   // editor IDs as the game spells them

    // The defaults: two hands as the kick was, one hand harder on long guns, lasers and power armour softer.
    const Profiles p;
    for (auto f : { Family::kDefault, Family::kPistol, Family::kRifle, Family::kShotgun, Family::kHeavy }) CHECK(Near(ScaleFor(p, f, true, false), 1));
    CHECK(Near(ScaleFor(p, Family::kPistol, false, false), 1));
    CHECK(Near(ScaleFor(p, Family::kRifle, false, false), 1.5f));
    CHECK(Near(ScaleFor(p, Family::kHeavy, false, false), 1.5f));
    // A laser's own in any hold, in power armour or not; power armour's own for the rest, in any hold.
    CHECK(Near(ScaleFor(p, Family::kLaser, false, false), 0.3f) && Near(ScaleFor(p, Family::kLaser, true, true), 0.3f));
    CHECK(Near(ScaleFor(p, Family::kRifle, false, true), 0.5f) && Near(ScaleFor(p, Family::kShotgun, true, true), 0.5f));
    // Each strength is its own: changing one leaves the others.
    Profiles q;
    q.oneHand[static_cast<std::size_t>(Family::kShotgun)] = 3;
    CHECK(Near(ScaleFor(q, Family::kShotgun, false, false), 3) && Near(ScaleFor(q, Family::kRifle, false, false), 1.5f) && Near(ScaleFor(q, Family::kShotgun, true, false), 1));
    CHECK(std::string_view(Name(Family::kShotgun)) == "shotgun" && std::string_view(Name(Family::kDefault)) == "other");
    std::printf("RecoilTests passed\n");
    return 0;
}
