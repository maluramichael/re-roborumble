# One test program from all tests/*.cpp. Cases with game data are skipped without it.
file(GLOB RR_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/*.h)
if(WIN32)
  list(FILTER RR_TEST_SOURCES EXCLUDE REGEX "/platform_posix\\.cpp$")
else()
  list(FILTER RR_TEST_SOURCES EXCLUDE REGEX "/platform_win32\\.cpp$")
endif()
add_executable(roborumble_test ${RR_TEST_SOURCES})
target_link_libraries(roborumble_test PRIVATE rr_launcher_model rr_showcase)
# The launcher test reads which switches and settings the engine has from its sources.
target_compile_definitions(roborumble_test PRIVATE RR_SOURCE="${PROJECT_SOURCE_DIR}")
re_test_main(roborumble_test ROBORUMBLE PAK/BKG.PAK)
# The test runs roborumble.exe and the launcher next to itself.
add_dependencies(roborumble_test roborumble roborumble_launcher)
if(WIN32)
  set_target_properties(roborumble_test PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE,5.01")
endif()
