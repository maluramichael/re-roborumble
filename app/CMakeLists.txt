# The command line, roborumble.ini and what the program does with them alone, for the launcher and the tests too.
add_library(rr_app_options STATIC options.cpp performance.cpp)
target_include_directories(rr_app_options PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(rr_app_options PUBLIC rr_engine)

# The autopilot of the campaign and the recording of its run, for the program and the tests.
add_library(rr_showcase STATIC pilot/campaign.cpp pilot/missions.cpp pilot/terraflux.cpp
            pilot/terraflux_1.cpp pilot/terraflux_3.cpp pilot/terraflux_4.cpp pilot/terraflux_5.cpp
            pilot/terraflux_6.cpp pilot/terraflux_7.cpp pilot/terraflux_8.cpp showcase.cpp)
target_include_directories(rr_showcase PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(rr_showcase PUBLIC rr_engine anvil::core)

if(WIN32)
  add_executable(roborumble WIN32 main.cpp roborumble.rc)
  target_link_libraries(roborumble PRIVATE rr_app_options rr_showcase shell32 winmm)
  # Subsystem version 5.01 for XP.
  set_target_properties(roborumble PROPERTIES LINK_FLAGS "/SUBSYSTEM:WINDOWS,5.01")
else()
  add_executable(roborumble main.cpp)
  target_link_libraries(roborumble PRIVATE rr_app_options rr_showcase)
  re_reserve_windows_names(roborumble)
endif()
target_compile_definitions(roborumble PRIVATE ROBORUMBLE_VERSION="${ROBORUMBLE_VERSION}")
