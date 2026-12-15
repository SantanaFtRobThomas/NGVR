# Comments from tests/GunPaletteTests.cpp

Every comment taken out of `tests/GunPaletteTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "GunPaletteLogic.h"`:

GunPaletteTests.cpp - [GunPalette]: its buttons as sButtons names them, and its mount on either hand.

**Line 11**, after `{`: The default: two buttons, each an item and a form list the gun needs.

**Line 19**, after `{`: No need: any gun. Spaces round the parts are trimmed, and an empty entry is nothing.

**Line 26**, after `{`: Ones that don't parse are left out and named: no label, no item, two items, a bad need.

**Line 32**, after `{`: At most eight; the ninth is named.

**Line 39**, after `{`: The mount as given on the right hand; mirrored on the left.

**Line 46**, after `{`: [GunPalette] bStickMenu's pick: the stick held over as the menu opens picks nothing till it's back near the middle.

**Line 64**, before `CHECK(IsLaserName("[Rail Left] Lasersight ANPEQ-15"));`:

[GunPalette] bLaserSwitch.

**Line 71**, before `constexpr std::string_view beams = "LaserSightBeam,LaserSightDot, LaserBeam ,LaserDot,LaserSpot";`:

sLaserBeamNodes: Combined Arms NV's AKM_Lasersight.nif has LaserSightBeam (a billboard), LaserSightBeam:0, LaserSightDot:0
and the device, LaserSight:0.

**Line 77**, before `CHECK(IsBeamNode("Beam", "LaserDot,=Beam") && IsBeamNode("beam:0", "LaserDot,=Beam") && !IsBeamNode("BeamEmitter", "=Beam") && !IsBeamNode("Beam", "="`:

"=Beam": WE2's P99 lasers' Beam and Beam:0, not every name with "beam" in it.
