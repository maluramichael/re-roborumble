add_library(rr_engine STATIC
  assets/avi.cpp
  assets/font.cpp
  assets/indeo5.cpp
  assets/map.cpp
  assets/mesh.cpp
  assets/pak.cpp
  assets/picture.cpp
  assets/texture.cpp
  game/ai.cpp
  game/backdrop.cpp
  game/combat.cpp
  game/command.cpp
  game/credits.cpp
  game/dialog.cpp
  game/effects.cpp
  game/films.cpp
  game/game.cpp
  game/gates.cpp
  game/grid.cpp
  game/hazards.cpp
  game/hearing.cpp
  game/internal_menu.cpp
  game/light.cpp
  game/menu.cpp
  game/menu_options.cpp
  game/mission_keys.cpp
  game/modern_controls.cpp
  game/robot_shadows.cpp
  game/screenshot.cpp
  game/bandit.cpp
  game/minimap.cpp
  game/snow.cpp
  game/soundscape.cpp
  game/storm_drain.cpp
  game/speakers.cpp
  game/mission.cpp
  game/mission_sounds.cpp
  game/path.cpp
  game/preview.cpp
  game/rain.cpp
  game/report.cpp
  game/save.cpp
  game/shop.cpp
  game/taran.cpp
  game/terraflux.cpp
  game/terraflux_1.cpp
  game/terraflux_2.cpp
  game/terraflux_3.cpp
  game/terraflux_4.cpp
  game/terraflux_5.cpp
  game/terraflux_6.cpp
  game/terraflux_7.cpp
  game/world.cpp
  gfx/half_texture.cpp
  gfx/soft_renderer.cpp
  platform/game_window.cpp
  platform/mixer.cpp
  platform/music.cpp
  platform/sound.cpp)
if(WIN32)
  target_sources(rr_engine PRIVATE gfx/d3d9_overlay.cpp gfx/d3d9_renderer.cpp)
  target_link_libraries(rr_engine PUBLIC user32 gdi32 anvil::win32)
else()
  target_sources(rr_engine PRIVATE gfx/gl_overlay.cpp gfx/gl_renderer.cpp)
  target_link_libraries(rr_engine PUBLIC anvil::sdl)
endif()
target_include_directories(rr_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(rr_engine PUBLIC anvil::core PRIVATE anvil::vorbis)
