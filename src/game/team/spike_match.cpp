#include "game/team/spike_match.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace {
    float distance2(Vec3 a, Vec3 b) { return dot(a - b, a - b); }
    float toward(Vec3 a, Vec3 b) { return std::atan2(b.y - a.y, b.x - a.x); }
    constexpr float kMap = 32000;
}

SpikeMatch::SpikeMatch(const World& world, std::shared_ptr<const Ways> ways, Bots& bots, Player& human, bool defendFirst)
    : world_(world), ways_(std::move(ways)), bots_(bots), human_(human), defendFirst_(defendFirst) {}

bool SpikeMatch::configure(const std::vector<Vec3>& spawns, const std::vector<BombSite>& sites) {
    if (!ways_ || ways_->empty() || spawns.size() < starts_.size()) return false;
    std::copy_n(spawns.begin(), starts_.size(), starts_.begin());
    for (Vec3& p : starts_) {
        const int node = ways_->nearest(p);
        if (node < 0) return false;
        p = ways_->at(node);
    }
    sites_.clear();
    for (const BombSite& zone : sites) {
        const Vec3 center = (zone.from + zone.to) * .5f - Vec3{0, 0, 44};
        int best = -1;
        for (int j = 0; j < int(ways_->size()); ++j) {
            const Vec3 p = ways_->at(j);
            if (zone.holds(p) && (best < 0 || distance2(p, center) < distance2(ways_->at(best), center))) best = j;
        }
        if (best < 0) continue;
        if (ways_->route(ways_->nearest(starts_[0]), best, kMap).empty() ||
            ways_->route(ways_->nearest(starts_[kTeam]), best, kMap).empty()) continue;
        Site s{zone, ways_->at(best), {}};
        // Cover different approaches from the navigable ring around the plant.
        for (int i = 0; i < kTeam; ++i) {
            const float a = i * 6.2831853f / kTeam;
            const Vec3 wanted = s.plant + Vec3{std::cos(a), std::sin(a), 0} * 550;
            Vec3& post = s.posts[size_t(i)];
            post = s.plant;
            for (int j = 0; j < int(ways_->size()); ++j) {
                const Vec3 p = ways_->at(j), high{0, 0, 115};
                if (distance2(p, wanted) >= distance2(post, wanted) || std::abs(p.z - s.plant.z) > 85) continue;
                if (!world_.raycast(p + high, s.plant + high, true).found) post = p;
            }
        }
        sites_.push_back(s);
    }
    return !sites_.empty();
}

DrillPlace SpikeMatch::place() const {
    DrillPlace p;
    p.start = starts_[size_t(start(attack_))];
    p.yaw = toward(p.start, sites_[site_].plant);
    p.heals = false;
    p.bots.living = kBots;
    p.bots.allies = kFriends;
    p.bots.lifelike = true;
    return p;
}

void SpikeMatch::reset(unsigned seed) {
    rng_.seed(seed);
    ours_ = theirs_ = 0;
    playerBack();
}

void SpikeMatch::playerBack() {
    round_ = ours_ + theirs_ + 1;
    attack_ = (round_ <= kWin - 1) != defendFirst_;
    seats_ = {};
    alive_ = true;
    ended_ = won_ = false;
    since_ = planting_ = 0;
    kills_ = 0;
    left_ = kRound;
    wait_ = kCountdown;
    spike_.reset();
    plantYaw_.reset();
    site_ = rng_() % sites_.size();
    alarm_.reset();
    alert_ = 0;
    carrier_ = attack_ ? Spike::kPlayer : kFriends;
    runner_ = Spike::kNobody;
}

std::optional<Vec3> SpikeMatch::appear(size_t i, const std::vector<Bot>&, const Vec3&) {
    if (i >= kBots || ended_ || std::exchange(seats_[i].spawned, true)) return {};
    return starts_[size_t(start(attacker(i))) + (i < kFriends ? i + 1 : i - kFriends)];
}

int SpikeMatch::count(bool ours) const {
    int n = int(ours && alive_);
    for (size_t i = 0; i < kBots; ++i)
        if ((i < kFriends) == ours && !seats_[i].out) ++n;
    return n;
}

int SpikeMatch::remaining() const { return count(false); }

void SpikeMatch::finish(bool attackersWon, const char* reason) {
    ended_ = true;
    won_ = attackersWon == attack_;
    ++(won_ ? ours_ : theirs_);
    reason_ = reason;
    pause_ = spike_ && spike_->state() == Spike::Exploded ? 6.2f : 3.5f;
    if (spike_ && spike_->state() == Spike::Planted) spike_.reset();
    planting_ = 0;
}

Drill::News SpikeMatch::news() const {
    if (!ended_) return {};
    std::string detail = reason_;
    if (!finished() && round_ == kWin - 1) detail += "  /  SWITCHING SIDES";
    if (!finished() && ours_ == theirs_ && ours_ == kWin - 1) detail += "  /  DECIDING ROUND";
    return {finished() ? (won_ ? "VICTORY" : "DEFEAT") : (won_ ? "ROUND WON" : "ROUND LOST"),
        detail, won_, since_, finished() ? 1.f : pause_ - since_};
}

std::vector<std::pair<const char*, std::string>> SpikeMatch::columns() const {
    return {{"ROUND", std::to_string(round_)}, {"SIDE", attack_ ? "ATK" : "DEF"},
        {"SCORE", std::to_string(ours_) + " - " + std::to_string(theirs_)}};
}

std::string SpikeMatch::objective() const {
    if (finished()) return "MATCH OVER";
    if (ended_) return {};
    if (!attack_ && !spike_ && alarm_) return "CONTACT AT " + sites_[*alarm_].zone.name;
    if (spike_) return (attack_ ? "PROTECT " : "DEFUSE ") + sites_[site_].zone.name;
    if (!attack_) return "DEFEND THE SITES";
    if (carrier_ == Spike::kNobody) return "RECOVER THE SPIKE";
    return (carrying() ? "YOU HAVE THE SPIKE   /   TEAM TO " : "ESCORT TO ") + sites_[site_].zone.name;
}

std::optional<Vec3> SpikeMatch::marker() const {
    if (ended_) return {};
    if (spike_) return spike_->pos();
    if (!attack_) return {};
    if (carrier_ == Spike::kNobody) return dropped_;
    return sites_[site_].plant;
}

std::optional<Vec3> SpikeMatch::knownSpike() const {
    if (ended_) return {};
    if (spike_) return spike_->pos();
    if (!attack_) return {};
    if (carrier_ == Spike::kNobody) return dropped_;
    if (carrying()) return human_.pos;
    if (size_t(carrier_) < bots_.list.size()) return bots_.list[size_t(carrier_)].j.pos;
    return {};
}

void SpikeMatch::drop(Vec3 at) {
    // When the carrier falls off the map, leave it on the nearest walkable ledge.
    int node = ways_->nearest(at);
    if (node < 0) {
        node = 0;
        for (int i = 1; i < int(ways_->size()); ++i)
            if (distance2(at, ways_->at(i)) < distance2(at, ways_->at(node))) node = i;
    }
    dropped_ = ways_->at(node);
    carrier_ = runner_ = Spike::kNobody;
    planting_ = 0;
    plantYaw_.reset();
}

void SpikeMatch::playerDied() {
    alive_ = false;
    if (!ended_ && carrying()) drop(human_.pos);
}

void SpikeMatch::died(size_t i) {
    seats_[i].out = true;
    if (!ended_ && carrier_ == int(i)) drop(bots_.list[i].j.pos);
    if (runner_ == int(i)) runner_ = Spike::kNobody;
}

int SpikeMatch::spectator(int current, int direction) const {
    if (alive_ || ended_ || bots_.list.size() < kFriends) return -1;
    const int step = direction < 0 ? -1 : 1;
    const int first = current < 0 ? (step < 0 ? kFriends - 1 : 0) : current + (direction ? step : 0);
    for (int i = 0; i < kFriends; ++i) {
        const int k = (first + i * step + kFriends) % kFriends;
        if (!seats_[size_t(k)].out && bots_.list[size_t(k)].alive) return k;
    }
    return -1;
}

bool SpikeMatch::takeOver(int which) {
    if (holds() || which < 0 || which >= kFriends || spectator(which, false) != which) return false;
    Bot& b = bots_.list[size_t(which)];
    human_ = b.j;
    // Transfer the seat, never create a sixth teammate or let the old AI return.
    b.alive = b.exists = false;
    seats_[size_t(which)].out = true;
    if (carrier_ == which) carrier_ = Spike::kPlayer;
    if (runner_ == which) runner_ = Spike::kNobody;
    if (spike_) spike_->transfer(which, Spike::kPlayer);
    bots_.rise();
    alive_ = true;
    return true;
}

bool SpikeMatch::canPlant() const {
    if (!alive_ || holds() || !carrying() || !human_.onGround) return false;
    for (const auto& s : sites_) if (s.zone.holds(human_.pos)) return true;
    return false;
}

void SpikeMatch::holdPlant(float yaw) {
    if (canPlant()) plantYaw_ = yaw;
}

int SpikeMatch::closest(bool attackers, Vec3 point) const {
    int which = Spike::kNobody;
    float best = 1e30f;
    for (size_t i = 0; i < bots_.list.size(); ++i) {
        const Bot& b = bots_.list[i];
        if (!b.alive || attacker(i) != attackers) continue;
        const float d = distance2(b.j.pos, point);
        if (d < best) best = d, which = int(i);
    }
    return which;
}

// The attacking group follows its carrier's change of site. Defenders only
// rotate early after a teammate actually sees contact near a site.
void SpikeMatch::coordinate(float dt) {
    if ((alert_ -= dt) <= 0) alarm_.reset();
    const auto nearSite = [&](Vec3 p) -> std::optional<size_t> {
        float nearest = 1850 * 1850;
        std::optional<size_t> site;
        for (size_t j = 0; j < sites_.size(); ++j) {
            const float d = distance2(sites_[j].plant, p);
            if (d < nearest) nearest = d, site = j;
        }
        return site;
    };
    if (carrying())
        if (const auto near = nearSite(human_.pos)) site_ = *near;
    for (size_t i = 0; i < bots_.list.size(); ++i) {
        const Bot& b = bots_.list[i];
        if (!b.alive || attacker(i) || !b.fights()) continue;
        if (const auto near = nearSite(b.j.pos)) {
            alarm_ = near;
            alert_ = 10;
            break;
        }
    }
}

void SpikeMatch::plant(float dt) {
    const auto request = std::exchange(plantYaw_, {});
    if (carrier_ == Spike::kNobody) {
        if (runner_ < 0) runner_ = closest(true, dropped_);
        if (attack_ && alive_ && distance2(human_.pos, dropped_) < 120 * 120) carrier_ = Spike::kPlayer;
        else if (runner_ >= 0 && distance2(bots_.list[size_t(runner_)].j.pos, dropped_) < 120 * 120) carrier_ = runner_;
        if (carrier_ == Spike::kNobody) return;
        runner_ = Spike::kNobody;
    }
    float yaw = 0;
    Vec3 at;
    if (carrying()) {
        if (!request || !canPlant()) {
            planting_ = 0;
            return;
        }
        at = human_.pos;
        yaw = *request;
        for (size_t j = 0; j < sites_.size(); ++j) if (sites_[j].zone.holds(at)) site_ = j;
    } else {
        const Bot& b = bots_.list[size_t(carrier_)];
        if (!b.alive || !b.j.onGround || !sites_[site_].zone.holds(b.j.pos) ||
            (planting_ == 0 && b.fights() && left_ > 6)) {
            planting_ = 0;
            return;
        }
        at = b.j.pos;
        yaw = b.yaw;
        seats_[size_t(carrier_)].busy = true;
    }
    if ((planting_ += dt) < kPlant) return;
    spike_.emplace(SpikeSpot{at, yaw, Spike::kFuse}, attack_);
    planting_ = 0;
    carrier_ = runner_ = Spike::kNobody;
}

void SpikeMatch::defuse(float dt) {
    // A defender already on site can take the job from someone still rotating.
    if (runner_ < 0 || !spike_->reaches(bots_.list[size_t(runner_)].j.pos)) {
        const int near = closest(false, spike_->pos());
        if (runner_ < 0 || (near >= 0 && spike_->reaches(bots_.list[size_t(near)].j.pos))) runner_ = near;
    }
    if (runner_ >= 0 && !spike_->playerAsked()) {
        const auto i = size_t(runner_);
        const Bot& b = bots_.list[i];
        if (b.alive && b.j.onGround && spike_->reaches(b.j.pos) &&
            (!b.fights() || spike_->holder() == runner_ || spike_->left() <= 9)) {
            seats_[i].busy = true;
            spike_->hold(runner_);
        }
    }
    spike_->step(dt);
    if (spike_->state() == Spike::Exploded) finish(true, "SPIKE DETONATED");
    else if (spike_->state() == Spike::Defused) finish(false, "SPIKE DEFUSED");
}

void SpikeMatch::tick(float dt) {
    if (ended_) {
        since_ += dt;
        if (spike_) spike_->step(dt);
        return;
    }
    if (wait_ > 0) {
        wait_ = std::max(0.f, wait_ - dt);
        return;
    }
    for (Seat& seat : seats_) seat.busy = false;
    if (!count(!attack_)) return finish(true, "DEFENDERS ELIMINATED");
    if (spike_) return defuse(dt);
    if (!count(attack_)) return finish(false, "ATTACKERS ELIMINATED");
    left_ = std::max(0.f, left_ - dt);
    coordinate(dt);
    plant(dt);
    if (!spike_ && left_ <= 0) finish(false, "TIME EXPIRED");
}

void SpikeMatch::send(size_t i, const Bot& b, Vec3 goal, float dt) {
    Seat& s = seats_[i];
    s.retry -= dt;
    if (s.goal && distance2(*s.goal, goal) < 1 &&
        (s.retry > 0 || (!s.run.stuck() && (!s.run.there() || distance2(b.j.pos, goal) < 85 * 85)))) return;
    auto path = ways_->walk(world_, b.j.pos, goal, kMap);
    if (path.empty()) path = {goal};
    const Vec3 watch = starts_[size_t(start(!attacker(i)))];
    s.run.begin(std::move(path), toward(goal, watch));
    s.goal = goal;
    s.retry = .8f;
}

void SpikeMatch::prepare(size_t i, Bot& b, float dt) {
    const Seat& seat = seats_[i];
    b.dozes = b.holdsFire = holds() || seat.busy;
    b.plants = !holds() && seat.busy && !spike_ && int(i) == carrier_;
    b.defuses = !holds() && seat.busy && spike_ && int(i) == runner_;
    const bool attacks = attacker(i);
    const size_t defense = alarm_.value_or(i % sites_.size());
    const auto& site = sites_[attacks || spike_ ? site_ : defense];
    Vec3 goal = site.posts[i % kTeam];
    if (int(i) == carrier_) goal = site.plant;
    if (int(i) == runner_) goal = spike_ ? spike_->pos() : dropped_;
    if (wait_ > 0) {
        b.yaw = b.gaze = toward(b.j.pos, goal);
        b.faces = b.yaw;
    } else if (!ended_ && !seat.busy) {
        send(i, b, goal, dt);
        b.faces = seat.run.faces(b.j.pos);
    } else if (b.defuses) b.faces = toward(b.j.pos, goal);
}

Command SpikeMatch::drive(size_t i, const Bot& b, float dt) {
    Command c;
    c.yaw = b.yaw;
    if (holds()) return c;
    if (seats_[i].busy) {
        c.crouch = true;
        return c;
    }
    if (b.fights() && !(spike_ && int(i) == runner_ && spike_->left() <= 10)) return c;
    return seats_[i].run.move(b, dt);
}
