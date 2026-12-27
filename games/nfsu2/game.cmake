# SPDX-License-Identifier: MIT
# NFS Underground 2 (Xbox, USA): what engine/CMakeLists.txt builds for -DGAME=nfsu2.
# The step lock is the game's own (steplock.c): it paces the title's frame time, not a QueryPerformanceCounter timer as
# engine/src/common/steplock.c does.
set(GAME_TARGET nfsu2_recomp)
set(GAME_PREFIX NFSU2)
set(GAME_HOOKS_SRC ${GAME_DIR}/hooks.c)
set(GAME_SOURCES
    ${GAME_HOOKS_SRC}
    ${GAME_DIR}/game.c
    ${GAME_DIR}/host.c
    ${GAME_DIR}/logic.c
    ${GAME_DIR}/options_game.c
    ${GAME_DIR}/steplock.c
    ${GAME_DIR}/pause_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/common/boot.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/common/diag.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/xdk/xdk_hooks.c
)
set(GAME_OPTIONS_SRC ${GAME_DIR}/options.cpp)
set(GAME_PAD_SRC ${CMAKE_CURRENT_SOURCE_DIR}/src/common/xbox_pad.cpp)
# The highest Resolution Scale step that held a steady frame rate in the proof race on an M1 Pro (docs/settings-audit-nfsu2.md,
# "Resolution Scale cap"): the first start never picks more. 0 = no cap.
set(GAME_SCALE_SMOOTH_MAX 6)

# The game's pad report against the code before the settings menu, and the keys by their place on the keyboard.
function(game_tests)
    add_executable(nfsu2_pad_test ${GAME_DIR}/tests/pad_test.cpp ${GAME_PAD_SRC} ${GAME_OPTIONS_SRC} ${OVERLAY_CORE_SOURCES})
    target_include_directories(nfsu2_pad_test PRIVATE ${OVERLAY_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/src
                               ${XBOXRECOMP_DIR}/src ${XBOXRECOMP_DIR}/src/input)
    add_test(NAME nfsu2_pad COMMAND nfsu2_pad_test)
    add_executable(nfsu2_key_test ${GAME_DIR}/tests/key_test.cpp ${GAME_OPTIONS_SRC} ${OVERLAY_CORE_SOURCES}
                   ${OVERLAY_DIR}/sdl/overlay_sdl2.cpp)
    target_include_directories(nfsu2_key_test PRIVATE ${OVERLAY_DIR})
    target_link_libraries(nfsu2_key_test PRIVATE SDL2::SDL2)
    add_test(NAME nfsu2_key COMMAND nfsu2_key_test)
    foreach(t nfsu2_pad_test nfsu2_key_test)
        target_compile_definitions(${t} PRIVATE OVERLAY_PREFIX="NFSU2")
        target_compile_features(${t} PRIVATE cxx_std_17)
    endforeach()
endfunction()
