# Comments from src/WetAo.cpp

Every comment taken out of `src/WetAo.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 11**, before `constexpr auto kAoTarget = static_cast<std::size_t>(RE::BSGraphics::RenderTargetID::kAmbientOcclusionHalf);`:

The half-size picture the effect's last pass writes (its set-up, 0x14220c0f0, texture 17) and the composite reads; slot 28 as a rule.

**Line 14**, after `bool g_blank = false;`: it's wet and the effect isn't to draw

**Line 16**, before `float Wetness()`:

The world's scene node, which the weather's update writes the wetness into (0x1406b7a30) and the composite reads (0x1421f82a0).
