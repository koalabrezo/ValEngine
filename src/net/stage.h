// A map as the server plays it: what is solid, where one appears and where one falls. No picture, model or sound of the game is in it.
// Its doors are open and its breakable glass is gone: both sides of a match play the same place.
#pragma once
#include "game/deathmatch/deathmatch.h"
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

struct Stage {
    std::string map;  // the name of its file
    uint64_t files = 0;  // who plays has to have the same ones
    std::shared_ptr<const World> world;
    std::shared_ptr<const Ways> ways;
    std::vector<FreeStart> starts;
    std::vector<FallZone> falls;
    std::vector<DrillPlan> retakes;  // of the drills of this map; they are in no file of a stage
};

// world: as it is now, with its parts where they are. stats: the file with the numbers of the weapons.
std::shared_ptr<Stage> makeStage(const std::string& map, const World& world, const std::vector<FallZone>& falls, std::vector<FreeStart> starts,
    const std::filesystem::path& stats);
void openParts(World& world, const std::vector<PartCpu>& parts);  // the way both sides play it
void findWays(Stage& stage);  // takes some seconds
bool writeStage(const Stage& stage, const std::filesystem::path& file);
std::shared_ptr<Stage> readStage(const std::filesystem::path& file, std::string& error);  // without its ways
uint64_t statsNumber(const std::filesystem::path& stats);  // of the contents; 0: it is not there
