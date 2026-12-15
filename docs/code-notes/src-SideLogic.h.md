# Comments from src/SideLogic.h

Every comment taken out of `src/SideLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "HandLogic.h"`:

SideLogic.h - [Hands] bLeftHanded: the gun in the left hand. A frame's hands stay as the headset has them, 0 left and 1 right; what
the code means by the gun's hand, 1 right-handed, is Physical(1). Each control, and each setting that names a hand, has its own switch
for whether it changes hands with the gun ([Input] bRightTriggerSwaps and the rest): OnHand(). Things put on one hand go on the other
mirrored. No game types; tested in tests/SideTests.cpp.

**Line 10**, before `inline int Physical(int a_role, bool a_leftHanded) { return a_leftHanded ? 1 - a_role : a_role; }`:

The controller, and the arm's bones, for a hand by its job: 1 right, 0 left.

**Line 13**, before `inline int OnHand(int a_hand, bool a_swaps, bool a_leftHanded) { return a_swaps && a_leftHanded ? 1 - a_hand : a_hand; }`:

The hand a control, or a setting that names one, is on: as given right-handed, the other left-handed if its switch says it swaps.

**Line 16**, before `inline constexpr int kControlHand[12]{ 1, 0, 1, 0, 1, 1, 0, 0, 1, 0, 1, 0 };`:

The twelve VR controls in the order of Settings::map ([Input] sRightTrigger to sLeftMenu), by the hand each is on right-handed.

**Line 18**, before `inline constexpr int kControlTwin[12]{ 1, 0, 3, 2, 6, 7, 4, 5, 9, 8, 11, 10 };`:

The other hand's control of the same kind: right trigger and left trigger, right A and left A.

**Line 21**, before `inline Xform MirrorHandOnGun(const Xform& a_handInGun)`:

A hand bone's place on a gun's frame for the other hand: mirrored across the gun's own right, and the bone's z reversed as well, as the
left arm's bones run against the right's (the skeleton's collarbones show it). Its own inverse.

**Line 32**, before `inline Grip MirrorGrip(Grip a_g)`:

A grip, or a hold, for the other controller: across the controller's right, which reverses the move to the right and the turns about
its up and its back. A turn about the right stays.

**Line 42**, before `struct Mount3`:

A panel's place on a controller, for the other controller, the same way.
