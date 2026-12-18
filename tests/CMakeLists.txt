# One test program from all tests/*.cpp. Cases with game data are skipped without it.
file(GLOB RR_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/*.h)
add_executable(roborumble_test ${RR_TEST_SOURCES} ../app/options.cpp)
target_include_directories(roborumble_test PRIVATE ../app)
target_link_libraries(roborumble_test PRIVATE rr_engine)
re_test_main(roborumble_test ROBORUMBLE PAK/BKG.PAK)
# The test runs roborumble.exe next to itself.
add_dependencies(roborumble_test roborumble)
set_target_properties(roborumble_test PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE,5.01")
