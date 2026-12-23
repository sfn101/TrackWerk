# MD MINI's build settings (studio/synths/folder_synths.cmake includes this; SYNTH_DIR is this folder).
target_include_directories(pt-mutable PRIVATE ${SYNTH_DIR}/upstream/include)
target_compile_definitions(pt-mutable PRIVATE MOOG_HOST_BUILD)
