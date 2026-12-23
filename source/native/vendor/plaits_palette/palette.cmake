# Plaits Palette engines (core): a synth folder's synth.cmake includes this and calls
#   pt_palette_engine(<the folder's engine .cpp>)
# for the one .cpp that compiles its Palette engine. That file finds the engine in the folder's upstream/, the
# Palette helpers in this folder (wave_scroll.h, extended_tzfm.h, a build_config.h stand-in), and everything else
# in stock Plaits (vendor/mutable): no stock file is copied or changed.
set(PT_PALETTE_ROOT ${CMAKE_CURRENT_LIST_DIR})

function(pt_palette_engine source)
    get_filename_component(_dir ${source} DIRECTORY)
    set_source_files_properties(${source} PROPERTIES INCLUDE_DIRECTORIES "${PT_PALETTE_ROOT};${_dir}/upstream")
endfunction()
