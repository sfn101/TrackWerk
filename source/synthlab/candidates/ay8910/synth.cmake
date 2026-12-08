# AY-3-8910's build settings (studio/synths/folder_synths.cmake includes this).
if(MSVC)
    # ayumi tells its envelope's hold_top() and hold_bottom() apart by address, and both are empty: MSVC's
    # identical-code folding (/OPT:ICF, on in Release) would merge them, so a one-shot decay jumped back to full
    # at its end. Without function-level linking there are no COMDATs to fold. GCC and Clang keep the addresses.
    set_source_files_properties(${SYNTH_DIR}/ayumi_build.cpp PROPERTIES COMPILE_OPTIONS /Gy-)
endif()
