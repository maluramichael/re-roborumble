# Own engine for Robo Rumble. Windows XP and later: uv run --no-project python -I tools/build.py. macOS: sh tools/build-mac.sh
# (docs/macos.md).
cmake_minimum_required(VERSION 3.20)
project(roborumble VERSION 0.1.0 LANGUAGES C CXX)
include(cmake/Version.cmake)
re_version(roborumble)  # ROBORUMBLE_VERSION: the tag of HEAD, else dev-<commit>
if(WIN32)
  enable_language(RC)
endif()

# RE_CHECK: check builds of tools/check.py (Ninja, v143), see cmake/ReCheck.cmake.
if(WIN32 AND NOT RE_CHECK AND (NOT CMAKE_GENERATOR_TOOLSET STREQUAL "v141_xp" OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4))
  message(FATAL_ERROR "Configure with -A Win32 -T v141_xp only (tools/build.py)")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(WIN32)
  # Static runtime: XP has no matching VC runtime.
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  add_compile_options(/utf-8 /EHsc /Zc:threadSafeInit- /Zc:__cplusplus)
  add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0501 WINVER=0x0501 _CRT_SECURE_NO_WARNINGS)
  include(cmake/ReCheck.cmake)
else()
  # No fused multiply-add: floating point must come out as under MSVC, else the simulation drifts apart.
  add_compile_options(-ffp-contract=off)
endif()

# Shared code of the re-* projects, always a fixed tag.
include(FetchContent)
FetchContent_Declare(anvil GIT_REPOSITORY https://github.com/maluramichael/anvil.git GIT_TAG v0.55.1)
set(ANVIL_BUILD_TESTS OFF)
if(NOT WIN32)
  set(ANVIL_SDL ON)
endif()
FetchContent_MakeAvailable(anvil)

add_subdirectory(third_party/stb_vorbis)

# Warnings as errors for our own code only (anvil sets its own).
if(WIN32)
  add_compile_options(/W4 /WX)
else()
  add_compile_options(-Wall -Wextra -Werror -Wno-missing-field-initializers)
endif()
set(RE_ALLOW_INT_TO_FLOAT ON)  # many places in arithmetic, MSVC accepts them
include(cmake/ReWarnings.cmake)

add_subdirectory(engine)
add_subdirectory(app)
add_subdirectory(launcher)
if(WIN32)
  add_subdirectory(setup)
endif()
add_subdirectory(tests)

# The oracle tool (runs the original), not part of the engine.
if(WIN32)
  add_subdirectory(tools/oracle)
endif()
