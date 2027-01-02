// A song of the rhythm mode: the video that plays and when and where each orb appears. Saved as a text file, one orb per line.
#pragma once
#include <filesystem>
#include <string>
#include <vector>

enum class OrbType { Tap, Hold };

struct Orb {
    OrbType type = OrbType::Tap;
    double time = 0;  // when the timing ring closes, in seconds of the video
    float x = .5f, y = .5f;  // center on the video, 0 to 1 from the top left corner
    float hold = 1000;  // ms of shots a hold orb asks for after the first hit
    int comboIndex = 0;  // combo color index (0..7), for osu! style
    int comboNumber = 1;  // 1, 2, 3... displayed inside the orb
    unsigned id = 0;  // only in memory: tells the orbs apart while they are edited
    double end() const { return type == OrbType::Hold ? time + hold / 1000 : time; }
    bool operator==(const Orb&) const = default;
};

struct Beatmap {
    std::string title;
    std::filesystem::path video;
    std::filesystem::path background;  // optional .jpg/.png background image (for .osz beatmaps)
    float approach = 900;  // ms from the orb appearing to its timing
    float size = .085f;  // radius of the orbs, as a fraction of the video height
    float perfect = 80;  // ms before and after the timing
    float late = 250;  // ms the orb still waits after the timing
    float bpm = 120, firstBeat = 0;  // beat grid of the editor; firstBeat in seconds
    int division = 2;  // parts of a beat the editor snaps to
    double start = 0, end = 0;  // the part of the video that is played, in seconds; end 0: until the video ends
    std::vector<Orb> orbs;  // in time order; the ones outside that part stay in the file, but are not played

    void add(Orb orb);  // gives it an id
    void sort();
    Orb* find(unsigned id);
    bool plays(double time) const { return time >= start && (end <= 0 || time < end); }
    void startAt(double time);  // cuts the song; the other side of the cut gives way when it is in the way
    void endAt(double time);
    Beatmap played() const;  // only the orbs inside the cut, with the holds ending there at most
    double snap(double time) const;  // nearest line of the beat grid
    bool operator==(const Beatmap&) const = default;

private:
    unsigned nextId_ = 1;
};

bool loadBeatmap(const std::filesystem::path& file, Beatmap& map, std::string& error);
bool saveBeatmap(const std::filesystem::path& file, const Beatmap& map);

std::string textOf(const std::filesystem::path& path);  // UTF-8
std::filesystem::path pathOf(const std::string& text);
