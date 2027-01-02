// Retake: the spike is already planted when the round begins. One side takes the site back and the other one keeps it, and who wins says who
// attacks next. Only rules: no video, sound or window. The places come from the retake drills of each map.
#pragma once
#include "game/drills/drill_plan.h"
#include "game/maps/ways.h"
#include <algorithm>
#include <cstdlib>
#include <random>
#include <vector>

// Who attacks: attackers that win go on attacking, and defenders that win take their place.
struct RetakeSides {
    static constexpr int kToWin = 13, kAhead = 2;  // rounds of a match, and how many more than the others
    bool attacks = false;  // the player has the spike to keep
    int wins = 0, losses = 0;  // of the player
    void ended(bool won) {
        (won ? wins : losses)++;
        if (won != attacks) attacks = !attacks;
    }
    bool over() const { return std::max(wins, losses) >= kToWin && std::abs(wins - losses) >= kAhead; }  // on to another map
};

// Takes out where nobody can walk to the spike from: a person would find a way with a jump or an ability, and a bot would stay there.
void onlyReachable(std::vector<DrillPlan>& ofTheMap, const Ways& ways);

// Nobody begins with their face to a wall: the open direction nearest to the wanted one.
float openYaw(const World* world, const Vec3& feet, float wanted);

class RetakeRounds {
public:
    static constexpr int kTeam = 5;  // on each side
    explicit RetakeRounds(const std::vector<DrillPlan>& ofTheMap);
    bool any() const { return !sites_.empty(); }
    // Where each one of the two sides begins: the bomb site and the places are drawn.
    // world: with it, nobody begins where somebody of the other side already sees them, as long as the map has places for that
    struct Place { Vec3 feet; float yaw = 0; };
    struct Both {
        std::string site;
        SpikeSpot spike;
        std::vector<Place> keep, take;  // the attackers, in the site, and the defenders, on the ways into it: each one kTeam, or fewer on a map with no room
        std::vector<Place> posts;  // all the places of the site
    };
    Both both(std::mt19937& rng, const World* world = nullptr) const;
private:
    struct Entry {
        Vec3 feet;
        float yaw = 0;
        std::string site;
    };
    DrillPlan draw(std::mt19937& rng) const;  // a bomb site
    std::vector<DrillSpot> inside(const DrillPlan& site) const;  // the places of the bomb site, for the attackers
    std::vector<Entry> around(const DrillPlan& site, std::mt19937& rng) const;  // the ways into it in any order, and after them those farther away
    std::vector<DrillPlan> sites_;  // each one with its spike, where the attackers wait and where the defender begins
    std::vector<Entry> entries_;  // where the defenders may come from
};
