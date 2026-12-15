# Comments from src/Stealth.cpp

Every comment taken out of `src/Stealth.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 8**, before `namespace ngvr::stealth`:

The game's stealth look is PlayerCharacter::SetRefraction (vtable slot 0xE8, TESObjectREFR's in RE/A/Actor.h's listing). In 1.11.240
it's 0x140d5c8f0: the address library's ID 2232942, and independently the slot read from PlayerCharacter's vtable 0x14256c938 (ID
1400465, and the complete object locator before it names .?AVPlayerCharacter@@). It calls 0x142179c90 (ID 2316429) on the first-person
3D and the third-person 3D in turn: on each shape's shader property (BSGeometry +0x138, properties[1]) that sets flag 2, kTempRefraction,
through BSShaderProperty::SetFlag (0x142169460, ID 2316281, CommonLibF4's ID::BSShaderProperty::SetFlag), and on a lighting shader
also flag 13, kRefractionClamp, and the material's refraction power. Turning it off clears the same two flags. Here, after the game's
call turns it on, the two flags come off every shape under the first-person WEAPON node, and again each frame while it stays on, for a
weapon drawn or swapped under it. The arms keep the game's look unless bSolidArms takes it off everything in first person. On the fake
headset the game's look leaves nothing of the arms or the Pip-Boy in either eye (sbs1), where the flat game shows a shimmer.

**Line 22**, after `std::atomic<bool> g_on{ false };`: the game's last SetRefraction on the player turned it on

**Line 28**, before `int ClearUnder(RE::NiAVObject* a_node, int a_depth)`:

Takes the game's refraction off every shape under a_node; how many had it.

**Line 45**, before `int ClearWeapon(RE::PlayerCharacter* a_player)`:

The weapon's shapes, or with bSolidArms everything in first person: arms, hands, the Pip-Boy and the weapon.
