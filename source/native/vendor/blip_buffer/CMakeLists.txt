# Blip_Buffer (Shay Green, LGPL-2.1-or-later, COMMIT says which commit): band-limited step synthesis, shared by the
# folder synths built on Blargg's sound chip cores (Game Boy, NES); a synth links it from its synth.cmake
# (pt-mutable PRIVATE pt-blip).
add_library(pt-blip STATIC Blip_Buffer.cpp)
set_target_properties(pt-blip PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(pt-blip PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
if(MSVC)
    target_compile_options(pt-blip PRIVATE /fp:precise /W0)   # vendored
else()
    target_compile_options(pt-blip PRIVATE -O2 -fno-fast-math -ffp-contract=off -w)   # vendored
endif()
