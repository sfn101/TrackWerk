# OB POLY's build settings (studio/synths/folder_synths.cmake includes this; SYNTH_DIR is this folder).
# upstream/src/OB_Engine.cpp is compiled inside pico_ob.cpp (namespace tw_obxf), not on its own: OB-Xf's global class
# names (Voice, Filter, LFO, juce::) would collide with other code.
set_source_files_properties(${SYNTH_DIR}/upstream/src/OB_Engine.cpp PROPERTIES HEADER_FILE_ONLY ON)
target_include_directories(pt-mutable PRIVATE ${SYNTH_DIR}/upstream/include)
