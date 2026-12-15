# Comments from tests/ConfigTests.cpp

Every comment taken out of `tests/ConfigTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "ConfigDev.h"`:

ConfigTests.cpp - the INI reader: parsing, defaults, bad values, records.

**Line 47**, after `{`: a value changed in the file's text: only that value, the spacing, comments and line endings as they were

**Line 55**, before `const auto e = WithValue("[D]\nsCmd=\nsTint= ; x\n", "D", "sTint", "red");`:

An empty value, and one right before its comment, keep the comment a comment.

**Line 60**, before `const auto g = WithValue("[A]\nk=1\n[B]\nk=1\n[A]\nk=2\n", "A", "k", "3");`:

The same key in another section is left alone; one set twice is changed both times.

**Line 63**, before `const auto h = WithValue(file, "Hands", "bHandDamping", "1");`:

Not in the file: after the section's last setting, before what follows it; or a new section at the end.

**Line 71**, before `CHECK(!WithValue(file, "Hands", "fArm", "1 ; x"));`:

What wouldn't read back as written isn't written.

**Line 77**, after `{`: each setting's comment: the run above it, shared by the settings straight under it

**Line 96**, after `{`: developers' settings: each in NGVR-dev.ini and not in the shipped NGVR.ini, and NGVR-dev.ini holds nothing else

**Line 117**, after `{`: UnreadKeys: a key under the wrong section names where it is; one nowhere, nothing; a read one isn't listed

**Line 127**, after `{`: ChangedEntries: a changed value, an added key and a key taken out; a comment or spacing change alone is no change
