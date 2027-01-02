#include "game/drills/fight_drill.h"
#include "game/ui/language.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace {
    constexpr float kEyes = 165;
    constexpr float kGoesOn = .6f;  // seconds without seeing the player until it walks again
    float flat(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y); }
    float side(const Vec3& from, const Vec3& to) { return std::atan2(to.y - from.y, to.x - from.x); }
}

FightDrill::FightDrill(FightPlan plan, const World& world, std::shared_ptr<const Ways> ways) : plan_(std::move(plan)), world_(&world), ways_(std::move(ways)) {
    begin();
}

DrillPlace FightDrill::place(const FightPlan& plan) {
    DrillPlace p;
    p.start = plan.fights[0].start;
    p.yaw = plan.fights[0].yaw;
    size_t most = 1;
    for (const Fight& f : plan.fights) most = std::max(most, f.bots.size());
    constexpr int kBodies = 3;  // places for the dead ones still on the ground
    p.bots.living = std::min(int(most), FightPlan::kMostAtOnce) + kBodies;
    p.bots.respawn = 0;  // the drill itself says when
    p.bots.hears = false;
    p.bots.lifelike = true;
    p.bots.corpse = 1.2f;
    p.heals = false;  // each fight starts with the whole life
    return p;
}

float FightDrill::made(FightRule r) const {
    switch (r) {
    case FightRule::Hidden: return 1;
    case FightRule::Pace: return 100;
    case FightRule::Gap: {
        // the one of most fights
        std::map<float, int> times;
        for (const Fight& f : plan_.fights) times[f.gap]++;
        return std::max_element(times.begin(), times.end(), [](const auto& a, const auto& b) { return a.second < b.second; })->first;
    }
    case FightRule::Ready: return plan_.first;
    case FightRule::Freeze: return plan_.freeze ? 1.f : 0.f;
    case FightRule::InOrder: return !plan_.shuffle;
    case FightRule::NextAfterDeath: return 0;
    case FightRule::Learn: return plan_.learn;
    }
    return 0;
}

void FightDrill::change(const FightChanges& changes) {
    const bool inOrder = is(FightRule::InOrder);
    changes_ = changes;
    if (is(FightRule::InOrder) != inOrder) refill();
}

void FightDrill::pick(const std::set<std::string>& out, const std::string& only) {
    if (out == out_ && only == only_) return;
    out_ = out;
    only_ = only;
    const auto none = [&] {
        for (size_t i = 0; i < plan_.fights.size(); i++)
            if (trains(i)) return false;
        return true;
    };
    if (none()) only_.clear();
    if (none()) out_.clear();
    refill();
    // the one that was about to come, or to come again
    if ((cleared_ || dead_) && !trains(next_)) choose(true);
}

bool FightDrill::trains(size_t fight) const {
    const std::string& name = plan_.choiceOf(fight);
    return only_.empty() ? !out_.contains(name) : name == only_;
}

void FightDrill::refill() {
    bag_.clear();
    fill();
    // in order, it goes on from where it is
    if (!is(FightRule::InOrder)) return;
    std::vector<size_t> rest = bag_;
    std::erase_if(rest, [&](size_t i) { return i <= std::max(now_, next_); });
    if (!rest.empty()) bag_ = rest;
}

float FightDrill::gap() const { return changes_[FightRule::Gap].value_or(plan_.fights[next_].gap); }

void FightDrill::reset(unsigned seed) {
    rng_.seed(seed);
    streak_ = best_ = won_ = lost_ = 0;
    bag_.clear();
    fill();
    next_ = bag_.back();
    bag_.pop_back();
    hard_ = false;
    begin();
    wait_ = kCountdown;
}

// Every group once, in the order of the file or in any.
void FightDrill::fill() {
    for (size_t i = 0; i < plan_.fights.size(); i++)
        if (plan_.firstOf(i) == i && trains(i)) bag_.push_back(i);
    const bool shuffles = !is(FightRule::InOrder);
    if (shuffles) std::shuffle(bag_.begin(), bag_.end(), rng_);
    else std::reverse(bag_.begin(), bag_.end());
    // never the same one twice in a row
    if (bag_.size() > 1 && plan_.fights[bag_.back()].group == plan_.fights[now_].group && shuffles) std::swap(bag_.back(), bag_.front());
}

void FightDrill::choose(bool leaves) {
    if (!leaves && now_ + 1 < plan_.fights.size() && plan_.fights[now_ + 1].group == plan_.fights[now_].group) {
        next_ = now_ + 1;
        return;
    }
    if (bag_.empty()) fill();
    // one that was lost comes again soon
    if (is(FightRule::Learn) && std::exchange(hard_, false)) {
        const size_t later = std::min(bag_.size(), size_t(3 + rng_() % 4));
        if (trains(now_)) bag_.insert(bag_.end() - std::ptrdiff_t(later), plan_.firstOf(now_));
    }
    hard_ = false;
    next_ = bag_.back();
    bag_.pop_back();
}

void FightDrill::begin() {
    now_ = next_;
    wait_ = 0;
    dead_ = cleared_ = false;
    caught_.reset();
    sinceEnd_ = spaced_ = 0;
    lead_ = rule(FightRule::Ready);
    actors_.clear();
    turns_.clear();
    left_ = 0;
    for (const FightBot& b : fight().bots) {
        Turn t;
        const bool alone = b.after >= 0 && !turns_[size_t(b.after)].comes;
        t.comes = !alone && (b.chance >= 1 || between(0, 1) < b.chance);
        t.left = t.comes ? b.times : 0;
        t.due = b.after < 0;
        t.in = b.held ? 0 : between(b.from, b.until) / pace();
        left_ += t.left;
        turns_.push_back(t);
    }
}

void FightDrill::playerDied() {
    if (dead_) return;
    dead_ = hard_ = true;
    if (!is(FightRule::NextAfterDeath) && trains(now_)) next_ = now_;
    else if (!cleared_) choose(true);
    sinceEnd_ = 0;
    lost_++;
}

void FightDrill::playerBack() {
    if (dead_) streak_ = 0;
    begin();
}

// The next wave of the same place: the player stays where they are.
bool FightDrill::goesOn() const { return plan_.reach > 0 && cleared_ && !dead_ && next_ == now_ + 1 && plan_.fights[next_].group == fight().group; }

bool FightDrill::over() const { return dead_ ? sinceEnd_ > kDead : cleared_ && !goesOn() && sinceEnd_ >= gap(); }

Command FightDrill::steer(Command c) const {
    if (wait_ <= 0 && !(is(FightRule::Freeze) && lead_ > 0)) return c;
    c.forward = c.side = 0;
    c.jump = false;
    return c;
}

std::vector<std::pair<const char*, std::string>> FightDrill::columns() const {
    return {{tr("FIGHTS WON"), std::to_string(won_)}, {tr("LOST"), std::to_string(lost_)}, {tr("KILLS IN A ROW"), std::to_string(best_)}};
}

Drill::News FightDrill::news() const {
    if (!dead_) return {};
    return {"YOU DIED", tr(next_ == now_ ? "SAME FIGHT AGAIN" : "NEXT FIGHT"), false, sinceEnd_, std::max(0.f, kDead - sinceEnd_)};
}

void FightDrill::tick(float dt) {
    searched_ = false;
    if (wait_ > 0) {
        wait_ = std::max(0.f, wait_ - dt);
        return;
    }
    if (dead_ || cleared_) {
        sinceEnd_ += dt;
        if (goesOn() && sinceEnd_ >= gap()) begin(), lead_ = 0;
        return;
    }
    if (left_ <= 0) return finish();
    if (lead_ > 0) {
        lead_ -= dt;
        return;
    }
    spaced_ -= dt;
    for (Turn& t : turns_)
        if (t.due && !t.alive) {
            t.in -= dt;
            if (t.tries >= 0) t.waits += dt;
        }
}

std::optional<Vec3> FightDrill::appear(size_t which, const std::vector<Bot>& list, const Vec3& eye) {
    const bool hidesSpawns = is(FightRule::Hidden);
    if (which >= actors_.size()) actors_.resize(which + 1);
    if (actors_[which].turn >= 0) died(which);  // fell out of the map: it counts as gone
    if (dead_ || cleared_) return {};
    for (size_t i = 0; i < turns_.size(); i++) {
        Turn& t = turns_[i];
        const FightBot& b = fight().bots[i];
        if (!t.due || t.alive || t.left <= 0) continue;
        // those who hold are there from the start, also during the countdown
        if (!b.held && (wait_ > 0 || lead_ > 0 || t.in > 0 || spaced_ > 0)) continue;
        std::vector<int> free;
        for (size_t w = 0; w < b.ways.size(); w++)
            if (std::none_of(list.begin(), list.end(), [&](const Bot& o) { return o.alive && flat(o.j.pos, b.ways[w][0].at) < 80 && std::fabs(o.j.pos.z - b.ways[w][0].at.z) < 150; }))
                free.push_back(int(w));
        if (free.size() > 1) std::erase(free, t.way);
        if (free.empty()) {
            // next to somebody who already stands in the only place there is: it does not come
            if (b.with >= 0) left_ -= std::exchange(t.left, 0);
            continue;
        }
        std::vector<FightStep> way;
        if (!b.held && hidesSpawns) {
            if (!hide(i, free, eye, way)) continue;
        } else {
            // one that holds another place, if there is one the player does not see yet
            if (std::vector<int> hidden = free; hidesSpawns && std::erase_if(hidden, [&](int w) { return showsBody(*world_, b.ways[size_t(w)][0].at, eye); }) && !hidden.empty()) free = hidden;
            t.way = free[rng_() % free.size()];
            way = b.ways[size_t(t.way)];
        }
        t.alive = true;
        spaced_ = b.held ? 0 : plan_.spacing / pace();
        Actor a;
        a.turn = int(i);
        a.gun = BotGun(gun >= 0 ? gun : int(rng_() % kBotGuns));
        a.way = std::move(way);
        a.instincts.begin(rng_);
        a.swings = between(0, .2f);
        actors_[which] = a;
        Actor& put = actors_[which];
        put.leg.pos = put.way[0].at;
        put.waits = put.way[0].wait;
        return put.leg.pos;
    }
    return {};
}

bool FightDrill::hide(size_t turn, std::vector<int>& free, const Vec3& eye, std::vector<FightStep>& way) {
    constexpr float kPatience = 4;
    Turn& t = turns_[turn];
    const FightBot& b = fight().bots[turn];
    std::vector<int> hidden;
    for (const int w : free)
        if (!showsBody(*world_, b.ways[size_t(w)][0].at, eye)) hidden.push_back(w);
    if (!hidden.empty()) {
        t.way = hidden[rng_() % hidden.size()];
        way = b.ways[size_t(t.way)];
        t.tries = -1;
        t.waits = 0;
        return true;
    }
    if (searched_) return false;  // the search of another one already took its part of this step
    searched_ = true;
    if (std::find(free.begin(), free.end(), t.tries) == free.end()) {
        t.tries = free[rng_() % free.size()];
        t.search.begin();
    }
    way = b.ways[size_t(t.tries)];
    const HiddenStart::Result r = t.search.look(*world_, eye, way);
    if (r == HiddenStart::Result::Found) {
        t.way = std::exchange(t.tries, -1);
        t.waits = 0;
        return true;
    }
    if (r == HiddenStart::Result::None) {
        // then the next way, and all of them again: the player may have moved
        t.tries = free[size_t(std::find(free.begin(), free.end(), t.tries) - free.begin() + 1) % free.size()];
        t.search.begin();
        if (t.waits > kPatience) leavesOut(turn);
    }
    return false;
}

void FightDrill::leavesOut(size_t turn) {
    left_ -= std::exchange(turns_[turn].left, 0);
    turns_[turn].tries = -1;
    freeNext(turn);
}

void FightDrill::freeNext(size_t turn) {
    for (size_t i = 0; i < turns_.size(); i++) {
        const FightBot& o = fight().bots[i];
        if (o.after != int(turn) || turns_[i].due) continue;
        turns_[i].due = true;
        turns_[i].in = between(o.delayLeast, o.delayMost) / pace();
    }
}

// From where it stopped to the next point where it waits, or to the end.
void FightDrill::nextLeg(Actor& a) {
    const auto& way = a.way;
    a.walker = {};
    a.leg = {};
    a.leg.pos = way[a.step].at;
    while (a.step + 1 < way.size()) {
        a.leg.path.push_back(way[++a.step].at);
        if (way[a.step].wait > 0) break;
    }
    a.waits = way[a.step].wait;
    const Vec3& end = a.leg.path.empty() ? a.leg.pos : a.leg.path.back();
    a.leg.yaw = side(end, fight().start);
}

void FightDrill::prepare(size_t which, Bot& b, float dt) {
    if (which >= actors_.size() || actors_[which].turn < 0) return;
    Actor& a = actors_[which];
    const FightBot& who = fight().bots[size_t(a.turn)];
    const bool ended = dead_ || cleared_, rushes = plan_.reach > 0;
    b.gun = a.gun;
    b.weaponFactor = who.hurry;
    b.holdsFire = ended || rushes || wait_ > 0 || horizontalSpeed(b.j) > 60 || !b.j.onGround;
    b.dozes = ended || rushes || wait_ > 0;
    // ahead while it runs behind cover; to the corner of the player from a little before the end
    const Vec3 eyes = b.j.pos + Vec3{0, 0, kEyes}, at = fight().start + Vec3{0, 0, kEyes};
    const bool near = a.walker.there || a.leg.path.empty() || world_->sees(eyes, at) || flat(b.j.pos, a.leg.path.back()) < 300;
    b.faces = a.chases ? a.chase.faces(b.j.pos) : near ? side(b.j.pos, at) : side(b.j.pos, a.leg.path[std::min(a.walker.next, a.leg.path.size() - 1)]);
    b.nods = near && !a.chases ? std::atan2(at.z - eyes.z, std::max(100.f, flat(at, eyes))) : 0;
    if (!a.placed) {
        a.placed = true;
        b.yaw = b.gaze = b.motion.look = b.motion.feet = *b.faces;
        b.before = b.motion;
    }
    const bool sees = b.fights();
    a.lost = sees ? 0 : a.lost + dt;
    if (sees) a.swings -= dt;
    if (sees && !a.fights) a.post = b.j.pos;
    a.fights = sees || (a.fights && a.lost < kGoesOn);
    if (!a.fights) a.instincts.calm();
    if (rushes && !ended && b.alive && flat(b.j.pos, player_.pos) < plan_.reach && std::fabs(b.j.pos.z - player_.pos.z) < 150 && !caught_) caught_ = b.j.pos;
}

Command FightDrill::drive(size_t which, const Bot& b, float dt) {
    Command still;
    still.yaw = b.yaw;
    if (which >= actors_.size() || actors_[which].turn < 0 || dead_ || cleared_ || wait_ > 0) return still;
    Actor& a = actors_[which];
    bool there = a.leg.path.empty() || a.walker.there;
    const bool last = a.step + 1 >= a.way.size();
    // it waits where it was told to, and goes on
    if (there && !last && !a.fights && (a.waits -= dt) <= 0) nextLeg(a), there = a.leg.path.empty();
    if (plan_.reach > 0) {
        // after the player, also when they left the place
        if (!there) return a.walker.move(a.leg, b, dt);
        if (!last) return still;
        if ((a.looksAgain -= dt) <= 0) {
            a.looksAgain = .5f;
            std::vector<Vec3> path;
            if (ways_ && world_->raycast(b.j.pos + Vec3{0, 0, 60}, player_.pos + Vec3{0, 0, 60}, true).found) path = ways_->walk(*world_, b.j.pos, player_.pos);
            if (path.empty()) path = {player_.pos};
            a.chases = a.chase.begin(std::move(path), side(b.j.pos, player_.pos));
        }
        return a.chases ? a.chase.move(b, dt) : still;
    }
    if (a.fights && b.j.onGround && (there || a.swings <= 0)) {
        if (a.lost <= 0) return a.stands && b.nShot == 0 ? still : a.instincts.fight(b, *world_, false, dt);
        // the steps to the side before its first bullet took it behind its own corner: back to where it saw the player
        if (b.nShot == 0 && flat(b.j.pos, a.post) > 20) {
            a.stands = true;
            const float way = side(b.j.pos, a.post) - b.yaw;
            still.forward = std::cos(way);
            still.side = std::sin(way);
        }
        return still;
    }
    return there ? still : a.walker.move(a.leg, b, dt);
}

void FightDrill::died(size_t which) {
    if (which >= actors_.size() || actors_[which].turn < 0) return;
    const int who = std::exchange(actors_[which].turn, -1);
    Turn& t = turns_[size_t(who)];
    const FightBot& b = fight().bots[size_t(who)];
    t.alive = false;
    t.left--;
    left_--;
    t.in = between(b.againLeast, b.againMost) / pace();
    best_ = std::max(best_, ++streak_);
    freeNext(size_t(who));
    if (left_ <= 0) finish();
}

void FightDrill::finish() {
    if (dead_ || cleared_) return;
    cleared_ = true;
    sinceEnd_ = 0;
    won_++;
    choose();
}
