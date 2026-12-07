# ymfm (Aaron Giles, BSD-3, COMMIT says which commit): the Yamaha FM chip cores. A core library for the folder
# synths that emulate those chips; a synth links it from its synth.cmake (pt-mutable PRIVATE pt-ymfm).
add_library(pt-ymfm STATIC ymfm_adpcm.cpp ymfm_ssg.cpp ymfm_pcm.cpp ymfm_opn.cpp ymfm_opm.cpp ymfm_opl.cpp)
set_target_properties(pt-ymfm PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(pt-ymfm PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
if(MSVC)
    target_compile_options(pt-ymfm PRIVATE /fp:precise /W0)   # vendored
else()
    target_compile_options(pt-ymfm PRIVATE -O2 -fno-fast-math -ffp-contract=off -w)   # vendored
endif()
