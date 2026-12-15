# Comments from src/QuickLogic.h

Every comment taken out of `src/QuickLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 19**, before `constexpr float kCancel = 0.12f, kSectionsInner = 0.14f, kSectionsOuter = 0.29f, kItemsInner = 0.31f, kItemsOuter = 0.49f;`:

The wheel's rings as fractions of the picture's side: Cancel within kCancel of the middle; the sections from kSectionsInner to
kSectionsOuter; the items from kItemsInner to kItemsOuter.

**Line 25**, before `inline int HitSector(float a_x, float a_y, float a_inner, float a_outer, int a_count, float a_gap = kGap)`:

Which of a_count equal sectors of a ring the point (a_x, a_y) from the wheel's middle is on, with y down as on the picture:
sector 0 is centred at twelve o'clock and they go clockwise. -1 off the ring, or within a_gap of a sector's edge.

**Line 43**, before `inline math::Vec3 SectorMiddle(int a_index, int a_count, float a_radius)`:

The middle of sector a_index of a_count at a_radius, from the wheel's middle, y down: where its label goes.

**Line 51**, before `struct Hit`:

What the point is on: Cancel, a section, an item slot, or nothing. Fractions of the picture's side from its middle.

**Line 66**, before `struct Page`:

a_total items on a wheel of a_slots: all of them if they fit; else a_slots - 1 a page and the last slot is "More", which turns
to the next page, the last wrapping to the first.

**Line 91**, before `struct FormKey`:

A form named as plugin|id ("Loads.esm|A5A"), as NGVR-Weapons.ini names guns: the plugin and the id within it, hex.

**Line 97**, before `inline std::vector<FormKey> FormKeysOf(std::string_view a_list)`:

The forms of a comma-separated list of them; ones that don't parse are left out.

**Line 127**, before `constexpr int kFavourites = 12;`:

The Favourites section: the game's twelve quick keys round the wheel, a sector each, where the flat game's cross has them. The
up arm at eleven, twelve and one o'clock, the right at two to four, the down at five to seven, the left at eight to ten, each arm's
first nearest the one before it going clockwise. kFavouriteAt[sector] is the quick key's index (the game's FAVORITE_SLOT: left 3, 2,
1, right 1, 2, 3, up 3, 2, 1, down 1, 2, 3); sector 0 is centred at twelve o'clock, as HitSector has them.

**Line 138**, before `inline std::string FavouriteName(int a_index)`:

A quick key's name, as the cross's arms read: "Up 1" for index 8.

**Line 148**, before `inline std::vector<std::string> SectionsOf(std::string_view a_list, std::span<const std::string_view> a_known)`:

[Quick] sSections: the sections named, in the order given, each once, as a_known spells them; names it doesn't know are left out.
