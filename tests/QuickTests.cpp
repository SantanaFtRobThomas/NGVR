// QuickTests.cpp - the quick menu's wheel (QuickLogic.h).
#include "QuickLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace ngvr::quick;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

int main()
{
    {   // Eight slots, as PALM's: 0 at twelve o'clock, clockwise with y down, 2 at three o'clock.
        CHECK(HitSector(0, -0.4f, 0.31f, 0.49f, 8) == 0);
        CHECK(HitSector(0.4f, 0, 0.31f, 0.49f, 8) == 2);
        CHECK(HitSector(0, 0.4f, 0.31f, 0.49f, 8) == 4);
        CHECK(HitSector(-0.4f, 0, 0.31f, 0.49f, 8) == 6);
        CHECK(HitSector(0.28f, -0.28f, 0.31f, 0.49f, 8) == 1);
        CHECK(HitSector(0, -0.2f, 0.31f, 0.49f, 8) == -1);    // inside the ring
        CHECK(HitSector(0, -0.6f, 0.31f, 0.49f, 8) == -1);    // outside it
        // On the edge between 0 and 1 (22.5 degrees clockwise of twelve): neither.
        const float edge = ngvr::math::Rad(22.5f);
        CHECK(HitSector(0.4f * std::sin(edge), -0.4f * std::cos(edge), 0.31f, 0.49f, 8) == -1);
        // Three sections: 0 at twelve, 1 at four o'clock, 2 at eight.
        CHECK(HitSector(0, -0.2f, 0.14f, 0.29f, 3) == 0);
        CHECK(HitSector(0.17f, 0.1f, 0.14f, 0.29f, 3) == 1);
        CHECK(HitSector(-0.17f, 0.1f, 0.14f, 0.29f, 3) == 2);
        CHECK(HitSector(0, -0.2f, 0.14f, 0.29f, 0) == -1);
        CHECK(HitSector(0, -0.2f, 0.14f, 0.29f, 1) == 0);    // one section has the whole ring
    }
    {   // A sector's middle is where its hit is.
        for (int n = 1; n <= 9; ++n)
            for (int i = 0; i < n; ++i) {
                const auto m = SectorMiddle(i, n, 0.4f);
                CHECK(HitSector(m.x, m.y, 0.31f, 0.49f, n) == i);
            }
    }
    {   // The whole wheel.
        CHECK(HitWheel(0.05f, 0.05f, 6).cancel);
        const Hit s = HitWheel(0, -0.2f, 6);
        CHECK(!s.cancel && s.section == 0 && s.slot == -1);
        const Hit i = HitWheel(0.4f, 0, 6);
        CHECK(!i.cancel && i.section == -1 && i.slot == 2);
        const Hit none = HitWheel(0, -0.30f, 6);   // between the rings
        CHECK(!none.cancel && none.section == -1 && none.slot == -1);
    }
    {   // The favourites round the wheel: every quick key once, the cross's arms in their quarters.
        bool seen[kFavourites]{};
        for (const int i : kFavouriteAt) { CHECK(i >= 0 && i < kFavourites); CHECK(!seen[i]); seen[i] = true; }
        for (int i = 0; i < kFavourites; ++i) CHECK(kFavouriteAt[FavouriteSector(i)] == i);
        CHECK(FavouriteName(8) == "Up 1" && FavouriteName(6) == "Up 3" && FavouriteName(0) == "Left 3" && FavouriteName(3) == "Right 1" && FavouriteName(11) == "Down 3");
        CHECK(FavouriteName(kFavouriteAt[0]) == "Up 2");     // twelve o'clock
        CHECK(FavouriteName(kFavouriteAt[3]) == "Right 2");  // three o'clock
        CHECK(FavouriteName(kFavouriteAt[6]) == "Down 2");   // six o'clock
        CHECK(FavouriteName(kFavouriteAt[9]) == "Left 2");   // nine o'clock
        CHECK(FavouriteName(12).empty() && FavouriteSector(12) == -1);
        // a point at three o'clock on the items' ring is sector 3 of twelve
        CHECK(HitSector(0.4f, 0, kItemsInner, kItemsOuter, kFavourites) == 3);
    }
    {   // Pages: eight fit; nine take two pages of seven and "More".
        CHECK(PageCount(0) == 1 && PageCount(8) == 1 && PageCount(9) == 2 && PageCount(14) == 2 && PageCount(15) == 3);
        Page p = PageOf(5, 0);
        CHECK(p.first == 0 && p.count == 5 && !p.more);
        p = PageOf(8, 3);
        CHECK(p.first == 0 && p.count == 8 && !p.more);
        p = PageOf(9, 0);
        CHECK(p.first == 0 && p.count == 7 && p.more);
        p = PageOf(9, 1);
        CHECK(p.first == 7 && p.count == 2 && p.more);
        p = PageOf(9, 2);   // wraps
        CHECK(p.first == 0 && p.count == 7);
        p = PageOf(9, -1);
        CHECK(p.first == 7);
        CHECK(PageOf(0, 0).count == 0 && PageOf(4, 0, 0).count == 0);
    }
    {   // [Quick] sSections.
        const std::string_view known[]{ "Weapons", "Grenades", "Aid", "Food", "Armor", "Ammo", "Workshop" };
        auto s = SectionsOf("weapons, Aid,ammo , nope,Aid,WORKSHOP", known);
        CHECK(s.size() == 4 && s[0] == "Weapons" && s[1] == "Aid" && s[2] == "Ammo" && s[3] == "Workshop");
        CHECK(SectionsOf("", known).empty() && SectionsOf(" , ,", known).empty());
    }
    {   // Forms as plugin|id.
        const auto f = FormKeysOf("Loads.esm|A5A, Fallout4.esm|0x00023736 ,bad,|12,x.esp|,y.esp|G1,Loads.esm | a60");
        CHECK(f.size() == 3);
        CHECK(f[0].plugin == "Loads.esm" && f[0].id == 0xA5A);
        CHECK(f[1].plugin == "Fallout4.esm" && f[1].id == 0x23736);
        CHECK(f[2].plugin == "Loads.esm" && f[2].id == 0xA60);
        CHECK(FormKeysOf("").empty());
    }
    std::puts("quick tests passed");
    return 0;
}
