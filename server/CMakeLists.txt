# The dedicated server alone, for Linux or Windows: only the rules it plays, with no video, sound or window.
#   cmake -S server -B build/server -DCMAKE_BUILD_TYPE=Release && cmake --build build/server
cmake_minimum_required(VERSION 3.22)
project(ValEngineServer CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
find_package(Threads REQUIRED)
get_filename_component(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(SERVER_SOURCES
  src/engine/core/safe_file.cpp
  src/engine/physics/collision.cpp
  src/engine/physics/rope.cpp
  src/game/bots/bot_pose.cpp
  src/game/bots/bots.cpp
  src/game/deathmatch/deathmatch.cpp
  src/game/deathmatch/senses.cpp
  src/game/drills/awareness.cpp
  src/game/drills/drill_code.cpp
  src/game/drills/drill_plan.cpp
  src/game/drills/instincts.cpp
  src/game/drills/peek.cpp
  src/game/drills/spike_routes.cpp
  src/game/drills/walker.cpp
  src/game/maps/map_parts.cpp
  src/game/maps/map_use.cpp
  src/game/maps/portals.cpp
  src/game/maps/ways.cpp
  src/game/modes/retake.cpp
  src/game/modes/retake_match.cpp
  src/game/online/room.cpp
  src/game/player/footsteps.cpp
  src/game/player/movement.cpp
  src/game/spike/spike.cpp
  src/game/ui/language.cpp
  src/game/weapons/penetration.cpp
  src/game/weapons/recoil.cpp
  src/game/weapons/weapon_stats.cpp
  src/net/commands.cpp
  src/net/guest.cpp
  src/net/host.cpp
  src/net/online_match.cpp
  src/net/sha256.cpp
  src/net/socket.cpp
  src/net/stage.cpp
  src/net/wire.cpp)
list(TRANSFORM SERVER_SOURCES PREPEND "${ROOT}/")
add_library(server_rules STATIC ${SERVER_SOURCES})
target_include_directories(server_rules PUBLIC "${ROOT}/src")
target_link_libraries(server_rules PUBLIC Threads::Threads)
if(MSVC)
  target_compile_options(server_rules PUBLIC /W4 /utf-8 /permissive-)
  target_compile_definitions(server_rules PUBLIC NOMINMAX)
  target_link_libraries(server_rules PUBLIC bcrypt ws2_32)
else()
  target_compile_options(server_rules PUBLIC -Wall -Wextra -ffp-contract=off -fstack-protector-strong -D_FORTIFY_SOURCE=2)
  target_link_options(server_rules PUBLIC -Wl,-z,relro,-z,now)
  option(CHECKED "Stops at the first bad access or undefined arithmetic" OFF)
  if(CHECKED)
    target_compile_options(server_rules PUBLIC -fsanitize=address,undefined -fno-sanitize-recover=all -U_FORTIFY_SOURCE)
    target_link_options(server_rules PUBLIC -fsanitize=address,undefined)
  endif()
endif()
add_executable(valengine-server "${CMAKE_CURRENT_SOURCE_DIR}/main.cpp")
target_link_libraries(valengine-server PRIVATE server_rules)

enable_testing()
foreach(name net room)
  add_executable(${name}_tests "${ROOT}/tests/${name}_tests.cpp")
  target_link_libraries(${name}_tests PRIVATE server_rules)
  target_compile_definitions(${name}_tests PRIVATE STATS_FILE="${ROOT}/tests/weapon_stats.txt")
  add_test(NAME ${name} COMMAND ${name}_tests)
endforeach()
