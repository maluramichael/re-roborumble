add_executable(roborumble WIN32 main.cpp options.cpp roborumble.rc)
target_link_libraries(roborumble PRIVATE rr_engine shell32 winmm)
# Subsystem version 5.01 for XP.
set_target_properties(roborumble PROPERTIES LINK_FLAGS "/SUBSYSTEM:WINDOWS,5.01")
