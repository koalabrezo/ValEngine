// Judges the shots of the rhythm mode. Knows nothing about the weapon or the image: it receives the time of the song and the
// point of the video each bullet hit.
#pragma once
#include "game/rhythm/beatmap.h"
#include <functional>
#include <vector>

enum class Judgement { None, Perfect, Ok, Miss };

inline constexpr int kPerfectPoints = 300, kOkPoints = 100;
inline constexpr float kVideoAspect = 16.f / 9;

struct OrbState {
    Judgement first = Judgement::None;  // of the hit that starts the orb
    Judgement result = Judgement::None;  // None: still open
    bool skipped = false;  // the song started after it
    double hitAt = 0, doneAt = 0;
    double held = 0, coveredUntil = 0;  // seconds of the hold already covered by shots
    int points = 0;
    bool holding() const { return first != Judgement::None && result == Judgement::None; }
};

class RhythmGame {
public:
    void start(const Beatmap& map, double from = 0);
    void update(double time);  // closes the orbs whose time passed
    // One bullet. interval: seconds between two shots of the weapon. Returns the judgement of an orb this bullet started.
    Judgement shoot(double time, float x, float y, double interval, bool* touched = nullptr);
    // The same for who aims at orbs in space: touches says whether the bullet goes through an orb.
    Judgement shoot(double time, const std::function<bool(const Orb&)>& touches, double interval, bool* touched = nullptr);
    // Keeps an already-started hold orb filled while the player holds fire/K1/K2 and aims at it (works on semi-auto guns too).
    void keepHolding(double time, const std::function<bool(const Orb&)>& touches, double dt);
    static bool isInside(const Beatmap& map, const Orb& orb, float x, float y);
    const std::vector<OrbState>& states() const { return states_; }
    int count(Judgement j) const;
    int score = 0, combo = 0, bestCombo = 0;
    float accuracy() const { return possible_ ? float(score) / float(possible_) : 1; }

private:
    void finish(size_t i, Judgement result, int points, double time);
    Beatmap map_;
    std::vector<OrbState> states_;
    int possible_ = 0;  // points of a perfect game up to now
};

// Time of the song between two readings of the video: advances with the frames and is pulled softly to the video.
class SongClock {
public:
    double time = 0;
    void restart(double from) {
        time = started_ = from;
        waits_ = true;
    }
    void update(double dt, double videoTime, double rate = 1);

private:
    double started_ = 0;
    bool waits_ = true;  // the video was asked to play and did not move yet
};
