# CLAVINET's build settings (studio/synths/folder_synths.cmake includes this; SYNTH_DIR is this folder).
# ToneWerk's engine files in upstream/ compile as they are (C++17). The bank (CC BY 3.0, credited in docs/licenses)
# is content/clav.bank, a file every package ships beside the program (synth.h).
if(NOT MSVC)
    # the four-lane double vectors of hybrid_player.cpp (ToneWerk builds it with the same flag)
    set_source_files_properties(${SYNTH_DIR}/upstream/hybrid_player.cpp PROPERTIES COMPILE_OPTIONS -Wno-psabi)
endif()
