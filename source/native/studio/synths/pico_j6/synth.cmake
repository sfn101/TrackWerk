# JUNO-60's build settings (studio/synths/folder_synths.cmake includes this; SYNTH_DIR is this folder).
# JUNO_HOST_BUILD: the engine without the RP2350's audio_subsystem.h.
target_include_directories(pt-mutable PRIVATE ${SYNTH_DIR}/upstream/include)
target_compile_definitions(pt-mutable PRIVATE JUNO_HOST_BUILD)
