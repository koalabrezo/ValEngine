// A playlist of drills and deathmatches across any maps, saved as plain text in playlists/*.playlist.
// Only rules: no video, sound or window.
#pragma once
#include <filesystem>
#include <string>
#include <vector>

struct PlaylistStep {
    std::string map;          // map file stem without extension (e.g. "Ascent", "Triad")
    std::string drill;        // .drill filename inside drills/ (empty when deathmatch is true)
    bool deathmatch = false;  // true: play Deathmatch on map instead of a drill
    int seconds = 0;          // 0: no timer; >0: reminder after this many seconds (useful for endless defense drills)
};

struct Playlist {
    static constexpr int kMostSteps = 32;
    static constexpr int kMaxSeconds = 600;
    std::string title = "New playlist";
    std::vector<PlaylistStep> steps;

    bool settle();  // clamps values and drops invalid steps; false when title/steps cannot form a valid file
};

bool isSafeFilename(const std::string& name);  // single filename component with no path separators or ".."
bool loadPlaylist(Playlist& out, const std::filesystem::path& file);
bool savePlaylist(const Playlist& playlist, const std::filesystem::path& file);

struct SavedPlaylist {
    std::filesystem::path file;
    std::string title;
    size_t steps = 0;
};

std::vector<SavedPlaylist> savedPlaylists(const std::filesystem::path& folder);
std::filesystem::path newPlaylistFile(const std::filesystem::path& folder, const std::string& title = "playlist");
std::string formatPlaylistTime(int seconds);  // e.g. 90 -> "1:30", 0 -> ""

// State of the playlist currently being played, carried on Program across map transitions.
struct PlaylistRun {
    std::filesystem::path file;
    Playlist playlist;
    size_t index = 0;

    bool active() const { return !playlist.steps.empty() && index < playlist.steps.size(); }
    const PlaylistStep* current() const { return active() ? &playlist.steps[index] : nullptr; }
    bool hasPrev() const { return active() && index > 0; }
    bool hasNext() const { return active() && index + 1 < playlist.steps.size(); }

    void start(const std::filesystem::path& path, const Playlist& pl, size_t at = 0);
    bool advance();
    bool back();
    bool jump(size_t to);
    void stop();
};
