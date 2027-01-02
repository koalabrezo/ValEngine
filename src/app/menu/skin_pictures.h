// The pictures of the Collection, read from icons/<weapon>.icons (format in tools/extractor/Hud/Icons.cs) as each one is first shown.
#pragma once
#include "app/game_hud/hud_art.h"
#include <filesystem>
#include <map>
#include <string>
#include <vector>

void addSmaller(TextureCpu& picture);  // of format 87: the sizes that come after the first

class SkinPictures {
public:
    static constexpr const char* kVersion = "TRI1";
    void init(ID3D11Device* d, const std::filesystem::path& folder);
    static std::filesystem::path file(const std::filesystem::path& folder, const std::string& weapon);
    // color: the path of the color of the skin, empty for the common look. Null while there is no picture.
    const HudImage* of(const std::string& weapon, const std::string& color);
    const HudImage* square(const std::string& weapon, const std::string& color);  // of a variant
    // What is behind a skin while it is looked at. They are large: only the last few are kept, so ask for it in every frame.
    static constexpr const char* kWallpapers = "Wallpapers";
    const HudImage* wallpaper(const std::string& color);

private:
    struct Entry {
        int format = 0, w = 0, h = 0, bytes = 0;
        long long from = 0;
        bool read = false;
        HudImage image;
    };
    struct Weapon {
        std::filesystem::path file;
        long long start = 0;  // of the pictures
        std::map<std::string, Entry> entries;
    };
    const HudImage* find(const std::string& weapon, const std::string& name);
    P<ID3D11Device> d_;
    std::filesystem::path folder_;
    std::map<std::string, Weapon> weapons_;
    std::vector<std::string> behind_;  // the wallpapers in memory, the oldest first
};
