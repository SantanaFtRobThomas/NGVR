# Comments from src/QuestMarkersLogic.h

Every comment taken out of `src/QuestMarkersLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "MarkerShapes.h"`:

QuestMarkersLogic.h - quest markers in the world, as NVVR has them (the user's own QuestMarkersLogic.h, Billboard and GazeDegrees): a
marker hangs in each eye along the line from the head to its target, never further than a set distance however far the target is, the
same angle across at any distance, upright and facing the head. Tested in tests/QuestMarkersTests.cpp.

The game works out where each marker goes, a door on the way included, in its HUD markers' update. NGVR reads those points and draws
these instead of the HUD's flat floating markers.

**Line 20**, before `inline float GazeDegrees(const math::Vec3& a_headPos, const math::Mat3& a_headRot, const math::Vec3& a_point)`:

How far a point in the room is from where the head looks (its -z), in degrees. a_headRot's columns are the head's axes.

**Line 31**, before `constexpr float kPointBelowMiddle = 0.36f;`:

Where the picture's point is, as a share of its height below its middle (Chevron's point is at v 0.86).

**Line 34**, before `inline bool Billboard(const math::Vec3& a_headPos, const math::Vec3& a_target, float a_maxMetres, float a_degrees, ui::PanelPose& a_out,`:

The marker's panel: a_degrees across as the eye sees it, along the line from the head to a_target and at most a_maxMetres from the
head, upright and facing the head, raised so a_pointBelow of its height under its middle (Chevron's point) is on that line. False
for a target on the head.

**Line 45**, before `const math::Vec3 z = math::Scale(to, -1.0f / distance);`:

Facing the head, upright: x level and to the head's right as it looks at it.

**Line 58**, before `inline float Chevron(float a_u, float a_v, float a_stroke = 0.14f, float a_soft = 0.02f)`:

The marker's picture, alpha only, at a_u and a_v from 0 to 1 across and down: a hollow triangle pointing down at the target, as the
HUD's own, its stroke a_stroke of the size, its edges soft over a_soft. 0 outside and in the middle, 1 on the stroke.

**Line 62**, before `constexpr float top = 0.18f, tip = 0.86f, half = 0.40f;`:

The triangle: the top edge across at v 0.18, the sides meeting at the point at (0.5, 0.86).

**Line 64**, before `const float dTop = a_v - top;`:

Signed distances inside each edge (positive inside), each side's normal pointing in.

**Line 77**, before `inline float Diamond(float a_u, float a_v, float a_stroke = 0.14f, float a_soft = 0.02f)`:

[QuestMarkers] bEnemyDiamond's picture, as Chevron: a hollow diamond, its bottom point where Chevron's is (0.5, 0.86) and its top at
Chevron's top edge (v 0.18), as wide as it is tall. FO4VR hangs its own model (world_enemyMarker.nif) for these types.

**Line 89**, before `inline float Shape(const markers::Point* a_points, const int* a_counts, int a_contours, float a_u, float a_v, float a_soft = 0.02f, float a_stroke = 0`:

[QuestMarkers] bUserShapes: a picture from the user's own drawing (MarkerShapes.h, from markers/*.svg), as Chevron: alpha at a_u
and a_v, its edges soft over a_soft. a_points holds each contour's points in turn, a_counts how many each has; filled even-odd, so
a contour inside another is a hole. The distance to the nearest edge, signed by inside or out, makes the soft edge. a_stroke > 0:
only a band that wide inside the edges, a hollow shape's outline (pass the outer contour alone).

**Line 118**, before `inline bool EnemyType(int a_type) { return a_type == 4 || a_type == 6 || a_type == 10; }`:

The game's enemy marker types: 4 enemy, 6 targeted enemy, 10 recon-marked. FO4VR shows its enemy model for these three, its quest
marker for the rest but the door (its marker pool's update, 0x140efd2c0 in 1.2.72: (type - 4) & ~6 is 0 and type isn't 8).

**Line 122**, before `inline std::vector<int> TypesOf(std::string_view a_list)`:

The marker types drawn, from a list such as "1,2,3" (the game's MarkerIconTypes: 1 quest, 2 quest door, 3 the player's own).

**Line 138**, before `inline float FlatMetres(float a_x0, float a_y0, float a_x1, float a_y1, float a_unitsPerMetre)`:

[QuestMarkers] bPlayerMarkerLabel: how far, on the ground (the map gives the marker you set no height: mkr2 had it 7784 units
under the player), in metres. a_unitsPerMetre: the game's units to a metre.

**Line 146**, before `inline std::string DistanceText(float a_metres)`:

The distance as the label shows it, in steps so it changes seldom: whole metres to 100, tens of metres to 1 km, then tenths of
a kilometre.

**Line 158**, before `inline ui::PanelPose LabelUnder(const ui::PanelPose& a_marker, float a_height, float a_aspect, float a_gap = 0.12f, float a_pointBelow = kPointBelowMi`:

The label's panel under a marker's: the same facing, its top a_gap of the marker's height under the marker's point (a_pointBelow
of the marker's height under its middle), a_height high and a_aspect times that wide.
