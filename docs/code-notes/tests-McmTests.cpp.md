# Comments from tests/McmTests.cpp

Every comment taken out of `tests/McmTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "McmLogic.h"`:

McmTests.cpp - McmLogic.h: MCM's config.json, its INI files and translations, read and written as the MCM tab does. The fixtures are
written here for the tests, in the shapes the installed mods' files have (FallUI's, FIS's, XDI's), not copied from them.

**Line 15**, after `{`: JSON: objects keep their order; escapes, \u with a surrogate pair, numbers, true/false/null; comments and a trailing comma pass.

**Line 24**, before `CHECK(!ParseJson("{\"a\": [1, 2}", why) && why.find("line 1") != std::string::npos);`:

Errors say where.

**Line 31**, after `{`: Text: UTF-16 little-endian with its mark round-trips byte for byte, a non-ASCII and an astral character too; UTF-8 with

**Line 32**, before `const std::string utf16("\xFF\xFE" "[\0A\0]\0\r\0\n\0k\0=\0\xE9\0\x3D\xD8\x00\xDE", 2 + 2 * 10);`:

and without its mark keeps it.

**Line 41**, before `const std::string lone("\xFF\xFE" "a\0\x00\xD8", 6);`:

A lone surrogate doesn't come back the same: the caller's round-trip check refuses to write it.

**Line 45**, after `{`: INI read as MCM's: comments only at a line's start, "a ; b" all value, the first of a key set twice, spaces round '='.

**Line 52**, after `{`: INI written: one value changed and every other byte kept; a key set twice changed in both; a new key after its section's last;

**Line 53**, before `const std::string text = "; FallUI\r\n[Pipboy]\r\nbShowButtonHintBar = 1\r\n\r\n[Settings]\r\niDateFormat=0\r\n";`:

a new section at the end with the file's line ending; an empty file gets CRLF.

**Line 57**, after `CHECK(SetIni(text, "settings", "IDATEFORMAT", "0") == text);`: the same value: the same bytes

**Line 68**, before `CHECK(*SetIni("[A]\nk=1\n[B]\nk=1\n", "B", "k", "2") == "[A]\nk=1\n[B]\nk=2\n");`:

A key in another section of the same name isn't touched; a value with a line break or edge spaces is refused.

**Line 71**, before `CHECK(*SetIni("[A]\n;k=1\nk=1\n", "A", "k", "2") == "[A]\n;k=1\nk=2\n");`:

A comment line that looks like a setting isn't one.

**Line 74**, after `{`: Translations: "$Key<TAB>words" lines, CRLF; a whole-text key, keys within a text, a key not found shown plainly.

**Line 84**, after `{`: HTML as plain text.

**Line 89**, after `{`: A config: the main content and pages, ids into key and section, value options, groups.

**Line 129**, after `CHECK(l[4].source == Source::Other);`: a mod setting without "key:section"

**Line 130**, before `const auto groups = Groups(c->pages[1], [](const Item& a_it) { return a_it.key == "iMode" ? std::string("2") : std::string("0"); });`:

Groups from values: a switch on, a dropdown on any choice but the first.

**Line 135**, before `for (const char* bad : { "..", ".", "a/b", "a\\b", "..\\..\\x", "C:x", "x.", "x ", "a|b", "a*b", "a?b", "a<b", "a\"b" }) {`:

modName names the file written: one plain name only.

**Line 146**, after `{`: Conditions: a number, a list (any), OR, AND, ONLY; a group nothing sets is off.

**Line 156**, after `{`: Numbers: as the file should have them.

**Line 168**, after `{`: Masks.
