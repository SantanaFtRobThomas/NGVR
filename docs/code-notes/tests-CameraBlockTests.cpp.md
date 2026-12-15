# Comments from tests/CameraBlockTests.cpp

The comments taken out of `tests/CameraBlockTests.cpp` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "CameraBlockLogic.h"`:

CameraBlockTests.cpp - the right eye's camera block made from the left eye's, against both eyes' blocks as the game made them
(one frame at Sanctuary, cfc1, logged by [Debug] bLogFrameConstants).

**Line 53**, before `float Worst(const std::vector<float>& a_made, const std::vector<float>& a_right, bool a_previous = false)`:

The largest difference over the made parts. The log has six figures: 5e-6 is half its last digit near 1.
