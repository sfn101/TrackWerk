# D500's build settings (studio/synths/folder_synths.cmake includes this; SYNTH_DIR is this folder).
# The engine is header-only (upstream/include/la); the samples and patches come from a file (data.cpp).
target_include_directories(pt-mutable PRIVATE ${SYNTH_DIR}/upstream/include)
