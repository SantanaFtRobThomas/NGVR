# Comments from src/ConfigLogic.h

Every comment taken out of `src/ConfigLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <algorithm>`:

ConfigLogic.h - the INI reader, pure: no Windows, no game. Tested in tests/ConfigTests.cpp.

Format: [Section] headers, key=value lines, ';' or '#' comments (whole-line, or trailing after whitespace), whitespace trimmed,
keys matched without case. A key not in the file (or unparsable) keeps its code default, and every key the code
asks for is remembered with its default and type, so the whole schema can be written out as a documented INI.

**Line 40**, before `struct Values`:

Parsed file: "section.key" (lower case) -> raw value text.

**Line 44**, after `std::vector<std::string>           problems;`: lines that were neither a header, a pair, nor empty

**Line 56**, before `line = trim(line.substr(0, CommentStart(line)));`:

A comment starts at ';' or '#' at the line's start or after whitespace, so "a; b" is a value.

**Line 80**, before `inline std::vector<std::string> ChangedEntries(const Values& a_was, const Values& a_now)`:

[General] bWatchFile: the entries two readings of the file differ in, "section.key" as Values keeps them (lower case): a value
changed, a key added, or a key taken out. In the order of a_now's entries, then those taken out.

**Line 92**, before `inline std::optional<std::string> WithValue(std::string_view a_text, std::string_view a_section, std::string_view a_key, std::string_view a_value)`:

The text of an INI file with one setting's value changed and everything else as it was: each line's spacing, its comment, the
comment lines and the line endings. Every line that sets it is changed, since the last one read is the one that counts. A setting
the file doesn't have goes after the last setting of its section, or in a new section at the end. Nothing if the value wouldn't
read back as written: a line break in it, space at either end, or a ';' or '#' after a space.

**Line 162**, before `inline std::map<std::string, std::string> Comments(std::string_view a_text)`:

The comment over each setting in an INI's text, by "section.key" in lower case, its lines joined by spaces. It's the run of comment
lines just above the setting, which every setting straight under that run shares: "; width and depth\nfWidth=1\nfDepth=1" gives
both. A blank line or a header ends a run's reach, and a comment line under a setting starts a new run. A comment at the end of a
setting's own line is added to its text.

**Line 180**, after `if (c == line.size()) { run.clear(); shared.clear(); inRun = false; continue; }`: a blank line

**Line 222**, before `std::string s(v);`:

from_chars for float isn't universal across standard libraries; strtof is, and we check the whole string was used.

**Line 231**, before `struct Record`:

One setting the code asked for: its place, default and what was read, for logging and for writing the schema.

**Line 274**, before `std::function<std::string(std::string_view a_section, std::string_view a_key, std::string_view a_value)> listWith;`:

A string setting's value as it's used, from the file's (or the default): what compatibility patches gave a list of guns
joined before it (Api.cpp). The record keeps the file's own text, so the menu shows and saves only the player's. Or none.

**Line 297**, before `struct Unread`:

A line in the file that no setting read: "section.key" as the file has it (lower case), and where a setting of that name is, as
"[Section] key", when only one section has it; empty when none does or several do (bLog, bEnabled). The 28 November play: bTargetingLock=1 put under [Melee] did nothing, said nowhere.
