# re-roborumble-setup.exe on anvil::setup (docs/setup.md of anvil), Windows only. NAME is kInstallName of
# launcher/game_folder.h: the launcher reads the Apps entry of that name.
anvil_add_setup(rr_setup NAME re-roborumble VERSION ${PROJECT_VERSION}
  ENGINE roborumble ENGINE_NAME roborumble.exe
  LAUNCHER roborumble_launcher LAUNCHER_NAME re-roborumble-launcher.exe
  FILES "${CMAKE_SOURCE_DIR}/LICENSE=LICENSE.txt" "${CMAKE_SOURCE_DIR}/NOTICE=NOTICE.txt"
    "${CMAKE_SOURCE_DIR}/THIRD_PARTY.md=THIRD_PARTY.txt"
    "${anvil_SOURCE_DIR}/third_party/archivo/OFL.txt=OFL-Archivo.txt"
  ICON "${CMAKE_SOURCE_DIR}/app/roborumble.ico" SOURCES main.cpp)
target_link_libraries(rr_setup PRIVATE rr_game_folder)
