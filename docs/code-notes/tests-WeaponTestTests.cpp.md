# Comments from tests/WeaponTestTests.cpp

Every comment taken out of `tests/WeaponTestTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "WeaponTestLogic.h"`:

WeaponTestTests.cpp - [WeaponTest]'s keys by name, the options' labels and cycling, the results file written and read back, the
queue read with its problems named, what's next in it, and the panel's lines.

**Line 13**, after `{`: Keys by name.

**Line 41**, after `{`: Labels: the name, the editor ID beside a name another option shares, "none" for the empty one; cycling round.

**Line 64**, after `{`: Keys as NGVR writes them.

**Line 72**, after `{`: Escaping.

**Line 76**, after `{`: The results file round trip, the note and the queue id kept; an unreadable entry skipped and counted.

**Line 123**, before `CHECK(HasVerdict(back, back[0].weapon, back[0].scope, back[0].magazine, ""));`:

A verdict: by queue id for a queued config, by parts for any other.

**Line 134**, after `{`: The queue: problems named, the rest kept; a bare list as good as "configs".

**Line 162**, before `std::set<std::string> doneIds{ "q1" };`:

What's next: the first not done after the one given, wrapping round; -1 when all are done.

**Line 172**, after `{`: Where a new session's next-gun key starts: after the last verdict given by name, the first gun with none.

**Line 179**, after `CHECK(ResumeGun(guns, { result("g1", ""), result("g2", ""), result("g3", "q1") }) == 4);`: g3 judged from the queue: passed

**Line 185**, before `guns[3].kind = "melee";`:

Melee weapons and explosives are passed over by the key's walk and its resume.

**Line 195**, after `{`: The panel's lines.

**Line 226**, before `const auto readData = [](const char* a_name) {`:

The desktop tool's files: tests/data holds a command as tools/wtdesk writes it and a status as the game writes it; the tool's own
test (tools/wtdesk/test_wtdesk.py) writes the first and reads the second, so the two sides are held to the same text.

**Line 234**, after `{`: The command file read.

**Line 243**, before `CHECK(CommandIsNew(*c, 1795919000000.0, 0));`:

Done once, and only when asked after the game started.

**Line 250**, before `CHECK(ToolPresent(c->ping, c->ping + 5999, 1795919000000.0));`:

The tool's there for 6 s after its last ping, and not on a ping from before the game started.

**Line 254**, before `const auto k = ParseCommand(R"({"do": "build", "weapon": "Fallout4.esm|4822", "ammo": -3})", why);`:

Keys made as NGVR's; ammo out of range or missing left at the INI's.

**Line 257**, before `const auto x = ParseCommand(R"({"do": "next", "ammo": 100, "count": 10})", why);`:

An explosive's count apart from the rounds, 1 to 100; out of range left at 10's -1.

**Line 262**, before `CHECK(ParseCommand(R"({"do": "ammo", "ammo": 50, "ammoForm": "LoadsOfAmmo.esm|B61"})", why)->ammoForm == "loadsofammo.esm|000b61");`:

Another kind of ammo to give, as the status offers it; none, the gun's own.

**Line 268**, after `{`: The status file written.

**Line 299**, after `{`: Results another wrote put together with the game's: the file's order, the game's own version of an entry, then the game's new.

**Line 317**, before `std::string why;`:

A verdict the tool wrote with the game shut, as test_wtdesk.py writes it: read, and kept when the game saves its own.
