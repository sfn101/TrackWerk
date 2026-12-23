# OPEN303's build settings (studio/synths/folder_synths.cmake includes this; SYNTH_DIR is this folder).
# Open303's .cpp files are compiled inside open303.cpp (namespace tw_open303, out of the other synths' way), not on
# their own: on their own their exp2 clashes with <cmath> and their global names with everything else.
file(GLOB _open303_upstream ${SYNTH_DIR}/upstream/*.cpp)
set_source_files_properties(${_open303_upstream} PROPERTIES HEADER_FILE_ONLY ON)
