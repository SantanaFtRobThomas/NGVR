# Comments from src/Reload.h

Every comment taken out of `src/Reload.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

Reload.h - magazines and slides by hand: eject with a button, take a fresh one from over the shoulder, seat it at the gun and rack the slide. See HANDOFF, "Manual reloads".

**Line 11**, before `void InstallHooks();`:

Keeps the game's own reload from starting on a gun taken by hand. Before the game's first frame.

**Line 14**, before `void Update();`:

Each frame, on the game's update thread: the rules, the count and the sounds.

**Line 17**, before `void PoseParts(RE::NiAVObject* a_held, RE::NiAVObject* a_weaponNode, const hands::Xform& a_leftHand, const hands::Xform& a_rightHand);`:

Render thread, once the hands are placed: finds the gun's parts, and moves the magazine and the slide to where Update says they go.
The hands are where Hands has just put them, in first-person space. A bone's own node still follows the animation, which holds a pistol in both hands.

**Line 21**, before `bool OwnsOffHand();`:

The left grip is the reload's: a magazine or the slide is in that hand, or the hand's where the next press would take one. Any thread. The game, the two-handed grip and grabbing leave it alone then.

**Line 23**, after `bool OwnsOffTrigger();`: [Reload] bOffTriggerWorks: the off hand's trigger is on a slide or bolt, so the game doesn't get it

**Line 24**, before `bool OwnsEjectPress(int a_hand, std::uint32_t a_bit, bool a_down);`:

[Reload] bEjectKeepsPress: the control on a_hand's a_bit is sEject's and its press, down now (a_down), ejects: the game doesn't get it.
Decided as it goes down, as Update arms the eject: a gun out with its parts known and nothing to activate. Input's thread.

**Line 28**, before `bool HoldingMagazine();`:

A magazine is in the left hand, as the render thread last drew it: the hand closes round it. Any thread.

**Line 31**, before `bool HoldingRound();`:

[Reload] bSingleRounds: a round is in the left hand, as the render thread last drew it. Any thread.

**Line 34**, before `float LeverStroke();`:

[Reload] bWorkLever: how far the lever's worked by the wrist, 0 to 1; with bHandOnLever the gun hand is drawn that far from the
grip toward where its controller is. 0 otherwise. Any thread.

**Line 38**, before `bool BoltHeld(hands::Xform& a_boltInGun);`:

[Reload] bWorkBolt: the bolt's in the left hand; a_boltInGun is where it's drawn this frame, turned and back, in the gun's frame.
Any thread.

**Line 42**, before `bool WithholdsTrigger();`:

[Reload] bWorkLever: the gun's lever is still to be worked after a shot, so the trigger mustn't reach the game. Any thread.

**Line 45**, before `bool HandWorksAction();`:

The gun in the hands has its action worked by hand after every shot: a bolt action under bWorkBolt, a pump gun under bWorkPump. Any thread.

**Line 47**, before `bool HammerGunInHand();`:

[Reload] bHammers: the gun in the hands is a single-action revolver on sHammerWeapons whose hammer is cocked by hand. Any thread.

**Line 50**, before `bool HoldsGraphEvent(std::string_view a_tag, std::string_view a_payload);`:

[Reload] bBoltHoldsShot: the player's animation graph event is one of the game's own bolt cycle after a shot, on a gun whose bolt
the hand works (its bolt sounds by sBoltHeldSounds, its EjectShellCasing), so it isn't passed on: the hand's working of the bolt
has them. Marks the shot at its weaponFire and the cycle's end at its reloadEnd. The thread the graph's events come on.

**Line 55**, before `bool HammerThumbable();`:

[Reload] bHammerFlick: a listed gun's hammer is down, with a round to fire, and the gun hand's thumb can cock it: its grip and a flick
back of its stick are the hammer's then, not the game's. Lapses if Update hasn't said so lately. Any thread.

**Line 58**, before `bool HammerDownByHand();`:

[Reload] bHammers: a listed gun's hammer is down, to be cocked by hand. Lapses if Update hasn't said so lately. Any thread.

**Line 60**, before `bool HammerFireThumbHeld();`:

[Reload] fHammerThumbStillSeconds: with bHammerThumbStill, a listed gun fired (its graph's WeaponFire) less than that long ago. Any thread.

**Line 62**, before `float SinceHammerGunFired();`:

Seconds since a listed gun in the hand fired, by its graph's WeaponFire; very many if none has. Recorded while the player's graph
events are hooked (bHammerThumbStill with fHammerThumbStillSeconds, or [Reload] bLog). Any thread.

**Line 65**, before `float SinceHammerFell();`:

[Reload] bHammerHoldStill: seconds since a shot last let a listed gun's hammer fall; very many if none has. Any thread.

**Line 67**, before `void ThumbHammerAsked();`:

[Reload] bHammerFlick: the gun hand's thumb flicked the hammer back; the next Update cocks it. Any thread.

**Line 69**, before `bool ThumbStrokeNow(float& a_thumb, math::Vec3& a_spurOnGun);`:

[Reload] bHammerThumbStroke: during a flick's stroke, how far the gun hand's thumb is turned to the hammer's spur (0 to 1) and where the
spur is on the gun's node (the frame of hands' drawn gun), as last drawn. False with none, or no spur known. Any thread.

**Line 73**, before `void ForgetKept(std::uint32_t a_form);`:

A new copy of a_form was made (the weapon test's build): what an earlier copy of it held, kept as it was put away, isn't this one's,
so it comes as the game loads it. The next Update forgets it. Any thread.

**Line 77**, before `int QueueGunMod(std::uint32_t a_gun, std::uint32_t a_mod, bool a_attach, std::string& a_said);`:

NGVR's API, QueueGunMod: a_mod (a weapon mod's form id) to be attached to (a_attach) or taken off the gun of form a_gun, as its
load allows ([Reload] bQueuedModsWait): at once for a gun the game reloads itself, once it's empty for one loaded a round at a
time, once its magazine's out of it and in neither hand for a magazine gun; what the gun held is put back as the change's
re-equip brings it back. One per kind of gun, a later call replacing it; a_mod 0 takes it back. a_said says when it'll be made.
Returns 1 queued (or taken back), 0 not. Any thread; the change itself is made from F4SE's task queue.

**Line 83**, before `std::uint32_t QueuedGunMod(std::uint32_t a_gun);`:

The mod queued for the gun of form a_gun, or 0. Any thread.

**Line 86**, before `void OnLoadStarting();`:

Nothing is held across a load, and what guns held is the save's to say.

**Line 90**, before `std::string GunGraphState();`:

[Debug] bLogGraphEvents: the equipped gun's own animation graph (the first-person weapon slot's): its iWeaponCharge, fPercent and
fTarget, as the Laser Musket's effect graph keeps them, and its model's controller sequences playing and its lights' dimmers. Empty
with no gun graph. Game thread only.
