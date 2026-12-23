cmake_minimum_required(VERSION 3.20)

# Famous Biker 2: Dave Mirra Freestyle BMX 2 (Xbox, 2001), statically recompiled with
# xboxrecomp. The toolkit sits next to this folder (../xboxrecomp), and the
# game's code is lifted into src/recomp/gen/ by lift.sh from your own copy.
# That folder is never committed.

project(famous_biker_2 C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX)

set(XBOXRECOMP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../xboxrecomp" CACHE PATH
    "Path to the xboxrecomp toolkit (v0.19.0 with patches/ applied)")
add_subdirectory(${XBOXRECOMP_DIR} ${CMAKE_BINARY_DIR}/xboxrecomp)

# ── The game ────────────────────────────────────────────────────

# CONFIGURE_DEPENDS so a re-lift that adds or removes a file (an extra chunk,
# recomp_stubs_unresolved.c) is picked up without re-running cmake by hand;
# otherwise the new file is left out and shows up as unresolved externals.
file(GLOB RECOMP_GEN_SOURCES CONFIGURE_DEPENDS "src/recomp/gen/*.c")

add_executable(${PROJECT_NAME} WIN32
    src/main.c
    src/recomp_manual.c          # hand-written replacements for game functions
    src/game_check.c             # is this the supported default.xbe?
    src/game_import.c            # first-run setup from a disc image or folder
    src/xiso.c                   # Xbox disc image reader
    src/prof_sampler.c           # sampling profiler, off unless RECOMP_PROF=1
    src/gameplay.c               # the Gameplay tab in the settings menu
    src/music.c                  # every soundtrack, shuffle, song titles
    src/hud.c                    # Hide HUD
    ${RECOMP_GEN_SOURCES}
)
target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/recomp
    ${XBOXRECOMP_DIR}/include
    # recomp_types.h, which the lifted code includes: a fresh lift
    # writes none, so a build from build.bat takes the toolkit's.
    ${XBOXRECOMP_DIR}/templates/runtime
)
target_link_libraries(${PROJECT_NAME} PRIVATE
    xboxrecomp
    d3d11 dxgi dxguid xinput winmm
    bcrypt                       # SHA-1 for the game check
    dbghelp                      # crash reports name the guest function that faulted
)
if(MSVC)
    # The generated files are huge: /bigobj for their section count.
    target_compile_options(${PROJECT_NAME} PRIVATE /bigobj /MP4)
    target_link_options(${PROJECT_NAME} PRIVATE /LARGEADDRESSAWARE /MAP)
endif()

# Window title prefix and settings file name (famousbiker2.ini).
target_compile_definitions(xbox_video PRIVATE RECOMP_APP_NAME="FamousBiker2")

# FB_RELEASE is the downloadable build (tools/make_release.py): it only looks
# for the game where a player keeps it, next to the exe or a folder they
# chose, and carries no path from the machine that built it. A dev build also
# falls back to the toolkit's game_files folder.
option(FB_RELEASE "Build for a downloadable release" OFF)
if(FB_RELEASE)
    target_compile_definitions(${PROJECT_NAME} PRIVATE FB_RELEASE=1)
else()
    file(TO_NATIVE_PATH "${XBOXRECOMP_DIR}/game_files" FB_FALLBACK_GAME_DIR_NATIVE)
    string(REPLACE "\\" "\\\\" FB_FALLBACK_GAME_DIR_C "${FB_FALLBACK_GAME_DIR_NATIVE}")
    target_compile_definitions(${PROJECT_NAME} PRIVATE
        FB_FALLBACK_GAME_DIR="${FB_FALLBACK_GAME_DIR_C}")
endif()

set(FB_VERSION "dev" CACHE STRING "Version shown on the launcher")
target_compile_definitions(${PROJECT_NAME} PRIVATE FB_VERSION="${FB_VERSION}")

# The art embedded in the exe: the F10 overlay's logo, and the launcher's
# title card and corner mark. The .rc gets absolute paths so rc.exe finds
# the PNGs whatever folder it runs in.
set(FB_OVERLAY_LOGO "${CMAKE_CURRENT_SOURCE_DIR}/assets/famous-biker-2-logo.png")
set(FB_TITLE_CARD "${CMAKE_CURRENT_SOURCE_DIR}/assets/famous-biker-2-wordmark.png")
set(FB_TITLE_MARK "${CMAKE_CURRENT_SOURCE_DIR}/assets/asukaneo-mark.png")
# The exe's icon and the settings menu's theme (RECOMP_ICON, RECOMP_THEME),
# and its version in the four numbers a VERSIONINFO takes: 0.9.1-beta is
# 0,9,1,0 and "dev" is 0,0,0,0.
set(FB_ICON "${CMAKE_CURRENT_SOURCE_DIR}/assets/famous-biker-2.ico")
set(FB_THEME "${CMAKE_CURRENT_SOURCE_DIR}/assets/famous-biker-2-theme.txt")
set(FB_VERSION_RC "0,0,0,0")
if(FB_VERSION MATCHES "([0-9]+)\\.([0-9]+)\\.([0-9]+)")
    set(FB_VERSION_RC "${CMAKE_MATCH_1},${CMAKE_MATCH_2},${CMAKE_MATCH_3},0")
endif()
configure_file(src/famous_biker_2.rc.in ${CMAKE_CURRENT_BINARY_DIR}/famous_biker_2.rc @ONLY)
target_sources(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/famous_biker_2.rc)

# ── The setup ───────────────────────────────────────────────────

# fb_setup.exe sets the game up from the player's copy of Dave Mirra
# Freestyle BMX 2, plus the Aggressive Inline and BMX XXX music if they have
# those. Plain C, no toolkit: it only reads and writes files. (Adapted from
# BMX After Dark's bad_setup.)
add_executable(fb_setup WIN32
    src/setup/setup.c
    src/setup/setup_src.c
    src/setup/zaxis.c
    src/game_check.c
    src/game_import.c
    src/xiso.c
    ${CMAKE_CURRENT_BINARY_DIR}/famous_biker_2.rc
)
target_link_libraries(fb_setup PRIVATE bcrypt)
target_compile_definitions(fb_setup PRIVATE _CRT_SECURE_NO_WARNINGS)
if(MSVC)
    target_compile_options(fb_setup PRIVATE /W3)
endif()

# texture_maps.txt beside the exe: which PS2 (PCSX2) HD pack image replaces
# each texture, so the player's own packs work as they are (texture_packs.cpp
# in the toolkit; made by tools/hdpack_match.py). The release zip takes it from
# assets/ too (tools/make_release.py).
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/texture_maps.txt" "$<TARGET_FILE_DIR:${PROJECT_NAME}>/texture_maps.txt")
# hud_textures.txt beside the exe: the HUD and menu textures HUD and menu
# upscaling redraws with Super-xBR (keys only, no images; [hud1] in the
# toolkit). The release zip takes it from assets/ too.
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/hud_textures.txt" "$<TARGET_FILE_DIR:${PROJECT_NAME}>/hud_textures.txt")
