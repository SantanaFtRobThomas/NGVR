# Comments from src/QuestMarkers.cpp

Every comment taken out of `src/QuestMarkers.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "QuestMarkers.h"`:

QuestMarkers.cpp - see QuestMarkers.h.

Where the game puts its floating markers: the HUD markers' update (Address Library 2220476, 0x1409c82c0 in 1.11.240) walks the
markers it would float and hands each to 0x1409cc840 (2220506) at +0x51a, which projects the marker's point to the movie and says
whether it's on show (quest and quest-door markers only within a set distance). Its argument is a HUDMarkerData: the point at +0x04,
the distance squared at +0x1c, the icon type at +0x24, as in CommonLibF4's HUDMarkerData.h and as 0x1409cc840 reads them
(re/text.asm: [rcx+0x24], sqrtss [rcx+0x1c], then rcx+0x4 to WorldPtToScreenPt3). The hook keeps each marker's point; returning false
for a marker NGVR draws leaves the HUD's flat one out.

**Line 45**, before `enum Kind { kChevron, kDiamond, kPlayerChevron, kFilledShape, kHollowShape, kKinds };`:

The chevron, bEnemyDiamond's diamond, and the marker you set on the map's chevron with its own stroke
([QuestMarkers] fPlayerMarkerStroke).
[QuestMarkers] bUserShapes: the user's own drawings (MarkerShapes.h) for the quest markers and the one you set on the map.

**Line 51**, before `Label               g_label;`:

The label shown (Choose's, on the render thread), [QuestMarkers] bPlayerMarkerLabel's for the marker you set (Update's), and
bQuestLabels' names of the quest markers' targets (Update's), by marker key.

**Line 63**, after `std::unordered_map<std::uint64_t, std::uint32_t> g_targets;`: a HUD marker's key, its target's handle (none for no target)

**Line 80**, before `const std::uint64_t place = handle ? 0 : (static_cast<std::uint64_t>(std::lround(a_marker->markerLocation.x / 10)) & 0xFFFFF) << 20 |`:

No target (the player's own marker): its place, to the 10 units, keys it.

**Line 101**, before `ID3D11Texture2D* Picture(ID3D11DeviceContext* a_ctx, Kind a_kind)`:

The marker's picture with its mips, each level drawn from Chevron (kDiamond: Diamond) at its own size, so it stays clean small.
White: the colour comes as a tint. kPlayerChevron's stroke is [QuestMarkers] fPlayerMarkerStroke, as first drawn.

**Line 122**, before `: a_kind == kHollowShape ? Shape(markers::kHollowMarkerPoints.data(), markers::kHollowMarkerContours.data(), 1, u, v, soft, GetSettings().questMarkerP`:

The hollow drawing's own outline, 1 unit in 36, is under a pixel at 2 degrees (mku1): its outer
edge with a band fPlayerMarkerStroke wide inside it, as the chevron's.

**Line 148**, before `void NameTargets(const Settings& a_s)`:

[QuestMarkers] bQuestLabels, on the game's side: the names of the targets of the markers of sQuestLabelTypes the HUD hands over
(a quest's target: Codsworth at Sanctuary's start, hnm1), each looked up once, as the reference's display name. A target
without one (an X marker) has none and no label.

**Line 195**, before `void Choose(const Settings& a_s, const math::Vec3& a_headPos, const math::Mat3& a_headRot, const std::vector<Marker>& a_markers)`:

Render thread, once a frame: which label shows. The named quest marker nearest the view's middle, within fQuestLabelDegrees;
else the marker you set on the map's, while it has one.

**Line 264**, before `std::string PlaceName(const RE::TESWorldSpace* a_world, const RE::NiPoint3& a_at, float a_metres, const RE::TESObjectREFR* a_skip, std::string& a_near`:

The HUD's update hands over type 1 and 2 only: the marker you set on the map never comes (run mkr1), as it floats only on the
compass. Its reference is the player's (CommonLibF4's PlayerCharacter::playerMapMarker, +0xBC4), the handle the Pip-Boy's map
reads for HasSetPlayerMarker (0x140ad8674 compares [player+0xBC4] with the invalid handle) and the compass's update 2225553
resolves. Kept as the HUD's own type 3 would be, keyed by its handle, while its cell's worldspace is the player's; from an interior
the way out to it (the TeleportPath at +0xBC8) isn't followed yet. Its height is the map's, 0 (mkr2: 7784 under the player in
Sanctuary, so it floated 18 degrees down), so it's drawn level at the camera's height, a bearing as the compass has it.
[QuestMarkers] bPlayerMarkerPlace: the place a marker at a_at in a_world is at, as the map names places: the nearest map marker the
map shows (visible, not hidden), on the ground (the marker's height is the map's 0), within fPlayerMarkerPlaceMetres; its name
the map's. Map markers are persistent, in the worldspace's persistent cell, so every one is there wherever the player is. Not
the locations' own world markers: most aren't persistent, and only those near the player were loaded (mkp6: 2 of 238 in the
Commonwealth). Not a_skip, the player's own marker. Empty for none. a_nearest says the nearest at any distance, for the log.
FO4VR names it no better: its exe only registers sPlayerSetMarkerName ("Custom Destination", 0x1437573e8 in 1.2.72) and never
reads it by its address.

**Line 282**, before `int refs = 0, markers = 0, shown = 0;`:

How many get past each test, and the three nearest, for the log.

**Line 317**, before `float fake[2]{ 0, 0 };`:

[Debug] sFakePlayerMarker: with none set on the map, one taken to be at that point, where the player is.

**Line 340**, before `static std::string s_place;`:

The place again when the marker moves too: the game moves its one marker ref about, so the handle may stay the same.

**Line 360**, before `if (s.questMarkerPlayerLabel && !(s.questMarkerPlayerPlaceOnly && s_place.empty())) {`:

[QuestMarkers] bPlayerMarkerLabel: the name, and how far on the ground (the marker has no height), in steps. With
bPlayerMarkerPlaceOnly, none unless it's on a named place.

**Line 411**, before `const float shown = math::Length(math::Sub(marker.centre, PosOf(a_frame.head)));`:

The name's line fLabelDegrees high as the eye sees it, at the marker's distance.

**Line 449**, before `const bool own = marker.type == 3 && (marker.key & 0xFF) == 3 && (marker.key >> 8) != 0;`:

The marker you set on the map (Update's, keyed by its handle) has its own stroke: hollow, as the game's own custom marker.

**Line 451**, after `const bool shapes = s.questMarkerUserShapes;`: [QuestMarkers] bUserShapes
