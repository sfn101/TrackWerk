# PIPE ORGAN's build settings (studio/synths/folder_synths.cmake includes this; SYNTH_DIR is this folder).
# The 15 Aeolus stop files (upstream/stops/*.ae0, unchanged) become one byte table, pipe_organ_stops.inc, in the
# build tree: pipe_organ.cpp includes it, so the stops are compiled in and nothing is read from disk.
set(_po_stops bourdon16 I_principal_8 flute8 gemshorn8 celesta harmflute8 I_principal_4 flute4 nasard I_octave_2
              tertia I_mixtur5fach I_trumpet cromhorne new_oboe_fa)   # the order of the Stop knobs
set(_po_inc "// Written by pipe_organ/synth.cmake from upstream/stops/*.ae0. Don't edit.\n")
foreach(_s ${_po_stops})
    set(_f ${SYNTH_DIR}/upstream/stops/${_s}.ae0)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_f})
    file(READ ${_f} _hex HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _hex "${_hex}")
    string(APPEND _po_inc "{${_hex}},\n")
endforeach()
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/pipe_organ_gen/stops.tmp "${_po_inc}")
configure_file(${CMAKE_CURRENT_BINARY_DIR}/pipe_organ_gen/stops.tmp
               ${CMAKE_CURRENT_BINARY_DIR}/pipe_organ_gen/pipe_organ_stops.inc COPYONLY)   # touched only when it changes
target_include_directories(pt-mutable PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/pipe_organ_gen)
