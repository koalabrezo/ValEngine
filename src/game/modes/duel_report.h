// The report of a match: from where the player lost the duels, and to whom. Each duel is a death of one side or of the other; those of
// the same place count together, since nobody stands twice on the same centimeter.
#pragma once
#include "engine/physics/collision.h"
#include <map>
#include <string>
#include <vector>

struct Duel {
    bool lost = false;  // by the player
    Vec3 bot, player;  // feet
    std::string name, face, gun;  // of who killed the player; empty in the ones won
    bool head = false, wall = false;
};

class DuelReport {
public:
    enum By { TheirPlace, MyPlace };
    struct Place {
        Vec3 at, other;  // other: where the other side was, in the ones lost
        int lost = 0, won = 0, head = 0, wall = 0;
        float away = 0;  // cm between the two, in the ones lost
        std::string gun;  // the one that killed the most from there
        int duels() const { return lost + won; }
        int lostShare() const { return duels() ? (100 * lost + duels() / 2) / duels() : 0; }  // of each 100
    };
    struct Killer {
        std::string name, face, gun;
        int kills = 0, head = 0;
    };

    void add(const Duel& duel) { duels_.push_back(duel), (duel.lost ? lost_ : won_)++; }
    void clear() { *this = {}; }
    const std::vector<Duel>& duels() const { return duels_; }
    int lost() const { return lost_; }
    int won() const { return won_; }
    std::vector<Place> places(By by) const;  // where at least one was lost, the worst first
    std::vector<Killer> killers() const;  // who killed the most first
private:
    std::vector<Duel> duels_;
    int lost_ = 0, won_ = 0;
};
