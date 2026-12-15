# Comments from src/MenuLogic.h

Every comment taken out of `src/MenuLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "ConfigLogic.h"`:

MenuLogic.h - NGVR's own menu in the headset ([Menu]): the hold that opens it, which presses count while it's open, where the laser
is on its picture, and what the Quick page lists. No game and no ImGui here: tests/MenuTests.cpp.

**Line 16**, before `struct Hold`:

A control held a_seconds: true once per hold, on the frame it gets there; let go, it can fire again. a_seconds <= 0: never.

**Line 32**, before `struct Buttons`:

The buttons while the menu is open, a bit each as Headset.h has them. One already down as the menu opens (the stick clicks that
opened it, a trigger still held) counts for nothing until it's let go: the menu mustn't take the hand that opened it as a click.

**Line 38**, before `inline void Arm(Buttons& a_b, const std::uint32_t a_now[2])`:

As the menu opens, with what's held then.

**Line 45**, after `std::uint32_t pressed[2]{};`: down this frame, and not last

**Line 46**, after `std::uint32_t held[2]{};`: down, and pressed since the menu opened

**Line 60**, before `struct Pixel { float x = 0, y = 0; };`:

Where the laser's hit is in the menu's picture, in its pixels: u from the left, v from the top, both 0..1 on it.

**Line 67**, before `inline float WheelNotches(float a_stickY, float a_deadzone, float a_notchesPerSecond, float a_dt)`:

The right stick's y as the mouse wheel, in notches this frame: up scrolls up. Inside a_deadzone, nothing. A long frame counts as
a tenth of a second, so a stall doesn't throw the page.

**Line 75**, before `inline bool IsOn(std::string_view a_text)`:

A setting's text as a switch: 1, true, yes and on are on, as config::Reader reads a bool.

**Line 82**, before `inline int DecimalsOf(std::string_view a_default)`:

---- The page of every setting -------------------------------------------------------------------------------------------
Decimal places for a float setting, shown and saved: as many as its default has, at least 2 and at most 5.

**Line 94**, before `inline std::string FloatText(double a_value, int a_decimals)`:

A float as a setting's text: rounded to a_decimals places, trailing zeros dropped. 0.600 is 0.6, 2.000 is 2, -0.0001 at 2 is 0.

**Line 108**, before `inline float DragSpeed(float a_default, int a_decimals)`:

How far one pixel of a drag moves a number: 0.4% of its default's size, and at least one unit of its last decimal place. An
int moves at least a twentieth of a unit, so it takes 20 pixels a step.

**Line 116**, before `inline bool SameValue(std::string_view a_type, std::string_view a_a, std::string_view a_b)`:

The same value, as its type reads it: 0.60 is 0.6, and On is 1. Text that doesn't read as the type is compared as text.

**Line 128**, before `inline bool Locked(std::string_view a_section, std::string_view a_key)`:

A setting the page shows and won't change: [Menu] bEnabled, which off would shut the menu that changed it, with no way back.

**Line 134**, before `struct Section`:

The settings by section, sections in the order the code first reads them and Debug last, each setting once, by its first record.

**Line 138**, after `std::vector<std::size_t> rows;`: indices into the records

**Line 140**, before `inline std::vector<Section> BySection(const std::vector<config::Record>& a_records, bool a_dev = true)`:

a_dev: whether developers' settings (ConfigDev.h) are listed too.

**Line 159**, before `enum class Tie`:

---- How settings bear on each other ----------------------------------------------------------------------------------------
Features that would otherwise fight, or settings that do nothing in some state, stated once here and shown together on the menu.
Each is from the code that reads them; a relation that only holds in part (the elbow hints against FRIK's arms: the folded
first-person arm still takes the hints) isn't listed.

**Line 165**, after `Tunes,`: the other setting does nothing while the switch is off

**Line 166**, after `Needs,`: the switch does nothing while the other is off

**Line 167**, after `Instead,`: the other setting does nothing while the switch is on

**Line 168**, after `With,`: the other works alongside, both always in use: shown together, never dimmed

**Line 172**, after `std::string_view section, key;`: the switch

**Line 175**, after `std::string_view note;`: for With: how the two bear on each other

**Line 226**, before `template <class IsOn>`:

Why a setting does nothing as things are set now, or empty if it does: it tunes a switch that's off, a switch that's on replaces
it, or it's a switch that needs one that's off. a_isOn(section, key) says whether a switch is on now.

**Line 243**, before `inline float SeatedOffset(float a_standingEyes, float a_seatedEyes)`:

---- Calibration ---------------------------------------------------------------------------------------------------------------
[Camera] fHeightOffset for playing seated: what lifts the eyes from where they are seated to where they were standing, to the
centimetre, never below 0 or above 1.5 m.

**Line 251**, before `struct Named`:

The settings the Calibrate page measures, steps or needs, by name: tested to be in NGVR.ini, as the Quick page's are.

**Line 260**, before `inline float Stepped(float a_value, float a_step, float a_least, float a_most)`:

A step of a calibration button, kept within a_least and a_most and to the thousandth, so steps of 0.02 don't drift.

**Line 266**, before `struct Switch`:

The Quick page: the switches that change most how the game plays, each a [Section] key in NGVR.ini that can change while the game runs.

**Line 281**, before `struct Choices`:

---- The Controls page -----------------------------------------------------------------------------------------------------
A setting offered as a list instead of as text: its values as NGVR.ini spells them, comma-separated. byIndex: an int setting, the
value being the place in the list (iHand: 0 left, 1 right).

**Line 289**, before `inline constexpr std::string_view kControlValues =`:

A control or a flick: None, the game's actions in play (ActionsLogic.h kGameplayActions, in its order), then the pad's buttons.

**Line 309**, before `struct PerfRow`:

---- The Performance page ---------------------------------------------------------------------------------------------------
The settings that change the frame's cost most, by what they spend: a heading, then each with a line on what it trades.

**Line 367**, before `inline std::vector<std::string_view> ItemsOf(std::string_view a_values)`:

The list's items, in order.

**Line 379**, before `inline int ChosenOf(const Choices& a_c, std::string_view a_text)`:

Which item a setting's text is, either case; -1 for none of them. byIndex: the number itself.

**Line 392**, before `inline std::string ChoiceText(const Choices& a_c, int a_i)`:

What choosing item a_i writes.

**Line 400**, before `struct ControlRow`:

The Controls page's buttons: each VR control by name, with its key and its switch for changing hands left-handed, in
Settings::map's order.

**Line 414**, before `inline constexpr Named kStickRows[]{ { "Input", "sLeftStick" }, { "Input", "sRightStick" }, { "Input", "bSticksSwap" }, { "Input", "sTurnStickUp" },`:

The page's other settings, by group, each a [Section] key.
