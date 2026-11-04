# msvc-wine-x64.cmake - Microsoft's x64 compiler and linker run under Wine through msvc-wine
# (https://github.com/mstorsjo/msvc-wine), installed in ~/.local/opt/msvc (MSVC_WINE overrides).
# The bin/x64 wrappers set the SDK include and library paths and translate Unix paths.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR AMD64)
if(DEFINED ENV{MSVC_WINE})
  set(msvc_root "$ENV{MSVC_WINE}")
else()
  set(msvc_root "$ENV{HOME}/.local/opt/msvc")
endif()
set(msvc_bin "${msvc_root}/bin/x64")
set(CMAKE_C_COMPILER "${msvc_bin}/cl")
set(CMAKE_CXX_COMPILER "${msvc_bin}/cl")
set(CMAKE_LINKER "${msvc_bin}/link")
set(CMAKE_AR "${msvc_bin}/lib")
set(CMAKE_MT "${msvc_bin}/mt")
set(CMAKE_RC_COMPILER "${msvc_bin}/rc")
# Tests are Windows programs: ctest runs them under Wine.
set(CMAKE_CROSSCOMPILING_EMULATOR wine)
