# Comments from src/ConfigDev.h

The comments taken out of `src/ConfigDev.h` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "ConfigLogic.h"`:

ConfigDev.h - developers' settings: read by the code like any other, at the defaults the code gives them, but not in the shipped
NGVR.ini. They're in NGVR-dev.ini beside it, with their comments, which tools/devini.py merges into a test run's INI, and they're
off NGVR's settings menu unless [Menu] bShowDevSettings. A player who adds one to NGVR.ini by hand still gets it. Each is "Section.key"
as NGVR-dev.ini has it; tests/ConfigTests.cpp checks the list against both files. They go from the code at release.

**Line 15**, before `"Menu.bShowDevSettings",`:

NGVR-dev.ini's, in its order: tools/devini.py keys

**Line 430**, before `inline bool IsDev(std::string_view a_section, std::string_view a_key)`:

Case-blind, as NGVR's reader, with no allocation: Publish asks it of every setting.
