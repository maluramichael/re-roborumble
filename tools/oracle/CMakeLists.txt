# The oracle: runs the original unattended (docs/oracle.md). Not part of the engine.
# A tool for the developer's machine only: it never runs on XP, the guard needs the Vista audio session interfaces.
set_property(DIRECTORY PROPERTY COMPILE_DEFINITIONS WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS
                                                    _WIN32_WINNT=0x0601 WINVER=0x0601)

add_library(oracle_ddraw SHARED ddraw.cpp ddraw.def ${PROJECT_SOURCE_DIR}/engine/gfx/png.cpp
  ${PROJECT_SOURCE_DIR}/engine/platform/files_win32.cpp)
set_target_properties(oracle_ddraw PROPERTIES OUTPUT_NAME DDRAW)
target_include_directories(oracle_ddraw PRIVATE ${PROJECT_SOURCE_DIR}/engine)
target_link_libraries(oracle_ddraw PRIVATE user32 winmm)

add_executable(oracle_runner runner.cpp)
# ksmedia.h of the XP SDK (through audiopolicy.h) has empty typedefs.
target_compile_options(oracle_runner PRIVATE /wd4091)
target_link_libraries(oracle_runner PRIVATE user32 ole32 advapi32)

# Takes the place of the game to prove that the guard fires (tools/test_oracle_guard.py).
add_executable(oracle_probe probe.cpp)
target_link_libraries(oracle_probe PRIVATE user32)
