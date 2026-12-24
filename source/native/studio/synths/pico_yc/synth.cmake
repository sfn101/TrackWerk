# ORGAN's build settings (studio/synths/folder_synths.cmake includes this; SYNTH_DIR is this folder).
# The engine is header-only (upstream/include/yc_engine); only pico_yc.cpp includes it, and sets its two switches
# (YC_SAMPLE_RATE_HZ, YC_WAVE_TABLE) there, so nothing is defined target-wide.
target_include_directories(pt-mutable PRIVATE ${SYNTH_DIR}/upstream/include)
