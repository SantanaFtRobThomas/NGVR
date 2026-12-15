# Comments from src/ShaderCompile.h

Every comment taken out of `src/ShaderCompile.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <cstring>`:

ShaderCompile.h - HLSL compiled at the start through d3dcompiler_47's D3DCompile (loaded by hand by each user, so a missing DLL
is a log line, not a crash): Blit, Borrow and AoHands.

**Line 13**, before `inline ID3DBlob* Compile(D3DCompileFn a_compile, const char* a_source, const char* a_name, const char* a_entry, const char* a_target, const char* a_wh`:

a_entry of a_source as a_target; nullptr and a log line under a_who if it doesn't compile.
