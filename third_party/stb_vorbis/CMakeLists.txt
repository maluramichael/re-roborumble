# stb_vorbis.c unchanged from github.com/nothings/stb (public domain / MIT, see THIRD_PARTY.md). Decodes Ogg Vorbis from memory.
add_library(stb_vorbis STATIC stb_vorbis.c)
target_include_directories(stb_vorbis PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# No stdio (the engine reads files itself) and no push data interface.
target_compile_definitions(stb_vorbis PUBLIC STB_VORBIS_NO_STDIO STB_VORBIS_NO_PUSHDATA_API)
target_compile_options(stb_vorbis PRIVATE $<IF:$<BOOL:${MSVC}>,/W0,-w>)
