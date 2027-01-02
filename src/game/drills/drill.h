// Drills: rounds inside a real map, made in the editor of the game and kept in a DrillPlan. What one needs of the map is a DrillPlace;
// what happens there is a class derived from Drill, one for each side: attack_drill.h and defense_drill.h. Only rules: no video, sound
// or window.
#pragma once
#include "game/bots/bots.h"
#include "game/spike/spike.h"
#include <memory>
#include <random>
#include <string>
#include <vector>

struct DrillPlace {
    Vec3 start;
    float yaw = 0;
    BotRules bots;
    bool heals = true;  // each kill gives the life back
    int botRank = -1; // inherited global setting unless this match explicitly selects a rank
};

class Drill : public BotPilot {
public:
    static constexpr float kCountdown = 3;

    virtual void reset(unsigned seed) = 0;  // everything again, from the countdown
    virtual void playerDied() = 0;
    virtual std::optional<std::pair<Vec3, float>> roundStart() const { return {}; }
    virtual void playerBack() = 0;  // stands at the start again, without any countdown
    virtual void prepareRetry(std::optional<unsigned> seed) {
        if (seed) rng_.seed(*seed);
        else rng_ = roundRng_;
    }
    virtual Command steer(Command c) const = 0;  // what the keys can do here
    virtual void confine(Player&) = 0;  // once per step, after the player moves
    virtual int number() const = 0;  // the kills that count for the skins
    virtual std::vector<std::pair<const char*, std::string>> columns() const = 0;  // of the scoreboard, after the common ones
    virtual bool over() const = 0;  // the round ended: the player goes back to the start, dead or alive
    virtual bool attacks() const { return false; }  // the player comes from the side of the attackers
    virtual bool holds() const = 0;  // the player neither moves nor shoots yet
    virtual std::optional<std::pair<int, int>> score() const = 0;  // of the top of the screen
    virtual std::optional<float> clock() const = 0;  // the same; empty: the time of the match
    virtual int remaining() const = 0;  // bots left in the round; -1: they never end
    struct News {
        std::string text, with;
        bool good = false;
        float since = 0, left = 0;  // seconds since it ended and until the next round
    };
    virtual News news() const = 0;  // how the round ended
    float wait() const { return wait_; }  // seconds until it starts
    Spike* spike() { return spike_ ? &*spike_ : nullptr; }  // null in those without one
    virtual bool canPracticePlant(){return attacks()&&!spike_&&!holds()&&!over();}
    virtual bool plantPracticeSpike(Vec3 pos,float yaw){if(!canPracticePlant())return false;spike_.emplace(SpikeSpot{pos,yaw,Spike::kFuse},true);return true;}
    void setUnlimitedTime(bool on) { unlimitedTime_ = on; }
protected:
    void rememberRoundSeed() { roundRng_ = rng_; }
    std::mt19937 rng_{1};
    std::optional<Spike> spike_;  // of this round
    bool unlimitedTime_ = false;
    float wait_ = kCountdown;
private:
    std::mt19937 roundRng_{1};
};
