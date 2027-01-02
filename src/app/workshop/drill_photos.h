// The photo of each drill: the map as it is in the game, seen from where the player starts. The game takes it from the map of this computer, in a process of
// its own, unseen and behind everything else, and keeps it in a folder. Nobody sends a photo.
#pragma once
#include "app/game_hud/hud_art.h"
#include "game/drills/drill_plan.h"
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

class DrillPhotos {
public:
    DrillPhotos(ID3D11Device* device, std::filesystem::path exe, std::filesystem::path data, std::filesystem::path folder);
    ~DrillPhotos();
    DrillPhotos(const DrillPhotos&) = delete;
    DrillPhotos& operator=(const DrillPhotos&) = delete;
    // Of the drill with this code. Null while it is not ready, and for a map that is not here; asking for it is what has it taken. In every frame it is shown.
    const HudImage* of(const std::string& code, const std::string& map);
    // The ones worth taking together with the next that is asked for: opening a map is what takes long.
    void others(std::vector<std::pair<std::string, std::string>> codesAndMaps) { others_ = std::move(codesAndMaps); }
    void step();  // once per frame

private:
    struct Photo {
        HudImage image;
        double seen = 0;
        bool looked = false;  // for its file
    };
    std::filesystem::path fileOf(const std::string& code) const;
    void start();
    void stop();
    P<ID3D11Device> device_;
    std::filesystem::path exe_, data_, folder_;
    std::map<std::string, Photo> photos_;  // by code
    std::vector<std::pair<std::string, std::string>> others_;
    std::map<std::string, std::string> wanted_;  // the code and the map of each one that was asked for and has no file
    std::set<std::string> asked_, failed_;  // of the process that is running; not again until the game closes
    HANDLE process_ = nullptr, job_ = nullptr;
    double wantedAt_ = 0, startedAt_ = 0, lookedAt_ = 0;
    bool opened_ = false;  // one file in each frame
};

// What the process does, when this is what the command line asks: --photos <map> <list of codes> <folder>. None: it is the game.
std::optional<int> takePhotos(HINSTANCE instance);
