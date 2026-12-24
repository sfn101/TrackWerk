# synthlab.exe: the fork's synth test bench (specs/synth-lab.md). Windows only, never shipped.
# Added by shell/CMakeLists.txt when PT_SYNTH_LAB is ON, so it shares that tree's SDL2 and pt-ui.

include(FetchContent)
# Dear ImGui (MIT). It has no CMakeLists, so MakeAvailable only downloads it.
FetchContent_Declare(imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG        v1.91.6
        GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(imgui)

set(PT_SHELL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../shell")
# Its own icon (make-icon.py), so the Lab never looks like the app; the app's manifest and version.
set(LAB_ICON "${CMAKE_CURRENT_SOURCE_DIR}/SynthLab.ico")
configure_file(synthlab.rc.in "${CMAKE_CURRENT_BINARY_DIR}/synthlab.rc" @ONLY)

add_executable(synthlab
        main.cpp
        accordion.cpp
        lab_settings.cpp
        midi_file.cpp
        builtin_sounds.cpp
        roms.cpp
        roms_import.cpp
        showroom.cpp
        "${imgui_SOURCE_DIR}/imgui.cpp"
        "${imgui_SOURCE_DIR}/imgui_draw.cpp"
        "${imgui_SOURCE_DIR}/imgui_tables.cpp"
        "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
        "${imgui_SOURCE_DIR}/backends/imgui_impl_sdl2.cpp"
        "${imgui_SOURCE_DIR}/backends/imgui_impl_sdlrenderer2.cpp"
        "${PT_SHELL_DIR}/sdl/sdl-audio-engine.cpp"
        "${PT_SHELL_DIR}/skin/assets.cpp"
        "${PT_SHELL_DIR}/midi/midi-in-base.cpp"
        "${PT_SHELL_DIR}/windows/midi-in-winmm.cpp"
        "${CMAKE_CURRENT_BINARY_DIR}/synthlab.rc"
)
target_include_directories(synthlab PRIVATE
        "${imgui_SOURCE_DIR}" "${imgui_SOURCE_DIR}/backends" "${PT_SHELL_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/../native/vendor/mutable")   # stmlib's Random, reset by --cores
target_link_libraries(synthlab PRIVATE pt-ui winmm comdlg32 psapi)
# The checkout's source folder: the "Move into the app" button moves synth folders inside it.
target_compile_definitions(synthlab PRIVATE PT_SOURCE_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/..")
if(TARGET SDL2::SDL2-static)
    target_link_libraries(synthlab PRIVATE SDL2::SDL2-static)
else()
    target_link_libraries(synthlab PRIVATE SDL2::SDL2)
endif()
# The same float rules as the app, so the Lab sounds exactly as TrackWerk does (CLAUDE.md).
if(MSVC)
    target_compile_options(synthlab PRIVATE /fp:precise /utf-8)
    target_link_options(synthlab PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup /MANIFEST:NO)
else()
    target_compile_options(synthlab PRIVATE -fno-fast-math -ffp-contract=off)
    target_link_options(synthlab PRIVATE -mwindows)
endif()

# CLAVINET's sound bank, read beside the program as in the app.
add_custom_command(TARGET synthlab POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:synthlab>/content"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/../content/clav.bank"
                "$<TARGET_FILE_DIR:synthlab>/content/clav.bank")
