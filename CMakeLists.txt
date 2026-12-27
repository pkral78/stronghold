cmake_minimum_required(VERSION 3.20)
project(Stronghold LANGUAGES C CXX)

option(STRONGHOLD_ENABLE_ADLMIDI "Enable libADLMIDI OPL3 synthesizer for XMI music" ON)
option(STRONGHOLD_BUILD_TESTS    "Build native SDL2 backend unit tests" ON)
option(STRONGHOLD_WIN32_GUI      "Build Windows executable as GUI subsystem (no console window)" OFF)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Strict warning flags applied strictly to Stronghold's own targets (never third-party deps)
set(STRONGHOLD_WARN_FLAGS -Wall -Wextra -Werror)

# --- Dependencies: SDL2 ---
find_package(SDL2 QUIET CONFIG)
if(NOT SDL2_FOUND)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SDL2_PKG REQUIRED IMPORTED_TARGET sdl2)
    set(STRONGHOLD_SDL2_TARGET PkgConfig::SDL2_PKG)
else()
    if(TARGET SDL2::SDL2main)
        set(STRONGHOLD_SDL2_TARGET SDL2::SDL2main SDL2::SDL2)
    elseif(TARGET SDL2::SDL2)
        set(STRONGHOLD_SDL2_TARGET SDL2::SDL2)
    elseif(TARGET SDL2::SDL2-static)
        set(STRONGHOLD_SDL2_TARGET SDL2::SDL2-static)
    else()
        message(FATAL_ERROR "SDL2 package found but no known SDL2 CMake target was exported.")
    endif()
endif()

# --- Optional dependency: libADLMIDI (Nuked OPL3 + native .XMI sequencer) ---
set(STRONGHOLD_ADLMIDI_TARGET "")
if(STRONGHOLD_ENABLE_ADLMIDI)
    include(FetchContent)
    set(libADLMIDI_STATIC      ON  CACHE BOOL "" FORCE)
    set(libADLMIDI_SHARED      OFF CACHE BOOL "" FORCE)
    set(WITH_MIDI_SEQUENCER    ON  CACHE BOOL "" FORCE)
    set(WITH_EMBEDDED_BANKS    ON  CACHE BOOL "" FORCE)
    set(WITH_GENADLDATA        OFF CACHE BOOL "" FORCE)
    set(USE_NUKED_EMULATOR     ON  CACHE BOOL "" FORCE)
    set(USE_DOSBOX_EMULATOR    OFF CACHE BOOL "" FORCE)
    set(USE_OPAL_EMULATOR      OFF CACHE BOOL "" FORCE)
    set(USE_JAVA_EMULATOR      OFF CACHE BOOL "" FORCE)
    set(EXAMPLE_SDL2_AUDIO     OFF CACHE BOOL "" FORCE)
    set(WITH_OLD_UTILS         OFF CACHE BOOL "" FORCE)

    FetchContent_Declare(
        libadlmidi
        GIT_REPOSITORY https://github.com/Wohlstand/libADLMIDI.git
        GIT_TAG        v1.6.2.1
        GIT_SHALLOW    TRUE
    )
    # CMake 4.x compatibility for libADLMIDI v1.5.1's older cmake_minimum_required
    set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
    FetchContent_MakeAvailable(libadlmidi)
    if(TARGET ADLMIDI_static)
        set(STRONGHOLD_ADLMIDI_TARGET ADLMIDI_static)
    elseif(TARGET ADLMIDI::ADLMIDI_static)
        set(STRONGHOLD_ADLMIDI_TARGET ADLMIDI::ADLMIDI_static)
    elseif(TARGET ADLMIDI)
        set(STRONGHOLD_ADLMIDI_TARGET ADLMIDI)
    else()
        message(FATAL_ERROR "libADLMIDI fetched but no ADLMIDI static target was found.")
    endif()
endif()

# --- Tier 1: Headless Core Engine (CORE_CPPFLAGS boundary) ---
add_library(stronghold_core STATIC
    src/core/game_engine.cpp
    src/core/rng.cpp
    src/core/data_defs.cpp
    src/core/data_files.cpp
    src/core/data_rules.cpp
    src/core/world_map.cpp
    src/core/kingdom_rules.cpp
    src/core/pathfind.cpp
    src/core/world_gen.cpp
    src/core/construction.cpp
    src/core/stronghold_place.cpp
    src/core/economy.cpp
    src/core/ai_strategy.cpp
    src/core/enemy_spawn.cpp
    src/core/seasons_victory.cpp
    src/core/save_load.cpp
    src/core/combat_rules.cpp
    src/core/adnd_rules.cpp
    src/core/battle_entities.cpp
    src/core/battle_ai.cpp
    src/core/battle_offscreen.cpp
    src/core/ability_system.cpp
    src/core/spells.cpp
    src/core/unit_mgr.cpp
    src/core/unit_commands.cpp
    src/core/sim_orders.cpp
)
target_include_directories(stronghold_core PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include/core
    ${CMAKE_CURRENT_SOURCE_DIR}/src/plat/fs
)
target_compile_options(stronghold_core PRIVATE ${STRONGHOLD_WARN_FLAGS})

# --- Tier 2: Read-Only Rendering & Asset Layer (RENDER_CPPFLAGS boundary) ---
add_library(stronghold_render OBJECT
    src/render/gfx_prim.cpp
    src/render/gfx_geom.cpp
    src/render/gfx_rle.cpp
    src/render/gfx_fli.cpp
    src/render/lbm_loader.cpp
    src/render/rgba_sprite.cpp
    src/render/sprite_blit.cpp
    src/render/font_render.cpp
    src/render/palette_fade.cpp
    src/render/resource.cpp
    src/render/asset_packer.cpp
    src/render/manifest_core.cpp
    src/render/manifest_bldg.cpp
    src/render/manifest_ui.cpp
    src/render/unit_anims.cpp
    src/render/projection.cpp
    src/render/terrain_3d_renderer.cpp
    src/render/sota_terrain_3d.cpp
    src/render/map_2d_renderer.cpp
    src/render/render_bldg.cpp
    src/render/entity_renderer.cpp
    src/render/battle_vfx_pool.cpp
    src/render/unit_fx_compositor.cpp
    src/render/hud_renderer.cpp
    src/render/game_renderer.cpp
)
target_include_directories(stronghold_render PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include/core
    ${CMAKE_CURRENT_SOURCE_DIR}/include/render
    ${CMAKE_CURRENT_SOURCE_DIR}/src/plat
    ${CMAKE_CURRENT_SOURCE_DIR}/src/plat/fs
)
target_compile_options(stronghold_render PRIVATE ${STRONGHOLD_WARN_FLAGS})

# --- Tier 3: Interactive UI & Audio (UI_CPPFLAGS boundary — no -Iinclude) ---
add_library(stronghold_ui OBJECT
    src/ui/ui_controller.cpp
    src/ui/app_boot.cpp
    src/ui/mouse_cursor.cpp
    src/ui/audio.cpp
    src/ui/config.cpp
    src/ui/msg_wait.cpp
    src/ui/cutscene_player.cpp
    src/ui/fli_player.cpp
    src/ui/combat_hud_input.cpp
    src/ui/cmd_controller.cpp
    src/ui/hud_input.cpp
    src/ui/ui_dialog.cpp
    src/ui/ui_kingdom.cpp
    src/ui/ui_menu.cpp
    src/ui/ui_unit_card.cpp
    src/ui/build_select.cpp
    src/ui/build_menu.cpp
    src/ui/highscores.cpp
    src/ui/advisor_help.cpp
    src/ui/title_demo.cpp
    src/ui/ui_inspector.cpp
)
target_include_directories(stronghold_ui PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include/core
    ${CMAKE_CURRENT_SOURCE_DIR}/include/render
    ${CMAKE_CURRENT_SOURCE_DIR}/include/ui
    ${CMAKE_CURRENT_SOURCE_DIR}/src/plat
    ${CMAKE_CURRENT_SOURCE_DIR}/src/plat/fs
)
target_compile_options(stronghold_ui PRIVATE ${STRONGHOLD_WARN_FLAGS})

# --- Native SDL2 Platform Library (Tier 3 boundary) ---
add_library(stronghold_plat_sdl2 STATIC
    src/plat/sdl2/plat_fs_sdl2.cpp
    src/plat/sdl2/plat_video_sdl2.cpp
    src/plat/sdl2/plat_input_sdl2.cpp
    src/plat/sdl2/plat_audio_sdl2.cpp
)
target_include_directories(stronghold_plat_sdl2
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src/plat/sdl2
        ${CMAKE_CURRENT_SOURCE_DIR}/src/plat
        ${CMAKE_CURRENT_SOURCE_DIR}/src/plat/fs
        ${CMAKE_CURRENT_SOURCE_DIR}/include/core
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include/ui
)
target_compile_options(stronghold_plat_sdl2 PRIVATE ${STRONGHOLD_WARN_FLAGS})
target_link_libraries(stronghold_plat_sdl2 PUBLIC ${STRONGHOLD_SDL2_TARGET})
if(STRONGHOLD_ADLMIDI_TARGET)
    target_compile_definitions(stronghold_plat_sdl2 PUBLIC STRONGHOLD_HAVE_ADLMIDI=1)
    target_link_libraries(stronghold_plat_sdl2 PUBLIC ${STRONGHOLD_ADLMIDI_TARGET})
endif()

# --- Tier 4: Native Desktop Executable ---
set(STRONGHOLD_EXE_FLAGS "")
if(WIN32 AND STRONGHOLD_WIN32_GUI)
    set(STRONGHOLD_EXE_FLAGS WIN32)
endif()

add_executable(stronghold ${STRONGHOLD_EXE_FLAGS}
    src/main.cpp
    src/plat/sdl2/native_main.cpp
    $<TARGET_OBJECTS:stronghold_render>
    $<TARGET_OBJECTS:stronghold_ui>
)
target_compile_definitions(stronghold PRIVATE
    STRONGHOLD_HOST_DRIVER=1
    STRONGHOLD_NATIVE_SDL2=1
)
target_include_directories(stronghold PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/include/core
    ${CMAKE_CURRENT_SOURCE_DIR}/include/render
    ${CMAKE_CURRENT_SOURCE_DIR}/include/ui
    ${CMAKE_CURRENT_SOURCE_DIR}/src/plat
    ${CMAKE_CURRENT_SOURCE_DIR}/src/plat/fs
)
target_compile_options(stronghold PRIVATE ${STRONGHOLD_WARN_FLAGS})
target_link_libraries(stronghold PRIVATE
    stronghold_core
    stronghold_plat_sdl2
)

if(MINGW)
    target_link_options(stronghold PRIVATE -static-libgcc -static-libstdc++ -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic)
endif()

# Stage runtime supplementary TGA assets (916 KB) alongside the built executable
add_custom_command(TARGET stronghold POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:stronghold>/PORTRAIT"
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:stronghold>/ANIM"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/portraits"
        "$<TARGET_FILE_DIR:stronghold>/PORTRAIT"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/anims"
        "$<TARGET_FILE_DIR:stronghold>/ANIM"
    COMMAND ${CMAKE_COMMAND} -E rm -rf
        "$<TARGET_FILE_DIR:stronghold>/PORTRAIT/src"
        "$<TARGET_FILE_DIR:stronghold>/ANIM/src"
    COMMENT "Staging runtime PORTRAIT/ and ANIM/ TGA assets"
)

# --- Optional Native SDL2 Backend Unit Tests ---
if(STRONGHOLD_BUILD_TESTS)
    enable_testing()
    add_executable(test_native_sdl2
        tests/test_native_sdl2.cpp
    )
    target_include_directories(test_native_sdl2 PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include/core
        ${CMAKE_CURRENT_SOURCE_DIR}/include/ui
    )
    target_compile_options(test_native_sdl2 PRIVATE ${STRONGHOLD_WARN_FLAGS})
    target_link_libraries(test_native_sdl2 PRIVATE stronghold_plat_sdl2)
    add_test(NAME test_native_sdl2 COMMAND test_native_sdl2)
endif()
