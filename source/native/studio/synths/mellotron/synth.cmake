# MELLOTRON's build settings (studio/synths/folder_synths.cmake includes this; SYNTH_DIR is this folder).
# The tapes come from a file (tapes.cpp); each TrackWerk voice plays one key, so a few engine voices are
# enough: a key between two tracks uses two, and a re-struck key fades its last one out.
target_include_directories(pt-mutable PRIVATE ${SYNTH_DIR}/upstream/include)
target_compile_definitions(pt-mutable PRIVATE TRACKWERK_MELLO_TAPES_FILE MELLO_MAX_VOICES=4)
