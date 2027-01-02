// Built-in osu! beatmap search & 1-click downloader for Rhythm mode (via public mirror catboy.best + WinHTTP).
#pragma once
#include "app/menu/menu_kit.h"
#include <atomic>
#include <filesystem>
#include <map>
#include <mutex>
#include <string>
#include <vector>

class OsuBrowser {
public:
    void init(const std::filesystem::path& beatmapsRoot);
    ~OsuBrowser();

    // Draws the GET OSU! MAPS tab. Returns true if a new song was downloaded and imported so SONGS should refresh.
    bool draw(MenuKit& kit);
    bool consumeImported(std::filesystem::path& firstBeatmap);

private:
    struct Item {
        int id = 0;
        std::string artist, title, creator;
        float minStar = 0, maxStar = 0;
        int diffs = 0;
        bool hasVideo = false;
        std::map<std::string, float> starsByVersion;
    };

    void startSearch(const std::string& query);
    void startDownload(const Item& item);

    std::filesystem::path root_;
    char query_[96]{};
    int starFilter_ = 0;  // 0: All, 1: 1-3.5* Easy, 2: 3.5-5.5* Mid, 3: 5.5*+ Hard
    bool didInitial_ = false;

    mutable std::mutex lock_;
    std::vector<Item> results_;
    std::string status_;
    bool searching_ = false;
    int downloadingId_ = 0;
    std::string downloadingName_;
    std::atomic<uint64_t> downloadedBytes_{0};
    std::atomic<bool> cancel_{false};

    bool importedReady_ = false;
    std::filesystem::path lastImported_;
};
