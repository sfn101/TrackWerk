# CLAVINET's build settings (studio/synths/folder_synths.cmake includes this; SYNTH_DIR is this folder).
# ToneWerk's engine files in upstream/ compile as they are (C++17). The bank (bank/clav.bank, CC BY 3.0, credited
# in docs/licenses) is compiled in, as 64-bit words (every target is little-endian), so nothing is read from disk.
set(_clav_bank ${SYNTH_DIR}/bank/clav.bank)
set(_clav_inc ${CMAKE_CURRENT_BINARY_DIR}/clavinet_gen/clavinet_bank.inc)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_clav_bank})
if(NOT EXISTS ${_clav_inc} OR ${_clav_bank} IS_NEWER_THAN ${_clav_inc})   # 10 MB: converted only when it changes
    file(READ ${_clav_bank} _hex HEX)
    string(REPEAT "([0-9a-f][0-9a-f])" 8 _word)
    string(REGEX REPLACE "${_word}" "0x\\8\\7\\6\\5\\4\\3\\2\\1,\n" _hex "${_hex}")
    file(WRITE ${_clav_inc} "${_hex}")
endif()
target_include_directories(pt-mutable PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/clavinet_gen)
if(NOT MSVC)
    # the four-lane double vectors of hybrid_player.cpp (ToneWerk builds it with the same flag)
    set_source_files_properties(${SYNTH_DIR}/upstream/hybrid_player.cpp PROPERTIES COMPILE_OPTIONS -Wno-psabi)
endif()
