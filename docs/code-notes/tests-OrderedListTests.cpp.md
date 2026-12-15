# Comments from tests/OrderedListTests.cpp

Every comment taken out of `tests/OrderedListTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "OrderedListLogic.h"`:

OrderedListLogic.h: [Game] bFixDrawListHang's check of the ordered draw list.

**Line 29**, before `CHECK(!Check(nullptr).fixed);`:

No list, and an empty one: nothing to do.

**Line 34**, before `Node a, b, c;`:

A healthy list of three, its count 3: walked, left alone.

**Line 44**, before `List lost;`:

The freeze: the head set, the count 0 (the harness's dumps). Counted again, the tail set to the last.

**Line 52**, before `Node d, e, f;`:

A node linked twice: c put at the head again while it was on the list, so c -> a -> b -> c. Cut after b; the count 3.

**Line 62**, before `Node g, h;`:

A cycle while the count is still above 0 (it would freeze once the count ran out): cut too.

**Line 72**, before `Node i, j;`:

A count that disagrees but isn't 0, with no cycle: left as it is (what else the count means isn't known).

**Line 79**, before `{`:

A list longer than the walk's cap, with no node twice: too long to tell, so left as it is.
