add_library(rr_engine STATIC
  assets/pak.cpp
  assets/texture.cpp
  gfx/d3d9_renderer.cpp
  gfx/png.cpp
  gfx/soft_renderer.cpp
  platform/window.cpp)
target_include_directories(rr_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(rr_engine PUBLIC anvil::core user32 gdi32)
