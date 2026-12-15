# Comments from src/ShaderCompile.h

The comments taken out of `src/ShaderCompile.h` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <cstring>`:

ShaderCompile.h - HLSL compiled at the start through d3dcompiler_47's D3DCompile (loaded by hand by each user, so a missing DLL
is a log line, not a crash): Blit, Borrow and AoHands.

**Line 13**, before `inline ID3DBlob* Compile(D3DCompileFn a_compile, const char* a_source, const char* a_name, const char* a_entry, const char* a_target, const char* a_wh`:

a_entry of a_source as a_target; nullptr and a log line under a_who if it doesn't compile.
