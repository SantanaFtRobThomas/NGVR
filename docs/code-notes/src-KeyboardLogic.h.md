# Comments from src/KeyboardLogic.h

The comments taken out of `src/KeyboardLogic.h` in the cleanup of 15 December 2026, word for word as they stood at 4ba07ca, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "Headset.h"`:

KeyboardLogic.h - [Input] bKeyboard's pure parts: the controllers held from the game while the keyboard is up, and [Debug]
sFakeKeyboard's answer. Keyboard.cpp has the hook and the runtime; tests/KeyboardTests.cpp these.

**Line 14**, before `struct Pad`:

One controller as the hold sees it: Headset.h's VrButton bits, its analog trigger and grip, and its stick.

**Line 21**, before `struct Hold`:

While the keyboard is up the game gets nothing from either controller: the trigger that types on SteamVR's keyboard would
also click the bench, and B would leave it. Once the keyboard is gone, each control still held from then (the trigger that
pressed Done) stays held back till it's let go, so it doesn't reach the game as a fresh press; a stick, till it's back near the
middle.

**Line 61**, before `struct FakeAnswer`:

[Debug] sFakeKeyboard: "seconds:text" answers Done with text that long after the keyboard came up; "seconds" alone closes it
without. Empty or unreadable: no fake keyboard.

**Line 85**, before `inline bool KeyboardPlace(const float a_head[3][4], float a_distance, float a_drop, float a_out[3][4])`:

[Input] fKeyboardDistance, fKeyboardDrop: where SteamVR's keyboard goes, as a 3x4 row-major matrix in the head's tracking space
(OpenVR's HmdMatrix34_t), from the head's own. a_distance metres ahead of the head along its heading (level), a_drop metres
below it, upright and facing it: the keyboard's -Z along the heading, its +Y up. A head looking straight down has no
heading: its top's direction stands in (looking straight up, the opposite). False for a distance of 0 or less (SteamVR's own place).

**Line 97**, before `const float x[3]{ -fz, 0, fx }, y[3]{ 0, 1, 0 }, z[3]{ -fx, 0, -fz };`:

Columns: X right (-fz, 0, fx), Y up, Z back toward the head (-fx, 0, -fz).

**Line 104**, before `enum class KeyKind : std::uint8_t { Char, Back, Shift, Caps, Space, Clear, Done, Cancel };`:

[Input] bOwnKeyboard: NGVR's own keyboard, drawn in its menu's picture and typed on with the laser, for where SteamVR's never
draws (the user's PC: every one since 3 November logged "render layout==null, bailing", the rename of 2026-11-20 23:44 too).

**Line 131**, before `struct Typing`:

What's typed: the text, at most a_limit characters (code points, not bytes; 0 for no limit), shift for the next key, caps.

**Line 148**, before `inline std::string_view Face(const KeyDef& a_k, const Typing& a_t)`:

What a key shows and types now: a letter's capital with shift or caps (not both), another character's other with shift.

**Line 156**, before `inline int Press(Typing& a_t, const KeyDef& a_k)`:

A key pressed: 0 typing on, 1 Done, 2 Cancel. A character past the limit isn't typed; Back takes the last whole character.

**Line 181**, before `inline std::string KeyLabel(std::size_t a_row, std::size_t a_col) { return "key " + std::to_string(a_row) + "." + std::to_string(a_col); }`:

A key's name for the harness's RM aim and the log: "key " and its row and place ("key 2.5" is the third row's sixth, 'g').
