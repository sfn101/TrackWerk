# VECTOR's build settings (studio/synths/folder_synths.cmake includes this; SYNTH_DIR is this folder).
# The engine lives in namespace provs; upstream/include/provs/gen is upstream's generated data, kept (upstream/COMMIT).
target_include_directories(pt-mutable PRIVATE ${SYNTH_DIR}/upstream/include)
