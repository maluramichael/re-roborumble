# Where the game is, for the launcher and the setup.
add_library(rr_game_folder STATIC game_folder.cpp)
target_include_directories(rr_game_folder PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(rr_game_folder PUBLIC rr_engine anvil::launcher)

# The launcher: the one of anvil with the controls of this game, as a library so that the tests have it.
add_library(rr_launcher_model STATIC roborumble_launcher.cpp)
target_include_directories(rr_launcher_model PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(rr_launcher_model PRIVATE ROBORUMBLE_VERSION="${ROBORUMBLE_VERSION}")
target_link_libraries(rr_launcher_model PUBLIC anvil::launcher_ui rr_app_options rr_engine rr_game_folder)
anvil_embed(rr_launcher_model roborumble_title art/title.png)
anvil_embed(rr_launcher_model roborumble_lettering art/lettering.png)
anvil_embed(rr_launcher_model roborumble_icon art/icon.png)
anvil_embed(rr_launcher_model roborumble_spine art/spine.png)

if(WIN32)
  add_executable(roborumble_launcher WIN32 main.cpp launcher.rc)
  # Subsystem version 5.01 for XP.
  set_target_properties(roborumble_launcher PROPERTIES LINK_FLAGS "/SUBSYSTEM:WINDOWS,5.01")
else()
  add_executable(roborumble_launcher main.cpp)
  re_reserve_windows_names(roborumble_launcher)
endif()
set_target_properties(roborumble_launcher PROPERTIES OUTPUT_NAME re-roborumble-launcher)
target_link_libraries(roborumble_launcher PRIVATE rr_launcher_model)
if(NOT WIN32)
  # The licence of the launcher's fonts, for the archive of tools/linux_package.py (tools/build.py copies it on Windows).
  configure_file(${anvil_SOURCE_DIR}/third_party/archivo/OFL.txt ${CMAKE_BINARY_DIR}/OFL-Archivo.txt COPYONLY)
endif()
