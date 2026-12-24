# ANALOG CLAP's build settings (studio/synths/folder_synths.cmake includes this; SYNTH_DIR is this folder).
include(${MI_ROOT}/../plaits_palette/palette.cmake)
pt_palette_engine(${SYNTH_DIR}/engine.cpp)
