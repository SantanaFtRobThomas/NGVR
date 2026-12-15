# Comments from src/Throw.h

Every comment taken out of `src/Throw.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 3**, before `#include "MathLogic.h"`:

[Throw]: a throwable by hand, as the user designed it (2026-11-13). The on-hand reaches behind the back and holds grab: the equipped
grenade or mine comes into it. The off-hand takes the pin and pulls it, which lights the fuse; letting go of grab throws it with the
hand's swing, the fuse shortened by the time it cooked. Let go before the pin is out, it goes back. The throw is the game's own fire of
the throwable, from the hand along the swing. ThrowLogic.h has the steps.

**Line 20**, before `void Update();`:

Main thread, from the camera's update, before Grab's: the steps for this frame.

**Line 22**, before `void OnLoadStarting();`:

A game's about to load: a throwable in the hand put back while the old skeleton it hangs on is still there.

**Line 25**, before `bool OwnsGrip(int a_side);`:

A grip or trigger this takes from everything else: the on-hand's while a throwable is in it, or while it's behind the back
ready to take one (so the press isn't the game's bash first); the off-hand's while it can take the pin. Any thread.

**Line 29**, before `bool Claims(int a_side);`:

[Throw] bBeforeHolsters: this hand is at sBack with a throwable to take, so a grip there is the throw's, not [Holsters]'. Any
thread; as of the last update.

**Line 32**, before `bool FingerBox(int a_side, hands::Xform& a_box, math::Vec3& a_min, math::Vec3& a_max);`:

[Throw] bFingersClose: the throwable in this hand, as a box on the hand's frame (as grab::FingerBox gives one), for the fingers to
close on. Main thread. False with none in this hand.

**Line 35**, before `bool SavedFingers(int a_side, std::array<float, 15>& a_out);`:

[Throw] bSavedFingers: the curls the throwable in this hand has as its sThrowFingers, thumb to little, root to tip. Any thread. False
with none in this hand or none saved for it.

**Line 38**, before `bool SavedThumb(int a_side, float (&a_degrees)[3]);`:

And its sThrowThumb: the thumb root's turn after its curl, pitch, yaw, roll degrees for this hand (the saved left's, mirrored for the
right). Any thread. False with no saved fingers or no thumb turn for the throwable in this hand.

**Line 41**, before `bool Active();`:

A throwable in the hand: the reload and the two-handed hold leave the hands alone. Any thread.

**Line 43**, before `bool JustThrown(const RE::TESObjectREFR* a_ref);`:

This left the hand less than half a second ago: [Grab] doesn't point at it or light it as it goes. Any thread.

**Line 46**, before `bool TakeLaunch(RE::ProjectileLaunchData* a_data);`:

From the fire's launch preparation (Hands.cpp), on the main thread: true if this launch is a throw by hand, whose origin and angles
it has just set; the gun's aiming leaves it alone then.

**Line 51**, before `void Install();`:

Once, at the start: the hook after the fire's launch, where the throw's projectile gets its speed and its cooked fuse.
