cmake_minimum_required(VERSION 3.24)
project(NGVR VERSION 0.1.0 LANGUAGES CXX)
set(NGVR_VERSION_LABEL "-alpha.1")   # what a release is called after its number, empty for a full one

if(PROJECT_SOURCE_DIR STREQUAL PROJECT_BINARY_DIR)
  message(FATAL_ERROR "build out of source: build.sh does")
endif()
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
add_compile_options(/utf-8 /Zc:preprocessor /Zc:__cplusplus /permissive- /EHsc /MP)
add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS)
# __FILE__ and std::source_location from the source folder on, not the builder's own path
add_compile_options("/d1trimfile:z:${PROJECT_SOURCE_DIR}/")

# ---- spdlog, the one dependency commonlib-shared needs (wchar + std::format, as its xmake build sets) ----
include(FetchContent)
set(SPDLOG_WCHAR_SUPPORT ON CACHE BOOL "" FORCE)
set(SPDLOG_WCHAR_FILENAMES OFF CACHE BOOL "" FORCE)
set(SPDLOG_USE_STD_FORMAT ON CACHE BOOL "" FORCE)
set(SPDLOG_BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(SPDLOG_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(spdlog
  GIT_REPOSITORY https://github.com/gabime/spdlog.git
  GIT_TAG v1.16.0
  GIT_SHALLOW TRUE
  OVERRIDE_FIND_PACKAGE)
FetchContent_MakeAvailable(spdlog)

# ---- CommonLibF4 (Dear-Modding-FO4 fork, GPL-3.0-or-later) and its shared library ----
set(CLF4 ${PROJECT_SOURCE_DIR}/extern/commonlibf4)
# commonlib-shared's own CMakeLists installs an export set that the fetched spdlog can't join, so it is built here
# as a plain static library with the same sources, defines and system libraries as its xmake build.
set(CLS ${CLF4}/lib/commonlib-shared)
file(GLOB_RECURSE CLS_SOURCES CONFIGURE_DEPENDS ${CLS}/src/*.cpp)
add_library(commonlib-shared STATIC ${CLS_SOURCES})
target_include_directories(commonlib-shared PUBLIC ${CLS}/include)
target_compile_definitions(commonlib-shared PUBLIC COMMONLIB_RUNTIMECOUNT=3)
target_link_libraries(commonlib-shared PUBLIC spdlog::spdlog advapi32.lib bcrypt.lib d3d11.lib d3dcompiler.lib dbghelp.lib dxgi.lib ole32.lib shell32.lib user32.lib version.lib ws2_32.lib)
target_precompile_headers(commonlib-shared PRIVATE ${CLS}/src/REX/PCH.h)
target_compile_options(commonlib-shared PUBLIC /we4715 /wd4200 /wd4201 /wd4324)

file(GLOB_RECURSE CLF4_SOURCES CONFIGURE_DEPENDS ${CLF4}/src/*.cpp)
add_library(commonlibf4 STATIC ${CLF4_SOURCES})
target_include_directories(commonlibf4 PUBLIC ${CLF4}/include ${CLF4}/lib/dearmoddingui-api/include)
target_link_libraries(commonlibf4 PUBLIC commonlib-shared)
target_precompile_headers(commonlibf4 PRIVATE ${CLF4}/include/F4SE/Impl/PCH.h)
target_compile_options(commonlibf4 PUBLIC /wd4200 /wd4201 /wd4324 /wd4702)

# ---- Dear ImGui (MIT), for NGVR's own menu in the headset ([Menu]): the core and the D3D11 renderer, nothing of Win32 ----
# It has no CMakeLists of its own. 1.91.9b is the last before 1.92 changed how a renderer takes the font atlas.
FetchContent_Declare(imgui
  GIT_REPOSITORY https://github.com/ocornut/imgui.git
  GIT_TAG v1.91.9b
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(imgui)
add_library(imgui STATIC ${imgui_SOURCE_DIR}/imgui.cpp ${imgui_SOURCE_DIR}/imgui_draw.cpp ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp)
target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
# No clipboard, IME or shell calls: the menu has no text entry, and they would pull imm32 into the plugin's imports.
target_compile_definitions(imgui PUBLIC IMGUI_DISABLE_OBSOLETE_FUNCTIONS IMGUI_DISABLE_WIN32_FUNCTIONS IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS)

# ---- NGVR.dll ----
file(GLOB NGVR_SOURCES CONFIGURE_DEPENDS src/*.cpp)
add_library(NGVR SHARED ${NGVR_SOURCES})
target_include_directories(NGVR PRIVATE src extern/openvr/headers extern/openxr/include extern/streamline/include)
target_link_libraries(NGVR PRIVATE commonlibf4 imgui ${PROJECT_SOURCE_DIR}/extern/openvr/lib/win64/openvr_api.lib d3d11.lib dxgi.lib delayimp.lib)
# d3dcompiler_47 is loaded at run time: blit loads it by hand, and ImGui's renderer, which calls D3DCompile, delay-loads it, so a
# missing compiler is a log line, not a plugin that won't load. Menu.cpp starts ImGui only once blit::Init has found it.
target_link_options(NGVR PRIVATE /DELAYLOAD:d3dcompiler_47.dll)
# A map of the functions' addresses beside the DLL (NGVR.map), for [Debug] iSampleRenderThread's places. Not installed.
target_link_options(NGVR PRIVATE /MAP)
target_precompile_headers(NGVR PRIVATE src/PCH.h)
target_compile_options(NGVR PRIVATE /W4 /WX)
target_compile_definitions(NGVR PRIVATE NGVR_VERSION_MAJOR=${PROJECT_VERSION_MAJOR} NGVR_VERSION_MINOR=${PROJECT_VERSION_MINOR} NGVR_VERSION_PATCH=${PROJECT_VERSION_PATCH} NGVR_VERSION_STRING="${PROJECT_VERSION}${NGVR_VERSION_LABEL}")
set_target_properties(NGVR PROPERTIES PREFIX "" OUTPUT_NAME NGVR)
# NGVR.ini's values in the DLL, as what a key missing from the player's file falls back to
set(NGVR_SHIPPED_INI ${CMAKE_CURRENT_BINARY_DIR}/generated/ShippedIni.h)
add_custom_command(OUTPUT ${NGVR_SHIPPED_INI}
  COMMAND ${CMAKE_COMMAND} -DIN=${PROJECT_SOURCE_DIR}/NGVR.ini -DOUT=${NGVR_SHIPPED_INI} -P ${PROJECT_SOURCE_DIR}/cmake/ShippedIni.cmake
  DEPENDS ${PROJECT_SOURCE_DIR}/NGVR.ini ${PROJECT_SOURCE_DIR}/cmake/ShippedIni.cmake
  VERBATIM)
target_sources(NGVR PRIVATE ${NGVR_SHIPPED_INI})
target_include_directories(NGVR PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
# [RayTracing] iProbe's rays are DXIL, which only DXC makes; without DXC NGVR still builds and the probe logs off
find_program(NGVR_DXC NAMES dxc)
if(NGVR_DXC)
  set(NGVR_GENERATED ${CMAKE_CURRENT_BINARY_DIR}/generated)
  add_custom_command(OUTPUT ${NGVR_GENERATED}/RayProbeCS.h
    COMMAND ${CMAKE_COMMAND} -E make_directory ${NGVR_GENERATED}
    COMMAND ${NGVR_DXC} -T cs_6_5 -E main -O3 -Vn kRayProbeCS -Fh ${NGVR_GENERATED}/RayProbeCS.h ${PROJECT_SOURCE_DIR}/src/shaders/RayProbe.hlsl
    DEPENDS ${PROJECT_SOURCE_DIR}/src/shaders/RayProbe.hlsl
    VERBATIM)
  target_sources(NGVR PRIVATE ${NGVR_GENERATED}/RayProbeCS.h)
  target_include_directories(NGVR PRIVATE ${NGVR_GENERATED})
  target_compile_definitions(NGVR PRIVATE NGVR_HAVE_DXIL=1)
else()
  message(WARNING "dxc not found: NGVR builds without [RayTracing] iProbe's ray shader")
endif()

# ---- NGVR-WeaponMods.dll: the compatibility patch for Weaponsmith Extended 2 and the weapon mods beside it, through NGVR's API ----
add_library(NGVR-WeaponMods SHARED patches/WeaponMods/main.cpp)
target_include_directories(NGVR-WeaponMods PRIVATE api)
target_link_libraries(NGVR-WeaponMods PRIVATE commonlibf4)
target_compile_options(NGVR-WeaponMods PRIVATE /W4 /WX)
target_compile_definitions(NGVR-WeaponMods PRIVATE NGVR_VERSION_MAJOR=${PROJECT_VERSION_MAJOR} NGVR_VERSION_MINOR=${PROJECT_VERSION_MINOR} NGVR_VERSION_PATCH=${PROJECT_VERSION_PATCH} NGVR_VERSION_STRING="${PROJECT_VERSION}${NGVR_VERSION_LABEL}")
set_target_properties(NGVR-WeaponMods PROPERTIES PREFIX "" OUTPUT_NAME NGVR-WeaponMods)

# ---- NGVR-LoadsOfAmmo.dll: the compatibility patch for Loads of Ammo, through NGVR's API ----
add_library(NGVR-LoadsOfAmmo SHARED patches/LoadsOfAmmo/main.cpp)
target_include_directories(NGVR-LoadsOfAmmo PRIVATE api)
target_link_libraries(NGVR-LoadsOfAmmo PRIVATE commonlibf4)
target_compile_options(NGVR-LoadsOfAmmo PRIVATE /W4 /WX)
target_compile_definitions(NGVR-LoadsOfAmmo PRIVATE NGVR_VERSION_MAJOR=${PROJECT_VERSION_MAJOR} NGVR_VERSION_MINOR=${PROJECT_VERSION_MINOR} NGVR_VERSION_PATCH=${PROJECT_VERSION_PATCH} NGVR_VERSION_STRING="${PROJECT_VERSION}${NGVR_VERSION_LABEL}")
set_target_properties(NGVR-LoadsOfAmmo PROPERTIES PREFIX "" OUTPUT_NAME NGVR-LoadsOfAmmo)

# ---- Tests: pure logic headers, Windows executables run under Wine by ctest ----
enable_testing()
file(GLOB NGVR_TESTS CONFIGURE_DEPENDS tests/*Tests.cpp)
foreach(t ${NGVR_TESTS})
  get_filename_component(n ${t} NAME_WE)
  add_executable(${n} ${t})
  target_include_directories(${n} PRIVATE src)
  target_compile_options(${n} PRIVATE /W4 /WX)
  target_compile_definitions(${n} PRIVATE NGVR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")   # Wine reads a Unix path on the drive it runs from
  if(n STREQUAL "FontTests")
    target_include_directories(${n} PRIVATE ${imgui_SOURCE_DIR})   # imstb_truetype.h, to read the fonts as ImGui does
  endif()
  add_test(NAME ${n} COMMAND ${n})
endforeach()
