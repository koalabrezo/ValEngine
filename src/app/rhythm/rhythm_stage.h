// The rhythm mode while the application runs: the list of songs, the place with its orbs, the video, the match and its score.
#pragma once
#include "app/menu/menu_kit.h"
#include "app/rhythm/rhythm_editor.h"
#include "app/rhythm/rhythm_view.h"
#include "app/rhythm/space_scene.h"
#include "engine/render/screen.h"
#include "engine/video/video_player.h"
#include "game/maps/level.h"
#include "game/rhythm/rhythm_game.h"
#include "game/weapons/weapon.h"
#include <filesystem>
#include <functional>
#include <future>
#include <memory>
#include <string>
#include <vector>

class RhythmStage {
public:
    // The songs that came from the workshop: they are not of the player, so they are not changed here, and their video may have been deleted to make room.
    struct Workshop {
        std::filesystem::path folder;
        std::function<std::string(const std::filesystem::path& song)> state;  // what is going on with it; empty: nothing
        std::function<void(const std::filesystem::path& song)> download;
    };
    bool init(Renderer& renderer, const WallScreen& wall, const std::filesystem::path& folder, Workshop workshop, HWND window, std::string& error);

    void update(float dt, bool playing, float volume, const Settings& settings);
    void restart() { begin(0); }
    void play(const std::filesystem::path& song) { first_ = {song}; }  // with the next frame
    const std::filesystem::path& file() const { return file_; }  // of the song that is open
    // What happened since the last call, for the skins: each perfect counts as a kill, and a song as a match.
    struct News {
        bool started = false;
        int perfects = 0;
    };
    News takeNews();
    Judgement shoot(std::vector<Bullet>& bullets, double interval);  // marks the ones that reach the area of the orbs

    bool drawSongs(MenuKit& kit, Settings& settings);  // inside the menu; true: a song was chosen, go play
    bool isEditing() const { return editor_ != nullptr; }
    bool drawEditor(Renderer& renderer, MenuKit& kit, Settings& settings);  // true: go play what is being edited
    void closeEditor();

    // The canvas, with texts and marks of shots in the area of the orbs, is laid out while the interface is open and painted just
    // before the place is drawn.
    void buildCanvas();
    void draw(Renderer& renderer, const Camera& view, float exposure);
    bool showsVideo() const { return showsVideo_; }
    void drawHud(float dpi);
    // The match as the top of the screen and the scoreboard show it. left: seconds until the song starts, and then
    // until it is over.
    struct Standing {
        std::string title;
        double left = 0;
        float accuracy = 1;
        int score = 0, combo = 0, bestCombo = 0, perfects = 0, oks = 0, misses = 0;
    };
    Standing standing() const;
    bool ended() const { return phase_ == Phase::Ended; }  // the song got to its end
    // The countdown before the song and after a pause, up to the frame in which the song goes on.
    bool isCounting() const { return counting_; }
    double wait() const { return wait_; }

    // only for the test mode
    void openForTest(const std::filesystem::path& song, double from, bool edit, bool isNew);
    bool nextTarget(Vec3& point) const;
    bool wantsShot() const;
    std::string summary() const;

private:
    enum class Phase { Empty, Loading, Countdown, Playing, Closing, Ended };  // Closing: the video stopped at the cut

    struct Song {
        std::filesystem::path file;
        std::filesystem::file_time_type changed;
        std::string title, error;  // error: why it cannot be read
        size_t orbs = 0;
        std::filesystem::path video;
        bool hasVideo = false, isShared = false;  // isShared: from the workshop
    };

    void listSongs();  // the folder and its subfolders; only files that changed are read again
    void listSongs(const std::filesystem::path& folder, bool isShared, std::vector<Song>& fresh) const;
    void copySong(const std::filesystem::path& file);
    std::filesystem::path takeSong(const Song& song);  // a copy of one of the workshop, for the player; empty: it could not
    void deleteSong();
    bool ownsVideo(const Song& song) const;  // the video is in the beatmaps folder and no other beatmap uses it
    bool open(const std::filesystem::path& file);
    void begin(double from);
    void edit(const std::filesystem::path& file, bool isNew = false);
    void createSong(const std::filesystem::path& video);
    const Orb* nextOrb() const;
    Vec3 placeOf(const Orb& orb) const;
    void renderCanvas(Renderer& renderer);
    void drawScore(ImVec2 center, float size) const;
    void drawResults(float dpi) const;
    void hear(const std::filesystem::path& video);
    void followMusic(float dt);
    std::vector<SpaceScene::Ball> balls() const;

    std::filesystem::path folder_, file_;
    Workshop workshop_;
    HWND window_ = nullptr;
    std::vector<Song> songs_;
    double listedAt_ = -9;
    char filter_[64]{};
    Song toDelete_;
    bool deletesVideo_ = false;
    Beatmap map_;
    std::string notice_;
    VideoPlayer video_;
    Screen screen_;
    SpaceScene space_;
    bool showsVideo_ = false;

    std::filesystem::path heard_;  // the video whose sound is, or is being, measured
    std::future<Spectrum> hearing_;
    std::vector<std::future<Spectrum>> dropped_;  // of songs left before it was done
    Spectrum spectrum_;
    Spectrum::Levels music_{};  // as the equalizer shows it
    WallScreen wall_;
    RhythmGame game_;
    SongClock clock_;
    std::unique_ptr<RhythmEditor> editor_;
    std::unique_ptr<ImDrawList> canvas_;
    FilePicker picker_;

    Phase phase_ = Phase::Empty;
    double from_ = 0, wait_ = 0, time_ = 0;  // where the match starts; seconds until the video plays; time that is judged
    bool counting_ = false;
    double offset_ = 0, closing_ = 0;  // seconds until the song is over
    bool started_ = false;  // not told yet by takeNews
    int told_ = 0;  // perfects already told
    int shownCombo_ = 0;
    double comboAt_ = 0;  // when it last changed

    struct Landed {
        float x, y;
        double at;
    };
    std::vector<Landed> landed_;  // where the last bullets hit

    struct {
        std::filesystem::path song;
        double from = 0;
        bool edit = false, isNew = false;
    } first_;  // what opens with the next frame
};
