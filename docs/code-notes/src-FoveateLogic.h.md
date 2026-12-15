# Comments from src/FoveateLogic.h

Every comment taken out of `src/FoveateLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <cmath>`:

FoveateLogic.h - [Stereo] bFoveatedShading's sums, apart from D3D11 (Foveate.h).

**Line 8**, before `constexpr std::uint32_t kTexel = 16;`:

One texel of the shading-rate image covers 16 by 16 pixels: the size NGVR's DXVK attaches it at.

**Line 10**, before `constexpr std::uint8_t kRate1x1 = 0, kRate2x2 = 5, kRate4x4 = 10;`:

Fragment sizes as the image stores them, Vulkan's encoding: (log2 width << 2) | log2 height.

**Line 15**, before `inline std::uint8_t RateAt(float a_u, float a_v, float a_cu, float a_cv, float a_inner, float a_outer)`:

A tile's rate. a_u, a_v: its centre as fractions of the eye's image from the top left; a_cu, a_cv: where the eye's own axis
meets the image. Distance is in half-images, so 1 reaches the image's edge from a central axis; the corners are about 1.4.
