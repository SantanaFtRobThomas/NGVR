# Comments from tests/InflateTests.cpp

Every comment taken out of `tests/InflateTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "InflateLogic.h"`:

InflateTests.cpp - zlib streams inflated: stored, fixed and dynamic Huffman blocks, several blocks in one stream, and streams that
must be refused. The vectors are Python's zlib output for text made up here.

**Line 18**, before `static const std::uint8_t kFixed[]{`:

135 bytes

**Line 49**, before `CHECK(inflate::Zlib(kStored, 1000, out));`:

Stored: the text as it is, in one block.

**Line 52**, before `CHECK(inflate::Zlib(kFixed, 1000, out));`:

Fixed Huffman codes, with lengths and distances back over what's out.

**Line 55**, before `CHECK(inflate::Zlib(kDynamic, 4000, out));`:

Dynamic codes over 2647 bytes; the checksum inside proves every byte, and the start is checked here too.

**Line 59**, before `CHECK(inflate::Zlib(kTwoBlocks, 1000, out));`:

A stored block that isn't the last, then a fixed one.

**Line 62**, before `CHECK(!inflate::Zlib(kDynamic, 2646, out));`:

Refused: more out than allowed, a wrong checksum, a cut-off stream, a bad header, nothing.

**Line 73**, before `bad.assign(std::begin(kDynamic), std::end(kDynamic));`:

A body changed in the middle fails one way or another: a bad code, or the checksum.

**Line 77**, before `CHECK(inflate::Adler32({}) == 1u);`:

Adler-32 of nothing is 1, and of "Wikipedia" is 0x11E60398.
