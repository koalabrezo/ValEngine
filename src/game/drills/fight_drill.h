// The training modes: one short fight after the other, each from its own start. The bots of a fight hold their place, come out along their
// ways by themselves, or swing when the one before them dies. Killing all of them goes on to the next fight; dying plays the same one again.
#pragma once
#include "game/drills/drill.h"
#include "game/drills/fight_plan.h"
#include "game/drills/fight_rules.h"
#include "game/drills/hidden_start.h"
#include "game/drills/instincts.h"
#include "game/drills/walker.h"
#include <memory>
#include <random>
#include <set>

class FightDrill : public Drill {
public:
    FightDrill(FightPlan plan, const World& world, std::shared_ptr<const Ways> ways = {});
    static DrillPlace place(const FightPlan& plan);

    static constexpr float kDead = 1.6f;  // seconds on the ground before the same fight again
    int gun = int(BotGun::Vandal);  // of the bots; -1: each one with any of them
    void change(const FightChanges& changes);  // may be done in the middle of a fight
    // Which ones are trained, from the next fight on, by their name in FightPlan::choices. only: a single one; empty: all but those left
    // out. With nothing to train, all of them.
    void pick(const std::set<std::string>& out, const std::string& only = {});
    float made(FightRule r) const;  // as the mode was made
    float rule(FightRule r) const { return changes_[r].value_or(made(r)); }
    bool is(FightRule r) const { return rule(r) > 0; }
    const FightPlan& plan() const { return plan_; }
    const Fight& fight() const { return plan_.fights[now_]; }
    size_t current() const { return now_; }
    bool cleared() const { return cleared_; }

    void reset(unsigned seed) override;
    void playerDied() override;
    void playerBack() override;
    Command steer(Command c) const override;
    void confine(Player& p) override { player_ = p; }
    int number() const override { return streak_; }
    std::vector<std::pair<const char*, std::string>> columns() const override;
    bool over() const override;
    bool attacks() const override { return !plan_.defense; }
    bool holds() const override { return wait_ > 0; }
    std::optional<std::pair<int, int>> score() const override { return std::pair{won_, lost_}; }
    std::optional<float> clock() const override { return {}; }
    int remaining() const override { return left_; }
    News news() const override;
    std::optional<DrillStand> startsAt() const override { return DrillStand{plan_.fights[next_].start, plan_.fights[next_].yaw}; }
    std::string label() const override { return fight().name; }
    const std::vector<Vec3>* trail() const override { return fight().trail.empty() ? nullptr : &fight().trail; }
    std::optional<Vec3> caught() override { return std::exchange(caught_, std::nullopt); }

    void tick(float dt) override;
    std::optional<Vec3> appear(size_t which, const std::vector<Bot>& list, const Vec3& eye) override;
    void prepare(size_t which, Bot& b, float dt) override;
    Command drive(size_t which, const Bot& b, float dt) override;
    bool arrived(size_t, const Bot&) override { return false; }
    void died(size_t which) override;
private:
    // A bot of the fight, before and while it is alive.
    struct Turn {
        bool comes = false, due = false, alive = false;  // due: knows when it comes
        float in = 0;  // seconds until then
        int left = 0;  // times it still comes
        int way = -1;  // the last one
        int tries = -1;  // the one whose start is being moved
        float waits = 0;  // seconds without finding a hidden place
        HiddenStart search;
    };
    struct Actor {
        int turn = -1;  // of turns_; -1: nobody
        std::vector<FightStep> way;  // as in the file, or from another start
        BotGun gun = BotGun::Vandal;
        bool placed = false, fights = false;
        size_t step = 0;  // the last point of the way where it stopped
        float waits = 0, lost = 9, swings = 0;
        DrillSpot leg;  // from there to the next point where it stops
        Walker walker;
        Instincts instincts;
        SpikeRun chase;
        bool chases = false;
        float looksAgain = 0;
        Vec3 post;  // where it stood when it saw the player
        bool stands = false;  // its steps to the side hid it: none until it shot
    };
    void begin();  // the fight next_
    void finish();  // all of them are dead
    bool goesOn() const;
    void choose(bool leaves = false);  // what comes after this one; leaves: also the waves left of it
    void fill();
    void refill();  // after something of the order changed
    bool trains(size_t fight) const;
    float gap() const;  // seconds from the end of this fight to the next one
    float pace() const { return rule(FightRule::Pace) / 100; }
    void nextLeg(Actor& a);
    bool hide(size_t turn, std::vector<int>& free, const Vec3& eye, std::vector<FightStep>& way);  // chooses a way with a start nobody sees
    void leavesOut(size_t turn);  // it has nowhere to come from
    void freeNext(size_t turn);  // those who come after that one
    float between(float a, float b) { return a < b ? std::uniform_real_distribution<float>(a, b)(rng_) : a; }

    FightPlan plan_;
    FightChanges changes_;
    std::set<std::string> out_;
    std::string only_;
    const World* world_;
    std::shared_ptr<const Ways> ways_;
    std::mt19937 rng_{1};
    std::vector<size_t> bag_;  // first fight of each group still to come, the next one at the end
    size_t now_ = 0, next_ = 0;
    std::vector<Turn> turns_;
    std::vector<Actor> actors_;  // by place in the list of the bots
    Player player_;
    std::optional<Vec3> caught_;
    float lead_ = 0, spaced_ = 0, sinceEnd_ = 0;
    bool searched_ = false;  // in this step
    bool dead_ = false, cleared_ = false, hard_ = false;  // hard_: this fight was lost before it was won
    int left_ = 0, streak_ = 0, best_ = 0, won_ = 0, lost_ = 0;
};
