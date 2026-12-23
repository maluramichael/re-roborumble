# The command line and roborumble.ini, for the launcher and the tests too.
add_library(rr_app_options STATIC options.cpp)
target_include_directories(rr_app_options PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(rr_app_options PUBLIC rr_engine)

if(WIN32)
  add_executable(roborumble WIN32 main.cpp roborumble.rc)
  target_link_libraries(roborumble PRIVATE rr_app_options shell32 winmm)
  # Subsystem version 5.01 for XP.
  set_target_properties(roborumble PROPERTIES LINK_FLAGS "/SUBSYSTEM:WINDOWS,5.01")
else()
  add_executable(roborumble main.cpp)
  target_link_libraries(roborumble PRIVATE rr_app_options)
  re_reserve_windows_names(roborumble)
endif()
