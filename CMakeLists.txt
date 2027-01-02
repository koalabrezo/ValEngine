cmake_minimum_required(VERSION 3.24)
project(ValEngine CXX RC)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
  add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/W4> $<$<COMPILE_LANGUAGE:CXX>:/utf-8> $<$<COMPILE_LANGUAGE:CXX>:/permissive->)
endif()

set(IMGUI third_party/imgui)
add_library(imgui STATIC
  ${IMGUI}/imgui.cpp ${IMGUI}/imgui_draw.cpp ${IMGUI}/imgui_tables.cpp ${IMGUI}/imgui_widgets.cpp
  ${IMGUI}/backends/imgui_impl_win32.cpp ${IMGUI}/backends/imgui_impl_dx11.cpp)
target_include_directories(imgui PUBLIC ${IMGUI} ${IMGUI}/backends)

# The versions of what is read from the game go inside the application.
file(READ data_versions.txt DATA_VERSIONS)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS data_versions.txt)
configure_file(src/engine/core/data_versions_text.h.in generated/data_versions_text.h @ONLY)

# The language of the mods, without what opens files and programs (io, os, package, debug). As C++, its errors release what is in the way.
file(GLOB LUA third_party/lua/*.c)
set_source_files_properties(${LUA} PROPERTIES LANGUAGE CXX)
add_library(lua STATIC ${LUA})
target_include_directories(lua PUBLIC third_party/lua)
if(MSVC)
  target_compile_options(lua PRIVATE /W0 "/FI${CMAKE_SOURCE_DIR}/src/game/mods/lua_errors.h")
endif()

# Rules without video or sound: everything here is tested without opening a window.
add_library(val_rules STATIC
  src/engine/assets/panes.cpp
  src/engine/audio/ambisonics.cpp
  src/engine/core/data_versions.cpp
  src/engine/core/safe_file.cpp
  src/engine/physics/collision.cpp
  src/engine/render/air_light.cpp
  src/engine/render/occlusion.cpp
  src/engine/render/skin_points.cpp
  src/game/abilities/ability_kit.cpp
  src/game/abilities/jett.cpp
  src/game/abilities/omen.cpp
  src/game/abilities/raze.cpp src/game/abilities/phoenix.cpp src/game/abilities/reyna.cpp src/game/abilities/sage.cpp src/game/abilities/brimstone.cpp src/game/abilities/viper.cpp src/game/abilities/killjoy.cpp src/game/abilities/cypher.cpp src/game/abilities/breach.cpp src/game/abilities/skye.cpp src/game/abilities/kayo.cpp src/game/abilities/fade.cpp src/game/abilities/chamber.cpp src/game/abilities/gekko.cpp src/game/abilities/harbor.cpp src/game/abilities/astra.cpp src/game/abilities/clove.cpp src/game/abilities/yoru.cpp src/game/abilities/neon.cpp src/game/abilities/iso.cpp src/game/abilities/tejo.cpp src/game/abilities/hush.cpp src/game/abilities/vyse.cpp src/game/abilities/waylay.cpp src/game/abilities/veto.cpp src/game/abilities/miks.cpp src/game/abilities/deadlock.cpp
    src/game/abilities/sova.cpp
    src/game/abilities/practice_effects.cpp
  src/game/bots/bot_pose.cpp
  src/game/bots/bots.cpp
  src/game/drills/attack_drill.cpp
  src/game/drills/custom_duel.cpp
  src/game/drills/awareness.cpp
  src/game/deathmatch/deathmatch.cpp
  src/game/deathmatch/senses.cpp
  src/game/drills/defense_drill.cpp
  src/game/drills/drill_code.cpp
  src/game/drills/drill_plan.cpp
  src/game/drills/instincts.cpp
  src/game/drills/spike_routes.cpp
  src/game/drills/walker.cpp
  src/game/maps/map_parts.cpp
  src/game/maps/map_use.cpp
  src/game/maps/portals.cpp
  src/engine/physics/rope.cpp
  src/game/maps/ways.cpp
  src/game/mods/mod_file.cpp
  src/game/mods/mod_mesh.cpp
  src/game/mods/mod_script.cpp
  src/game/modes/narration.cpp
  src/game/player/footsteps.cpp
  src/game/player/movement.cpp
  src/game/rhythm/auto_map.cpp
  src/game/rhythm/beatmap.cpp
  src/game/rhythm/rhythm_game.cpp
  src/game/rhythm/spectrum.cpp
  src/game/settings/keys.cpp
  src/game/spike/spike.cpp
  src/game/mods/map_props.cpp
  src/game/mods/mod_lists.cpp
  src/game/settings/settings.cpp
  src/game/settings/valorant_config.cpp
  src/game/ui/chat_log.cpp
  src/game/ui/language.cpp
  src/game/ui/crosshair.cpp
  src/game/ui/shooting_error.cpp
  src/game/weapons/penetration.cpp
  src/game/weapons/recoil.cpp
  src/game/weapons/weapon_stats.cpp)
target_include_directories(val_rules PUBLIC src PRIVATE "${CMAKE_BINARY_DIR}/generated")
target_link_libraries(val_rules PUBLIC user32 PRIVATE lua)

# Video, sound and files. Knows nothing about weapons, bots or modes.
add_library(val_engine STATIC
  src/engine/assets/map_file.cpp
  src/engine/assets/picture.cpp
  src/engine/audio/effects.cpp
  src/engine/audio/sound.cpp
  src/engine/core/bytes.cpp
  src/engine/core/chunks.cpp
  src/engine/render/gpu_timer.cpp
  src/engine/render/model.cpp
  src/engine/render/model_points.cpp
  src/engine/render/paint.cpp
  src/engine/render/renderer.cpp
  src/engine/render/scene.cpp
  src/engine/render/shader.cpp
  src/engine/render/screen.cpp
  src/engine/render/glass.cpp
  src/engine/render/sign.cpp
  src/engine/render/ball_paint.cpp
  src/engine/video/video_player.cpp)
target_include_directories(val_engine PRIVATE ${IMGUI})
target_compile_definitions(val_engine PUBLIC UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
set(XAUDIO_LIBRARY xaudio2)
if(MINGW)
  set(XAUDIO_LIBRARY xaudio2_9)
endif()
target_link_libraries(val_engine PUBLIC val_rules gdi32 d3d11 dxgi d3dcompiler ${XAUDIO_LIBRARY} ole32 oleaut32 cabinet mfplat mfuuid mfreadwrite windowscodecs)

# Weapons, bots, levels and modes on top of the engine.
add_library(val_game STATIC
  src/game/audio/narrator.cpp
  src/game/audio/ambience.cpp
  src/game/audio/surface_sounds.cpp
  src/game/abilities/ability_view.cpp
  src/game/bots/agent_pool.cpp
  src/game/bots/bot_renderer.cpp
  src/game/deathmatch/deathmatch_view.cpp
  src/game/spike/spike_view.cpp
  src/game/maps/level.cpp
  src/game/mods/mesh_view.cpp
  src/game/mods/piece_view.cpp
  src/game/modes/game_mode.cpp
  src/game/ui/countdown.cpp
  src/game/ui/kill_banner.cpp
  src/game/weapons/hands.cpp
  src/game/weapons/impacts.cpp
  src/game/weapons/particles.cpp
  src/game/weapons/particles_draw.cpp
  src/game/weapons/skins.cpp
  src/game/weapons/weapon.cpp
  src/game/weapons/weapon_display.cpp
  src/game/weapons/weapon_draw.cpp
  src/game/weapons/weapon_effects.cpp
  src/game/weapons/weapon_fire.cpp
  src/game/weapons/weapon_held.cpp
  src/game/weapons/weapon_load.cpp
  src/game/weapons/weapon_pose.cpp)
target_link_libraries(val_game PUBLIC val_engine)

# New versions: asked for and downloaded by the game, put in their place by the launcher.
add_library(val_update STATIC src/update/download.cpp src/update/package.cpp src/update/updater.cpp)
add_library(val_install STATIC src/update/install.cpp)
foreach(name val_update val_install)
  target_include_directories(${name} PUBLIC src)
  target_compile_definitions(${name} PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
endforeach()
target_link_libraries(val_update PUBLIC winhttp bcrypt)

add_executable(ValEngine WIN32
  src/app/abilities.cpp
  src/app/app.cpp
  src/app/loading.cpp
  src/app/chat.cpp
  src/app/combat.cpp
  src/app/crosshair_view.cpp
  src/app/deathmatch_play.cpp
  src/app/drawing.cpp
  src/app/drills/drill_editor.cpp
  src/app/drills/custom_duel_editor.cpp
  src/app/drills/custom_duel_editor_view.cpp
  src/app/drills/custom_duel_menu.cpp
  src/app/drills/drill_editor_view.cpp
  src/app/drills/drills_tab.cpp
  src/app/file_picker.cpp
  src/app/bot_orders.cpp
  src/app/mod_bridge.cpp
  src/app/mod_points.cpp
  src/app/mods.cpp
  src/app/game_hud/abilities_hud.cpp
  src/app/game_hud/chat_hud.cpp
  src/app/game_hud/free_for_all_hud.cpp
  src/app/game_hud/game_hud.cpp
  src/app/game_hud/hud_art.cpp
  src/app/game_hud/key_icon.cpp
  src/app/game_hud/match_hud.cpp
  src/app/game_hud/prompts.cpp
  src/app/game_hud/round_hud.cpp
  src/app/hud.cpp
  src/app/hud_style.cpp
  src/app/loadout.cpp
  src/app/menu/buy_menu.cpp
  src/app/menu/collection.cpp
  src/app/menu/crosshair_tab.cpp
  src/app/menu/main_menu.cpp
  src/app/menu/menu_kit.cpp
  src/app/menu/mods_page.cpp
  src/app/menu/pause_menu.cpp
  src/app/menu/settings_tabs.cpp
  src/app/menu/showcase.cpp
  src/app/menu/skin_pictures.cpp
  src/app/map_parts.cpp
  src/app/portals.cpp
  src/app/ropes.cpp
  src/app/map_reads.cpp
  src/app/spike_play.cpp
  src/app/main.cpp
  src/app/narration.cpp
  src/app/options.cpp
  src/app/refresher.cpp
  src/app/rhythm/hit_sounds.cpp
  src/app/rhythm/rhythm_editor.cpp
  src/app/rhythm/rhythm_stage.cpp
  src/app/rhythm/rhythm_view.cpp
  src/app/rhythm/space_scene.cpp
  src/app/setup.cpp
  src/app/simulation.cpp
  src/app/test_run.cpp
  src/app/updates.cpp
  src/app/window.cpp
  src/app/app.rc
  src/app/mods.rc)
file(GLOB MOD_TEXTS CONFIGURE_DEPENDS mods/*/*.txt mods/*/*.lua docs/MODS*.md)
set_source_files_properties(src/app/mods.rc PROPERTIES OBJECT_DEPENDS "${MOD_TEXTS}")
target_link_libraries(ValEngine PRIVATE val_game val_update val_install imgui winmm)

# What the player opens, next to the folder of the game.
add_executable(launcher WIN32 src/launcher/main.cpp src/app/app.rc)
set_target_properties(launcher PROPERTIES OUTPUT_NAME ValEngine RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/launcher")
target_link_libraries(launcher PRIVATE val_install)
target_compile_definitions(launcher PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)

if(MINGW)
  target_link_libraries(imgui PUBLIC dwmapi)
  target_link_options(ValEngine PRIVATE -municode -static)
  target_link_options(launcher PRIVATE -municode -static)
endif()

enable_testing()
set(STATS_FILE "${CMAKE_SOURCE_DIR}/tests/weapon_stats.txt")
foreach(name language abilities sova omen_raze mods chat movement recoil bots crosshair shooting_error rhythm light attack_drill defense_drill custom_duel deathmatch drill_code spike narration walls ways scene sound valorant_config held_gun)
  add_executable(${name}_tests tests/${name}_tests.cpp)
  target_link_libraries(${name}_tests PRIVATE val_rules)
  target_compile_definitions(${name}_tests PRIVATE STATS_FILE="${STATS_FILE}" MODS_FOLDER="${CMAKE_SOURCE_DIR}/mods")
  add_test(NAME ${name} COMMAND ${name}_tests)
  if(MSVC)
    target_link_options(${name}_tests PRIVATE /STACK:8388608)  # they keep whole matches in main
  endif()
endforeach()
add_executable(rank_tactics_tests tests/rank_tactics_tests.cpp)
target_link_libraries(rank_tactics_tests PRIVATE val_rules)
add_test(NAME rank_tactics COMMAND rank_tactics_tests)
add_executable(bot_ai_runtime_tests tests/bot_ai_runtime_tests.cpp)
target_link_libraries(bot_ai_runtime_tests PRIVATE val_rules)
add_test(NAME bot_ai_runtime COMMAND bot_ai_runtime_tests)
add_executable(deathmatch_combined_tests tests/deathmatch_combined_tests.cpp)
target_link_libraries(deathmatch_combined_tests PRIVATE val_game)
add_test(NAME deathmatch_combined COMMAND deathmatch_combined_tests "${CMAKE_BINARY_DIR}")
add_executable(deathmatch_cheats_tests tests/deathmatch_cheats_tests.cpp)
target_link_libraries(deathmatch_cheats_tests PRIVATE val_game)
add_test(NAME deathmatch_cheats COMMAND deathmatch_cheats_tests "${CMAKE_BINARY_DIR}")
add_executable(hush_bonk_tests tests/hush_bonk_tests.cpp)
target_link_libraries(hush_bonk_tests PRIVATE val_rules)
add_test(NAME hush_bonk COMMAND hush_bonk_tests)
add_executable(waylay_live_tests tests/waylay_live_tests.cpp)
target_link_libraries(waylay_live_tests PRIVATE val_rules)
add_test(NAME waylay_live COMMAND waylay_live_tests)
add_executable(reyna_overheal_tests tests/reyna_overheal_tests.cpp)
target_link_libraries(reyna_overheal_tests PRIVATE val_rules)
add_test(NAME reyna_overheal COMMAND reyna_overheal_tests)
add_executable(hush_redirect_tests tests/hush_redirect_tests.cpp)
target_link_libraries(hush_redirect_tests PRIVATE val_rules)
add_test(NAME hush_redirect COMMAND hush_redirect_tests)
add_executable(vyse_shear_tests tests/vyse_shear_tests.cpp)
target_link_libraries(vyse_shear_tests PRIVATE val_rules)
add_test(NAME vyse_shear COMMAND vyse_shear_tests)
add_executable(cable_net_tests tests/cable_net_tests.cpp)
target_link_libraries(cable_net_tests PRIVATE val_rules)
add_test(NAME cable_net COMMAND cable_net_tests)
add_executable(clove_ruse_tests tests/clove_ruse_tests.cpp)
target_link_libraries(clove_ruse_tests PRIVATE val_rules)
add_test(NAME clove_ruse COMMAND clove_ruse_tests)
add_executable(tejo_direction_tests tests/tejo_direction_tests.cpp)
target_link_libraries(tejo_direction_tests PRIVATE val_rules)
add_test(NAME tejo_direction COMMAND tejo_direction_tests)
add_executable(sage_preview_tests tests/sage_preview_tests.cpp)
target_link_libraries(sage_preview_tests PRIVATE val_rules)
add_test(NAME sage_preview COMMAND sage_preview_tests)
add_executable(brim_molotov_tests tests/brim_molotov_tests.cpp)
target_link_libraries(brim_molotov_tests PRIVATE val_rules)
add_test(NAME brim_molotov COMMAND brim_molotov_tests)
add_executable(spawn_points_tests tests/spawn_points_tests.cpp)
target_link_libraries(spawn_points_tests PRIVATE val_rules)
add_test(NAME spawn_points COMMAND spawn_points_tests)
add_executable(breach_range_tests tests/breach_range_tests.cpp)
target_link_libraries(breach_range_tests PRIVATE val_rules)
add_test(NAME breach_range COMMAND breach_range_tests)
add_executable(spawn_circle_tests tests/spawn_circle_tests.cpp)
target_link_libraries(spawn_circle_tests PRIVATE val_rules)
add_test(NAME spawn_circle COMMAND spawn_circle_tests)
add_executable(duel_rank_tests tests/duel_rank_tests.cpp)
target_link_libraries(duel_rank_tests PRIVATE val_game)
add_test(NAME duel_rank COMMAND duel_rank_tests)
add_executable(hud_text_tests tests/hud_text_tests.cpp src/app/hud_style.cpp)
target_compile_definitions(hud_text_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(hud_text_tests PRIVATE val_rules imgui)
add_test(NAME hud_text COMMAND hud_text_tests)

add_executable(skin_text_tests tests/skin_text_tests.cpp)
target_link_libraries(skin_text_tests PRIVATE val_game)
add_test(NAME skin_text COMMAND skin_text_tests)

add_executable(kill_banner_tests tests/kill_banner_tests.cpp)
target_link_libraries(kill_banner_tests PRIVATE val_game)
add_test(NAME kill_banner COMMAND kill_banner_tests ${CMAKE_BINARY_DIR}/data/banners -)
add_executable(fake_game WIN32 tests/fake_game.cpp)
if(MINGW)
  target_link_options(fake_game PRIVATE -municode -static)
endif()
add_executable(update_tests tests/update_tests.cpp)
if(MINGW)
  target_link_options(update_tests PRIVATE -municode -static)
endif()
foreach(name fake_game update_tests)
  target_link_libraries(${name} PRIVATE val_install)
  target_compile_definitions(${name} PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
endforeach()
target_link_libraries(update_tests PRIVATE val_rules val_update ws2_32)
add_dependencies(update_tests launcher fake_game)
add_test(NAME update COMMAND update_tests $<TARGET_FILE:launcher> $<TARGET_FILE:fake_game>)
