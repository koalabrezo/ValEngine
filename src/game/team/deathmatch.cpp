#include "game/team/deathmatch.h"
#include "game/modes/game_mode.h"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace {
    float dist2(Vec3 a, Vec3 b) { return dot(a - b, a - b); }
    float towards(Vec3 a, Vec3 b) { return std::atan2(b.y - a.y, b.x - a.x); }
}

LocalDeathmatch::LocalDeathmatch(const World& world, std::shared_ptr<const Ways> ways, Bots& bots, Player& human, float& life, bool team, bool duel, float half)
    : world_(world), ways_(std::move(ways)), bots_(bots), human_(human), life_(life), team_(team && !duel),duel_(duel),half_(half),
      seats_(duel ? 2 : team ? 10 : 14), routes_(seats_.size() - 1) {
    for (int i = 0; i < int(ways_->size()); ++i) center_ = center_ + ways_->at(i);
    center_ = center_ * (1.f / float(ways_->size()));
}

DrillPlace LocalDeathmatch::place() const {
    DrillPlace p;
    p.start = spawn_;
    // Favor the center, but face an open lane if a wall is right in front.
    const float home = towards(p.start, center_);
    float best = -1;
    const Vec3 from = p.start + Vec3{0, 0, 150};
    for (int i = -8; i < 8; ++i) {
        const float delta = float(i) * .39269908f, a = home + delta;
        const auto hit = world_.raycast(from, from + Vec3{std::cos(a), std::sin(a), 0} * 1400, true);
        const float score = (hit.found ? hit.t : 1.f) + .25f * std::cos(delta);
        if (score > best) best = score, p.yaw = a;
    }
    p.heals = false;
    auto& r = p.bots;
    r.living = int(routes_.size());
    r.allies = team_ ? 4 : 0;
    r.freeForAll = !team_;
    r.lifelike = true;
    r.respawn = kRespawn;
    r.corpse = 1;
    r.guns = {BotGun::Vandal, BotGun::Phantom, BotGun::Vandal, BotGun::Guardian, BotGun::Sheriff, BotGun::Phantom};
    if(duel_) {
        p.yaw=towards(p.start,rival_);
        r.guns={BotGun::Vandal};
        r.shootBack=r.armor=true;
    }
    return p;
}

void LocalDeathmatch::reset(unsigned seed) {
    rng_.seed(seed);
    seats_.assign(seats_.size(), {});
    routes_.assign(routes_.size(), {});
    packs_.clear();
    winner_ = -1;
    since_ = 0;
    heals_ = 0;
    between_=false;
    wait_ = kCountdown;
    playerBack();
}

// Sample navigable locations, favoring cover from the nearest enemy and enough space
// for a fresh duel. Keep each side near its own half in team play.
Vec3 LocalDeathmatch::spawnPoint(int who) {
    Vec3 best;
    float high = -1e20f;
    const Vec3 head{0, 0, 150};
    for (int n = 0; n < 48; ++n) {
        const auto id = int(rng_() % ways_->size());
        if (ways_->around(id).size() < 3) continue;
        const Vec3 p = ways_->at(id);
        float nearest = 1e9f, space = 1e9f;
        Vec3 threat;
        const auto consider = [&](int other, Vec3 from) {
            const float d = dist2(p, from);
            space = std::min(space, d);
            if (team_ && (who < 4) == (other < 4)) return;
            if (d < nearest) nearest = d, threat = from;
        };
        if (who != Bot::kPlayer && !dead_) consider(Bot::kPlayer, human_.pos);
        for (size_t i = 0; i < bots_.list.size(); ++i)
            if (bots_.list[i].alive && int(i) != who) consider(int(i), bots_.list[i].j.pos);
        float score = std::min(2500.f, std::sqrt(nearest)) + std::min(500.f, std::sqrt(space));
        if (team_ && (p.y > center_.y) != (who < 4)) score -= 1650;
        if (space < 190 * 190) score -= 8000;
        if (nearest < 3500 * 3500 && world_.sees(p + head, threat + head)) score -= 2000;
        if (score > high) high = score, best = p;
    }
    return high > -1e19f ? best : ways_->at(0);
}

void LocalDeathmatch::duelSpawns() {
    // Swap ends every point. Start in opposite, connected pockets.
    const auto [mine,theirs]=*score();
    const float sign=(mine+theirs)%2==0?1.f:-1.f;
    if(half_>0) {
        const float side=150.f*(int(rng_()%3)-1);
        spawn_={sign*(270-half_),side,0};
        rival_=spawn_*-1.f;
        return;
    }
    Vec3 a=ways_->at(0), b=a;
    float best=-1;
    for(int k=0;k<64;++k) {
        const int i=int(rng_()%ways_->size()), j=int(rng_()%ways_->size());
        const auto p=ways_->at(i), q=ways_->at(j);
        if(ways_->around(i).size()<4 || ways_->around(j).size()<4) continue;
        const float distance=std::sqrt(dist2(p,q));
        const float score=4500-std::abs(3700-distance)+(world_.sees(p+Vec3{0,0,145},q+Vec3{0,0,145})?0:900);
        if(distance<700 || score<best || ways_->route(i,j,8500).empty() || ways_->route(j,i,8500).empty()) continue;
        best=score; a=p; b=q;
    }
    spawn_=sign>0?a:b;
    rival_=sign>0?b:a;
}

void LocalDeathmatch::playerBack() {
    dead_ = false;
    respawn_ = 0;
    if(duel_) {
        if(between_) wait_=1;
        between_=false;
        duelSpawns();
    } else spawn_ = spawnPoint(Bot::kPlayer);
}

std::optional<Vec3> LocalDeathmatch::appear(size_t i, const std::vector<Bot>&, const Vec3&) {
    if (finished() || i >= routes_.size()) return {};
    routes_[i] = {};
    if(duel_) return between_?std::optional<Vec3>{}:rival_;
    return spawnPoint(int(i));
}

void LocalDeathmatch::drop(Vec3 feet) {
    if (duel_ || holds()) return;
    const int node = ways_->nearest(feet);
    if (node < 0) return;
    const Vec3 floor = ways_->at(node);
    const Vec3 above = feet + Vec3{0, 0, 20};
    const auto hit = world_.raycast(above, above - Vec3{0, 0, 240}, true);
    packs_.push_back({hit.found ? above - Vec3{0, 0, hit.t * 240} : floor});
}

void LocalDeathmatch::died(size_t i) {
    if (finished() || i >= routes_.size()) return;
    ++seats_[i + 1].deaths;
    drop(bots_.list[i].j.pos);
}

void LocalDeathmatch::playerDied() {
    if (dead_ || finished()) return;
    dead_ = true;
    respawn_ = kRespawn;
    ++seats_[0].deaths;
    drop(human_.pos);
}

std::optional<std::pair<int, int>> LocalDeathmatch::score() const {
    int a = 0, b = 0;
    for (size_t i = 0; i < seats_.size(); ++i) {
        if (team_) (i < 5 ? a : b) += seats_[i].kills;
        else if (!i) a = seats_[0].kills;
        else b = std::max(b, seats_[i].kills);
    }
    return std::pair{a, b};
}

void LocalDeathmatch::frag(int who) {
    if (holds() || who < Bot::kPlayer || who >= int(routes_.size())) return;
    ++seats_[size_t(who + 1)].kills;
    auto [a, b] = *score();
    if (std::max(a, b) >= target()) winner_ = who + 1;
    else if(duel_) {
        between_=dead_=true;
        respawn_=1.25f;
    }
}

std::vector<int> LocalDeathmatch::order() const {
    std::vector<int> indices(seats_.size());
    std::iota(indices.begin(), indices.end(), 0);
    std::stable_sort(indices.begin(), indices.end(), [&](int a, int b) {
        if (team_ && (a < 5) != (b < 5)) return a < 5;
        auto& x = seats_[a];
        auto& y = seats_[b];
        return x.kills != y.kills ? x.kills > y.kills : x.deaths < y.deaths;
    });
    return indices;
}

Drill::News LocalDeathmatch::news() const {
    if (!finished()) return {};
    const bool won = winner_ == 0 || (team_ && winner_ < 5);
    return {won ? "VICTORY" : "DEFEAT", duel_ ? "ESCARMOUCHE   /   1V1" : team_ ? "TEAM DEATHMATCH   /   100 KILLS" : "DEATHMATCH   /   100 KILLS", won, since_, 1};
}

std::vector<std::pair<const char*, std::string>> LocalDeathmatch::columns() const {
    auto [a, b] = *score();
    return {{"SCORE", std::to_string(a) + " - " + std::to_string(b)}, {"GOAL", std::to_string(target())}};
}

bool LocalDeathmatch::inReach(Vec3 feet, Vec3 point) const {
    constexpr Vec3 lift{0, 0, 42};
    return dist2(feet, point) < 105 * 105 && std::abs(feet.z - point.z) < 65 &&
        !world_.raycast(feet + lift, point + lift, true).found;
}

void LocalDeathmatch::tick(float dt) {
    if (finished()) { since_ += dt; return; }
    if (wait_ > 0) { wait_ = std::max(0.f, wait_ - dt); return; }
    if (dead_) respawn_ = std::max(0.f, respawn_ - dt);
    std::erase_if(packs_, [&](Pack& pack) {
        if ((pack.left -= dt) <= 0) return true;
        if (!dead_ && life_ > 0 && life_ < kFullLife && inReach(human_.pos, pack.point)) {
            life_ = kFullLife;
            ++heals_;
            return true;
        }
        for (Bot& b : bots_.list)
            if (b.alive && b.life < kFullLife && inReach(b.j.pos, pack.point)) {
                b.life = kFullLife;
                return true;
            }
        return false;
    });
}

void LocalDeathmatch::prepare(size_t i, Bot& b, float dt) {
    b.dozes = b.holdsFire = holds();
    if (holds()) {
        if (!finished()) b.motion.feet = b.yaw = b.gaze = towards(b.j.pos, center_);
        return;
    }
    auto& r = routes_[i];
    r.retry -= dt;
    if (b.fights()) return;
    if ((r.walking && (r.run.stuck() || r.run.there())) || r.retry <= 0) {
        std::optional<Vec3> heal;
        float range = 1550 * 1550;
        if (b.life < kFullLife)
            for (const Pack& p : packs_) {
                const float d = dist2(p.point, b.j.pos);
                if (d < range && d < p.left * p.left * 400 * 400) heal = p.point, range = d;
            }
        // Patrol longer lanes, with regular crossings of the center.
        Vec3 goal = ways_->at(int(rng_() % ways_->size()));
        if (team_ || rng_() % 3 == 0) {
            for (int j = 0; j < 8; ++j) {
                const Vec3 p = ways_->at(int(rng_() % ways_->size()));
                if (std::abs(p.y - center_.y) < 1700) { goal = p; break; }
            }
        }
        if(duel_) {
            // Search nearby lanes and close the distance until the normal vision AI takes over.
            const float dx=(float(int(rng_()%3))-1)*300,dy=(float(int(rng_()%5))-2)*260;
            const int near=ways_->nearest(human_.pos+Vec3{dx,dy,0});
            goal=near<0?human_.pos:ways_->at(near);
        }
        if (heal) goal = *heal;
        auto path = ways_->walk(world_, b.j.pos, goal, 32000);
        r.walking = !path.empty() && r.run.begin(std::move(path), towards(goal, center_));
        r.retry = r.walking ? (duel_ ? 1.65f : heal ? 2.f : b.life < kFullLife ? 1.65f : 12.f) : .45f;
    }
    if (r.walking) b.faces = r.run.faces(b.j.pos);
}

Command LocalDeathmatch::drive(size_t i, const Bot& b, float dt) {
    Command c;
    c.yaw = b.yaw;
    if (holds() || b.fights() || !routes_[i].walking) return c;
    return routes_[i].run.move(b, dt);
}
