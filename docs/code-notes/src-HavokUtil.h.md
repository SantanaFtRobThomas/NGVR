# Comments from src/HavokUtil.h

Every comment taken out of `src/HavokUtil.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "MathLogic.h"`:

HavokUtil.h - the few Havok facts Grab, Physics, SoftBody and Melee all use: the scale, the player's world, a body by its index.

**Line 8**, after `constexpr float kPerUnit = 0.0142875f;`: Havok's metres a game unit: 0x142468474, ID 2332645

**Line 10**, before `inline RE::hknpBSWorld* WorldOf(const RE::TESObjectREFR* a_ref, RE::bhkWorld** a_bhk = nullptr)`:

The Havok world of a_ref's cell; its bhkWorld too if asked.

**Line 20**, before `inline RE::hknpBody* BodyAt(RE::hknpWorld* a_world, std::uint32_t a_id)`:

The body at index a_id in the world's array, as bhkNPCollisionObject::Getbhk reads it (+0x20). Not checked to be in use.
