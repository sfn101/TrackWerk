# SOLINA's build settings (studio/synths/folder_synths.cmake includes this; SYNTH_DIR is this folder).
# SOLINA_HOST_BUILD: the engine without the RP2350's audio_subsystem.h. SM_NO_PHASER: the Behringer phaser, an
# effect the instrument rack covers, is skipped (the engine's own switch).
target_include_directories(pt-mutable PRIVATE ${SYNTH_DIR}/upstream/include)
target_compile_definitions(pt-mutable PRIVATE SOLINA_HOST_BUILD SM_NO_PHASER=1)
