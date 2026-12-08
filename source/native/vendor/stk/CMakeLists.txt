# STK, the Synthesis ToolKit (Perry R. Cook and Gary P. Scavone, MIT-style licence, COMMIT says which commit): the
# physical models shared by the folder synths built on it (sax, clarinet, flute, brass, bars, sitar, mandolin, Wurlitzer,
# shakers, guitar); a synth links it from its synth.cmake (pt-mutable PRIVATE pt-stk).
file(GLOB PT_STK_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
add_library(pt-stk STATIC ${PT_STK_SOURCES})
set_target_properties(pt-stk PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(pt-stk PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
# TW_STK: TrackWerk's marked changes (compiled-in rawwaves, a random generator per object); public, as they change
# class layouts the synths see.
target_compile_definitions(pt-stk PUBLIC TW_STK)
if(MSVC)
    target_compile_options(pt-stk PRIVATE /fp:precise /W0)   # vendored
else()
    target_compile_options(pt-stk PRIVATE -O2 -fno-fast-math -ffp-contract=off -w)   # vendored
endif()
