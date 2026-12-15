# Comments from src/McmLogic.h

Every comment taken out of `src/McmLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "ConfigLogic.h"`:

McmLogic.h - Mod Configuration Menu's files read as MCM reads them, for the settings menu's MCM tab ([Menu] bMcm; Mcm.cpp, Menu.cpp).
A mod with an MCM menu ships Data\MCM\Config\<mod>\config.json (its pages and controls) and settings.ini (each setting's default);
what the player changes goes into Data\MCM\Settings\<modName>.ini. A control's id is "key:section", its key in that section of both
INIs (measured on FallUI's, FIS's and XDI's configs, 2026-11-13: every id of theirs has its default there). MCM's own documentation
(github.com/Neanka/MCM_0.1_AS3/wiki: Control Types, Display Conditions, Setting Types) names the control types and the group rules:
a control with "groupCondition" is shown while the controls whose "groupControl" it names are on, by a number or a list (any of them),
{"OR": [...]}, {"AND": [...]}, or {"ONLY": [...]} (those on, every other group of the page off). It doesn't say when a dropdown or a
stepper that controls a group is on; here any choice but the first is (inferred: FallUI's and FIS's put "Custom" second and what it
governs under it).

Everything here is pure, for the tests. These files are untrusted: the parser caps depth and reports where it stopped.

**Line 30**, before `struct Json`:

---- JSON --------------------------------------------------------------------------------------------------------------------

**Line 39**, after `std::vector<Json>                         items;`: an array's

**Line 48**, before `std::string text(std::string_view a_key, std::string_view a_else = {}) const`:

A field's text if it's a string, else a_else.

**Line 60**, before `bool truthy() const { return (kind == Kind::Bool && b) || (kind == Kind::Number && n != 0); }`:

true, or a number other than 0 ("html": 1 is as good as true in FallUI's).

**Line 102**, before `void Skip()`:

Whitespace, and // and /* */ comments, which some hand-written configs carry.

**Line 136**, after `++at;`: the opening quote

**Line 236**, before `inline std::optional<Json> ParseJson(std::string_view a_text, std::string& a_why)`:

The whole text as one JSON value; a_why says where it stopped if it isn't one. A UTF-8 byte order mark is skipped.

**Line 248**, before `enum class Encoding { Utf8, Utf8Bom, Utf16Le };`:

---- Text files: UTF-8 (with or without its mark) or UTF-16 little-endian with its mark, as the game's translation files and
FallUI's HUD settings are. Each is edited as UTF-8 and written back in its own encoding. -----------------------------------

**Line 324**, before `inline std::map<std::string, std::string> ReadIni(std::string_view a_text)`:

---- INI, as MCM's files are read: a comment is a line starting with ';' or '#', and a value runs to the line's end, so "a ; b"
is all value. A key set twice counts at its first, as Windows' own INI reading has it; a change goes to every line that sets it. -

**Line 327**, before `inline std::map<std::string, std::string> ReadIni(std::string_view a_text)`:

"section.key" in lower case to its value.

**Line 349**, before `inline std::optional<std::string> SetIni(std::string_view a_text, std::string_view a_section, std::string_view a_key, std::string_view a_value)`:

The text with one setting's value changed and everything else as it was, byte for byte: each line's spacing round the '=', the
comments and blank lines, the line endings. A setting the file doesn't have goes after the last setting of its section, or into a
new section at the end (with the file's line ending, CRLF for an empty one). Nothing if the value has a line break or space at
either end, which wouldn't read back.

**Line 419**, before `inline std::map<std::string, std::string> ReadTranslations(std::string_view a_text)`:

---- Words: "$Key" and "${Key}" from the mod's translation files, and HTML text as plain text. -------------------------------

**Line 421**, before `inline std::map<std::string, std::string> ReadTranslations(std::string_view a_text)`:

A translation file's lines, "$Key<TAB>words": the key with its '$', as written, to the words.

**Line 437**, before `inline std::string Word(const std::map<std::string, std::string>& a_words, std::string_view a_key)`:

A key's words, found as written, else ignoring case; else the key without its '$' and with spaces for underscores.

**Line 449**, before `inline std::string Translate(std::string_view a_text, const std::map<std::string, std::string>& a_words)`:

A text as shown: the whole of it a key ("$Show_version_notification"), or keys within it ("${Variation}: ${Weapons}").

**Line 469**, before `inline std::string PlainText(std::string_view a_html)`:

HTML as Flash's text fields take it, as plain text: <br> and the end of a paragraph are line breaks, other tags go, the common
entities and numbered ones become their characters, and line breaks at either end go.

**Line 518**, before `enum class Control { Text, Section, Spacer, Image, Switcher, HiddenSwitcher, Slider, Stepper, Dropdown, DropdownFiles, TextInput, TextInputInt, TextIn`:

---- The menu's model ------------------------------------------------------------------------------------------------------

**Line 547**, before `struct Condition`:

Who decides whether a control shows: none (always), any of the groups, all of them, or only them on the page.

**Line 577**, before `inline bool Shown(const Condition& a_c, const std::map<int, bool>& a_on)`:

a_on: each group of the page that some control sets, and whether it's on; a group nothing sets is off.

**Line 597**, after `std::string              type;`: as the file has it

**Line 600**, after `std::string              id, key, section;`: id "key:section"

**Line 602**, after `std::string              sourceType;`: as the file has it

**Line 605**, after `std::string              path, mask;`: a dropdownFiles' folder, from the game's, and its file pattern

**Line 606**, after `int                      lines = 1;`: a spacer's

**Line 621**, after `std::vector<Page>        pages;`: the first is the mod's own "content", named after it

**Line 631**, after `if (it.help.empty()) it.help = a_j.text("$help");`: FallUI's: a key alone

**Line 657**, before `inline bool PlainFileName(std::string_view a_name)`:

A name that is one file in its folder and nothing more: what modName must be, as it names the Settings file written. No folder
separators, no drive, no "." or "..", none of the characters Windows refuses in a name, and no space or dot at its end.

**Line 668**, before `inline std::optional<Config> ConfigOf(const Json& a_j, std::string& a_why)`:

The mod's menu from its config.json; a_why says what's missing if it isn't one.

**Line 697**, before `inline bool On(std::string_view a_value)`:

A control that sets a group: on with a true switch or any choice but the first (see the top).

**Line 706**, before `template <class ValueOf>`:

Each group a page's controls set, from their values now (a_valueOf: an item's value text).

**Line 716**, before `inline int DecimalsIn(std::string_view a_text)`:

---- Numbers ---------------------------------------------------------------------------------------------------------------

**Line 718**, before `inline int DecimalsIn(std::string_view a_text)`:

Digits after the point in a number as written ("0.01" 2, "5" 0, "1e-3" 3).

**Line 742**, before `inline double Snapped(double a_v, std::optional<double> a_min, std::optional<double> a_max, std::optional<double> a_step)`:

A value onto the control's range and steps, from its least.

**Line 754**, before `inline std::string NumberText(double a_v, Source a_source, std::optional<double> a_step, std::string_view a_default)`:

A number as the setting's file should have it: whole for an int; for a float as many decimals as its step or its default has,
trailing zeros kept to that.

**Line 768**, before `inline bool MatchMask(std::string_view a_name, std::string_view a_mask)`:

---- Files -----------------------------------------------------------------------------------------------------------------

**Line 770**, before `inline bool MatchMask(std::string_view a_name, std::string_view a_mask)`:

A file name against a dropdownFiles' mask, '*' any run and '?' one character, ignoring case: "(Weapon)*.xml".
