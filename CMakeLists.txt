cmake_minimum_required(VERSION 3.24)
project(NGVR VERSION 0.1.0 LANGUAGES CXX)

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

# ---- NGVR.dll ----
file(GLOB NGVR_SOURCES CONFIGURE_DEPENDS src/*.cpp)
add_library(NGVR SHARED ${NGVR_SOURCES})
target_include_directories(NGVR PRIVATE src extern/openvr/headers extern/streamline/include)
target_link_libraries(NGVR PRIVATE commonlibf4 ${PROJECT_SOURCE_DIR}/extern/openvr/lib/win64/openvr_api.lib d3d11.lib dxgi.lib)  # d3dcompiler_47 is loaded at run time
target_precompile_headers(NGVR PRIVATE src/PCH.h)
target_compile_options(NGVR PRIVATE /W4 /WX)
target_compile_definitions(NGVR PRIVATE NGVR_VERSION_MAJOR=${PROJECT_VERSION_MAJOR} NGVR_VERSION_MINOR=${PROJECT_VERSION_MINOR} NGVR_VERSION_PATCH=${PROJECT_VERSION_PATCH} NGVR_VERSION_STRING="${PROJECT_VERSION}")
set_target_properties(NGVR PROPERTIES PREFIX "" OUTPUT_NAME NGVR)

# ---- Tests: pure logic headers, Windows executables run under Wine by ctest ----
enable_testing()
file(GLOB NGVR_TESTS CONFIGURE_DEPENDS tests/*Tests.cpp)
foreach(t ${NGVR_TESTS})
  get_filename_component(n ${t} NAME_WE)
  add_executable(${n} ${t})
  target_include_directories(${n} PRIVATE src)
  target_compile_options(${n} PRIVATE /W4 /WX)
  add_test(NAME ${n} COMMAND ${n})
endforeach()
