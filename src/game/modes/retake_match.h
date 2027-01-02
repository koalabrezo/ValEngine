// Retake between two sides, as a server plays it: five people or bots keep a planted spike, and five take the site back. Nobody comes back
// before the next round; who wins it attacks next, and the first side with 13, two ahead, wins the match. Once all the attackers are dead
// one touch defuses. How the bots move, peek and fight is in Deathmatch: here is only what they want, and the better they play the more of it
// they do. Who takes the site back waits to enter together, clears it place by place, and defuses in one go, in two halves, after a touch that
// only calls the others out, or quietly while there are shots elsewhere; the rest cover. Who keeps it holds the spike from different sides, does
// not run after noises, answers a touch after a while and together, trades, and leaves before the explosion.
// Only rules: no video, sound or window.
#pragma once
#include "game/deathmatch/deathmatch.h"
#include "game/modes/retake.h"

class RetakeMatch : public Deathmatch {
public:
    static constexpr int kMostPlaces = 2 * RetakeRounds::kTeam;
    static constexpr float kPrepare = 4, kFirst = 7, kAfter = 4.5f, kResult = 8;  // seconds: to buy before a round, before the first one, after each one, and after the match
    enum End : uint8_t { Going, Defused, Exploded, Killed };  // Killed: one side has nobody left
    static int sideOf(size_t place) { return int(place & 1); }

    RetakeMatch(RetakeRounds rounds, std::vector<FreeStart> starts, const World& world, std::shared_ptr<const Ways> ways);
    std::array<bool, kMostPlaces> in{};  // the places somebody has: a person, or a bot

    int attackers() const { return attackers_; }  // the side that has the spike
    int won(int side) const { return won_[size_t(side)]; }
    int round() const { return round_; }  // from 1, and one more in each
    End end() const { return end_; }
    int winner() const { return winner_; }  // of the round that ended
    const std::string& site() const { return now_.site; }
    bool takeRound() { return std::exchange(began_, false); }  // another one began: everybody has to go away, to appear in it
    bool isIn(size_t place) const { return place < actors_.size() && actors_[place].alive; }
    bool mayDefuse(size_t place, const Player& p) const;
    void defuse(size_t place) { spike_->hold(int(place)); }  // on every step of whoever does it
    const Spike& planted() const { return *spike_; }
    const RetakeRounds::Both& places() const { return now_; }
    // How many times the bots did each thing, for the tests.
    struct Done { int touches = 0, halves = 0, sticks = 0, quiet = 0, covers = 0, aways = 0, hides = 0, calls = 0, answers = 0, trades = 0, leaves = 0; } done;

    void reset(unsigned seed) override;
    void tick(float dt) override;
    bool friends(size_t a, size_t b) const override { return sideOf(a) == sideOf(b); }
    bool holds() const override { return wait_ > 0 || ended_; }
    bool over() const override { return ended_ && sinceEnd_ > kResult; }
    std::optional<float> clock() const override { return spike_->left(); }
    std::optional<Vec3> appear(size_t which, const std::vector<Bot>& list, const Vec3& eye) override;
    void prepare(size_t which, Bot& b, float dt) override;
    Command drive(size_t which, const Bot& b, float dt) override;
    void slain(size_t which, int by) override;
protected:
    bool plan(Actor& a, const Bot& b) override;
    std::array<Noise, kFighters> heardBy(size_t which) const override;
private:
    void begin();
    void close(End how, int winner);
    int living(int side) const;
    void chooseDefuser();
    // What each one has in mind in this round.
    struct Mind {
        enum Way : uint8_t { Undecided, Sticks, Half, Touch } way = Undecided;
        // When few are left, or there is little time, the clock does the work: it stays hidden, so that they have to look for it, or runs
        // from side to side behind a wall, to be heard and gone after, and waits for who comes.
        enum Plays : uint8_t { Site, Hides, Calls } plays = Site;
        bool chose = false;
        int touches = 0;
        float side = 1, sways = 0;  // while it holds: to which side, and seconds until it turns around
        float until = 0;  // seconds of this touch
        float looks = 0;  // seconds away from the spike after a touch or a half
        bool away = false;  // keeps the spike from outside the site, and only comes back for who touches it
        bool soft = false;  // walks to the next place, without noise
        bool quiet = false, covers = false, leaves = false, holdsOn = false;  // holdsOn: defuses whatever it sees
        float answersIn = 1e9f;  // seconds after the last touch it heard
        bool answers = false;
    };
    float skill() const { return float(rank_) / 8; }
    bool chance(float iron, float radiant) { return between(0, 1) < iron + (radiant - iron) * skill(); }
    float needs() const { return spike_->half() ? Spike::kDefuse - Spike::kHalf : Spike::kDefuse; }  // seconds of defuse
    bool isLate() const;  // nobody can defuse it any more
    bool mayGo(const Actor& a) const;
    void heardTouch();
    void answer();
    void clear();
    void arriveTogether();
    void decide(size_t which);
    bool leave(Actor& a, const Bot& b);
    bool goClear(Actor& a, const Bot& b);
    bool goKeep(Actor& a, const Bot& b);
    bool goAway(Actor& a, const Bot& b);
    Command sway(Actor& a, const Bot& b);
    void playTime(Actor& a, Mind& m);

    RetakeRounds rounds_;
    RetakeRounds::Both now_;
    std::array<int, 2> won_{};
    std::array<bool, kMostPlaces> came_{};  // already appeared in this round
    int attackers_ = 0, round_ = 0, winner_ = 0;
    End end_ = Going;
    float after_ = 0;  // seconds since the round ended
    std::array<Mind, kMostPlaces> minds_{};
    std::vector<bool> cleared_;  // of the places of the site, for who takes it back
    std::array<float, kMostPlaces> far_{};  // cm to walk to the spike, from where each one begins
    size_t measured_ = 0;
    float sinceTouch_ = 99;
    bool halfBefore_ = false;  // at the last touch
    int defuser_ = -1;  // of the bots, who goes to the spike
    bool heard_ = false, began_ = false;  // heard_: the attackers know that somebody is defusing
};
