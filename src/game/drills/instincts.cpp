#include "game/drills/instincts.h"
#include <algorithm>
#include <cmath>
#include <unordered_set>
#include <utility>

namespace {
    constexpr float kView = .96f;  // half of what a bot sees ahead, in radians, as in Bots::watch
    float away(const Vec3& v) { return std::sqrt(dot(v, v)); }
}

float headLevel(const World& world, const Vec3& eyes, float yaw) {
    constexpr float kFrom = 400, kEach = 200, kUntil = 2600, kBelow = 900;
    const Vec3 ahead{std::cos(yaw), std::sin(yaw), 0};
    float pitch = 0;
    for (float d = kFrom; d <= kUntil; d += kEach) {
        const Vec3 over = eyes + ahead * d;
        if (!world.isOpen(eyes, over)) break;
        const RayHit ground = world.raycast(over, over - Vec3{0, 0, kBelow});
        if (!ground.found) continue;
        const Vec3 head = over + Vec3{0, 0, Instincts::kEyes - kBelow * ground.t};
        if (world.isOpen(eyes, head)) pitch = std::atan2(head.z - eyes.z, d);
    }
    return pitch;
}

std::optional<Vec3> comesOut(const World& world, const Vec3& eyes, const Vec3& heard) {
    constexpr float kEach = 60, kMost = 480;
    if (world.isOpen(eyes, heard)) return heard;
    const float g = std::atan2(heard.y - eyes.y, heard.x - eyes.x);
    const Vec3 right{-std::sin(g), std::cos(g), 0};
    for (float off = kEach; off <= kMost; off += kEach)
        for (float side : {1.f, -1.f}) {
            const Vec3 p = heard + right * (off * side);
            // somewhere it can walk to from there, not on the other side of a wall
            if (world.isOpen(eyes, p) && !world.raycast(heard, p, true).found) return p;
        }
    return {};
}

Vec3 towards(const World& world, const Vec3& eyes, const Vec3& heard) {
    constexpr float kEach = .21f, kOpen = 450, kLooks = 900;  // radians; cm
    constexpr int kTries = 5;
    const float g = std::atan2(heard.y - eyes.y, heard.x - eyes.x);
    const auto along = [&](float yaw) { return eyes + Vec3{std::cos(yaw), std::sin(yaw), 0} * kLooks; };
    for (int k = 0; k <= kTries; k++)
        for (float side : {1.f, -1.f}) {
            const Vec3 to = along(g + side * float(k) * kEach);
            if (const RayHit wall = world.raycast(eyes, to); !wall.found || wall.t * kLooks > kOpen) return to;
        }
    return along(g);
}

void Instincts::begin(std::mt19937& rng) {
    std::uniform_real_distribution<float> u(0, 1);
    *this = {};
    ducks_ = u(rng) < .3f;
    side_ = u(rng) < .5f ? 1.f : -1.f;
    every_ = .22f + .2f * u(rng);
    slow_ = .18f + .3f * u(rng);
    keen_ = u(rng) < .6f;
    luck_ = u(rng);
    step_ = rng() % 16;
}

// Begins to look for where the player would come into sight from the place they should be in; seek does it, a little each step.
void Instincts::seekFrom(const Vec3& eyes, float yaw) {
    search_.emplace();
    search_->place = place_;
    search_->eyes = eyes;
    search_->yaw = yaw;
    search_->walked[place_] = 0;
    search_->next.push({0.f, place_});
}

// That place or, whichever way they go from it, the first point that can be seen from here, through a window as well as through a door.
// Empty when it is behind a wall on the side the bot already watches, with nothing better to look at. true: it is over, and aim_ has it.
bool Instincts::seek(const Awareness& mind) {
    constexpr float kFar = 9000, kAround = 2200, kClose = 80, kBit = 350;  // cm of walking; kBit: as good as the nearest one
    constexpr int kMost = 1200, kEach = 32;  // places, each with a ray: in all, and in one step
    Search& s = *search_;
    const World& world = mind.world();
    const Ways& ways = mind.ways();
    const Vec3 up{0, 0, kEyes}, at = ways.at(s.place) + up, eyes = s.eyes;
    const auto ends = [&](const std::optional<Vec3>& p) { return aim_ = p, true; };
    if (!s.tried && world.isOpen(eyes, at)) return ends(at);
    const Vec3 to = eyes - up;  // of two that are as near, the one on their way here
    const auto flat = [](const Vec3& p, const Vec3& q) { return std::hypot(p.x - q.x, p.y - q.y); };
    for (int n = 0; !s.next.empty() && s.tried < kMost; n++) {
        if (n == kEach) return false;
        const auto [far, i] = s.next.top();
        s.next.pop();
        if (far > std::min(kAround, s.first + kBit)) break;
        s.tried++;
        if (far > s.walked[i]) continue;
        if (const Vec3 p = ways.at(i) + up; flat(p, eyes) > kClose && world.isOpen(eyes, p)) {
            s.first = std::min(s.first, far);
            if (const float worth = far + flat(p, to) * .5f; worth < s.least) s.least = worth, s.best = p;
            continue;  // past it they are already in sight
        }
        for (int k : ways.around(i)) {
            const float then = far + flat(ways.at(i), ways.at(k));
            if (const auto known = s.walked.find(k); known == s.walked.end() || then < known->second - .01f) s.walked[k] = then, s.next.push({then, k});
        }
    }
    if (s.best) return ends(s.best);
    for (int i : ways.route(s.place, ways.nearest(eyes - up), kFar))
        if (const Vec3 p = ways.at(i) + up; away(p - eyes) > kClose && world.isOpen(eyes, p)) return ends(p);
    if (const auto beside = comesOut(world, eyes, at)) return ends(beside);
    if (std::fabs(std::remainder(std::atan2(at.y - eyes.y, at.x - eyes.x) - s.yaw, 6.2831853f)) < kView) return ends({});
    return ends(towards(world, eyes, at));
}

std::optional<Vec3> Instincts::ahead(const Awareness& mind, const Vec3& eyes, const Vec3& vel, bool goes) const {
    constexpr float kFar = 9000, kClose = 80, kSoon = .6f;  // cm; seconds
    const World& world = mind.world();
    const Ways& ways = mind.ways();
    const Vec3 up{0, 0, kEyes}, at = ways.at(place_) + up;
    if (std::hypot(vel.x, vel.y) < 100) return {};
    for (const float t : {kSoon / 3, kSoon * 2 / 3, kSoon})
        if (const Vec3 next = eyes + Vec3{vel.x, vel.y, 0} * t; world.isOpen(eyes, next) && world.isOpen(next, at)) return at;
    if (goes)
        for (int i : ways.route(place_, ways.nearest(eyes - up), kFar))
            if (const Vec3 p = ways.at(i) + up; away(p - eyes) > kClose && world.isOpen(eyes, p)) return p;
    return {};
}

void Instincts::watch(Bot& b, const Awareness& mind, const Vec3& eyes, float yaw, float pitch, bool looks, bool goes) {
    constexpr float kFar = 3500, kFloor = 450, kClose = 1400, kTold = .25f, kMoves = 60;  // cm; kTold: seconds more to hear it from another one
    const Awareness::News* news = looks ? mind.news() : nullptr;
    if (!news) {
        aim_.reset();
        noticed_.reset();
        pending_ = knows_;
        aimedAt_ = place_ = -1;
        search_.reset();
    } else if (news->number != pending_ && news->number != knows_) {
        const Vec3 d = news->at - eyes;
        const bool hears = away(d) < news->reach && std::fabs(d.z) < kFloor;
        // one of the steps after the other does not make it start over
        if (pending_ == knows_) turnsIn_ = hears ? slow_ : slow_ + kTold;
        pending_ = news->number;
    }
    if (news && pending_ != knows_ && (turnsIn_ -= kStep) <= 0) {
        knows_ = pending_;
        const float far = away(news->at - eyes);
        const bool ahead = std::fabs(std::remainder(std::atan2(news->at.y - eyes.y, news->at.x - eyes.x) - yaw, 6.2831853f)) < kView;
        if (far < kFar && (keen_ || ahead || far < kClose || (news->kind != Awareness::Steps && news->kind != Awareness::Seen))) {
            noticed_ = news->kind;
            place_ = mind.expected();
            step_ = 15;
        }
    }
    if (++step_ % 16 == 0 && news && place_ >= 0) {
        place_ = mind.expected(place_);
        if (place_ < 0) aim_.reset(), search_.reset(), aimedAt_ = -1;
        else if (place_ != aimedAt_ || away(eyes - aimedFrom_) > kMoves) {
            if (const auto next = ahead(mind, eyes, b.j.vel, goes)) {
                aim_ = next;
                search_.reset();
                aimedAt_ = place_;
                aimedFrom_ = eyes;
            } else if (!search_) seekFrom(eyes, yaw);  // one that began goes on to its end, or who walks would never finish it
        }
    }
    if (search_ && seek(mind)) {
        aimedAt_ = search_->place;
        aimedFrom_ = search_->eyes;
        search_.reset();
    }
    if (!aim_) {
        b.faces = yaw;
        b.nods = pitch;
        return;
    }
    const Vec3 d = *aim_ - eyes;
    b.faces = std::atan2(d.y, d.x);
    b.nods = std::atan2(d.z, std::max(60.f, std::hypot(d.x, d.y)));
}

void Reaction::step(const Bot& b, const Awareness& mind, Instincts& instincts, bool leaves, const std::optional<Vec3>& home, float dt, std::mt19937& rng) {
    constexpr float kLosesIt = .35f, kNear = 2600;  // seconds; cm of walking to where they should be
    const auto between = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };
    auto news = instincts.noticed();
    if (b.fights()) {
        sawIt_ = true;
        lost_ = 0;
        if (does_ == Holds) left_ = std::max(left_, .8f);
        if (!pushes()) return;
        const bool loses = b.reloads() || (b.life < 75 && b.motion.hit < .2f);
        if (loses && !peek_.on() && !std::exchange(backs_, true) && between(0, 1) < .1f + .6f * b.skill) peek_.fallBack(b, mind.world());
        if (peek_.on() && !peek_.hides()) {
            if (peek_.crouches()) instincts.duck(between(.4f, .6f));
            peek_.settle();
        }
        return;
    }
    if (sawIt_ && (lost_ += dt) > kLosesIt) sawIt_ = false, news = Awareness::Seen;
    if (does_ == Holds && (left_ -= dt) <= 0) {
        does_ = Nothing;
        if (away_ && home) {
            const float yaw = b.yaw;
            does_ = run_.begin(mind.ways().walk(mind.world(), b.j.pos, *home), yaw) ? Returns : Nothing;
        }
    }
    if (does_ == Goes && (run_.there() || run_.stuck())) hold(hides_ ? between(5, 9) : between(1, 2.5f));
    if (does_ == Returns && (run_.there() || run_.stuck())) does_ = Nothing, away_ = false;
    if (pushes() && !peek_.on())
        if (const int at = mind.expected(instincts.place()); at >= 0) peek_.begin(b, mind.world(), run_.path(), run_.next(), mind.ways().at(at), rng);
    if (!news || !b.j.onGround || *news == Awareness::Defuse || flees() || peek_.on()) return;
    // of each 100, by kind of news: how many go for it, and how many wait for them where they are
    struct Share { int goes, holds; };
    constexpr Share kShares[] = {{8, 40}, {12, 45}, {0, 0}, {32, 40}, {50, 32}};
    const Share share = kShares[*news];
    const int place = mind.expected(instincts.place()), roll = int(rng() % 100);
    if (place < 0) return;
    if (leaves && roll < share.goes) {
        const Vec3 at = mind.ways().at(place), d = at - b.j.pos;
        if (SpikeRun run; run.begin(mind.ways().walk(mind.world(), b.j.pos, at, kNear), std::atan2(d.y, d.x))) {
            run_ = run;
            peek_.forget();
            backs_ = false;
            does_ = Goes;
            away_ = true;
            hides_ = false;
            return;
        }
    }
    if (does_ != Goes && roll < share.goes + share.holds && std::hypot(mind.ways().at(place).x - b.j.pos.x, mind.ways().at(place).y - b.j.pos.y) < kNear) hold(between(.8f, 2.4f));
}

Command Reaction::move(const Bot& b, float dt) {
    if (does_ == Goes && peek_.on()) {
        const Command c = peek_.move(b, dt);
        if (peek_.takePassed()) run_.pass(peek_.corner());
        return c;
    }
    if (does_ == Goes || does_ == Returns) return run_.move(b, dt);
    Command c;
    c.yaw = b.yaw;
    return c;
}

void UnderFire::hit(std::mt19937& rng) {
    if (wants_ > 0) return;
    soon_ = std::uniform_real_distribution<float>(.12f, .3f)(rng);
    wants_ = 1.5f;
}

void UnderFire::bullet(const World& world, const Vec3& feet, const Vec3& from, const Vec3& dir, std::mt19937& rng) {
    constexpr float kClose = 110, kWall = 400, kAgain = 2.5f;  // cm from its body; cm from it, the wall that stops it; seconds
    const Vec3 body = feet + Vec3{0, 0, 120}, d = body - from;
    const float along = dot(d, dir);
    if (along < 0 || away(from + dir * along - body) > kClose) return;
    if (const RayHit wall = world.raycast(from, from + dir * along); wall.found && (1 - wall.t) * along > kWall) return;
    past_ = since_ < kAgain ? past_ + 1 : 1;
    since_ = 0;
    if (past_ >= 2) past_ = 0, hit(rng);
}

bool UnderFire::moves(const Bot& b, bool may, float dt) {
    since_ += dt;
    if (wants_ <= 0) return false;
    wants_ -= dt;
    soon_ -= dt;
    if (b.fights()) wants_ = 0;  // it has who shoots in sight, and shoots back
    if (wants_ <= 0 || soon_ > 0 || !may || !b.j.onGround) return false;
    wants_ = 0;
    return true;
}

bool Reaction::flee(const Bot& b, const Awareness& mind, const Vec3& from, std::mt19937& rng) {
    constexpr float kMost = 1100, kWalks = 1600, kFloor = 250, kLine = 140, kLeast = 130;  // cm; kLine: from the line of the shots
    const Ways& ways = mind.ways();
    const World& world = mind.world();
    const Vec3 up{0, 0, Instincts::kEyes}, chest{0, 0, 100}, feet = b.j.pos;
    const auto flat = [](const Vec3& p, const Vec3& q) { return std::hypot(p.x - q.x, p.y - q.y); };
    const int here = ways.nearest(feet);
    const float far = flat(from, feet);
    if (here < 0 || far < 1) return false;
    const Vec3 line{(feet.x - from.x) / far, (feet.y - from.y) / far, 0};
    std::vector<std::pair<int, float>> near{{here, 0.f}};
    std::unordered_set<int> known{here};
    std::optional<Vec3> best;
    float least = 1e9f;
    for (size_t i = 0; i < near.size(); i++) {
        const auto [at, walked] = near[i];
        const Vec3 p = ways.at(at);
        for (int k : ways.around(at))
            if (const float then = walked + flat(ways.at(k), p); then < kMost && std::fabs(ways.at(k).z - feet.z) < kFloor && known.insert(k).second) near.push_back({k, then});
        const Vec3 d = p - from;
        if (flat(p, feet) < kLeast || std::fabs(d.x * line.y - d.y * line.x) < kLine) continue;
        // in sight of who shoots is worse than far, but better than to stay
        const float worth = walked + (world.sees(from + up, p + up) || world.sees(from + up, p + chest) ? 900 : 0) + std::max(0.f, far - flat(p, from)) * .6f
            + std::uniform_real_distribution<float>(0, 220)(rng);
        if (worth < least) least = worth, best = p;
    }
    if (!best) return false;
    SpikeRun run;
    const float yaw = std::atan2(from.y - best->y, from.x - best->x);
    if (!run.begin(ways.walk(world, feet, *best, kWalks), yaw)) return false;
    run_ = run;
    posted_ = yaw;
    peek_.forget();
    does_ = Goes;
    away_ = hides_ = true;
    return true;
}

bool Instincts::open(const Bot& b, const World& world, const Vec3& right, float side) const {
    constexpr float kAhead = 75;  // cm, to look for a wall or an edge
    const Vec3 p = b.j.pos + right * (side * kAhead), low{0, 0, 40}, chest{0, 0, 100};
    return !world.raycast(b.j.pos + chest, p + chest, true).found && !world.raycast(b.j.pos + low, p + low, true).found
        && world.raycast(p + low, p - low, true).found;
}

std::optional<Command> Instincts::clears(const Bot& b, const World& world) const {
    if (b.leans == 0 || b.fights() || !b.j.onGround) return {};
    const Vec3 right{-std::sin(b.yaw), std::cos(b.yaw), 0};
    if (!open(b, world, right, b.leans)) return {};
    Command c;
    c.yaw = b.yaw;
    c.side = b.leans;
    constexpr float kBurst = .16f;  // from standing still, over before a foot sounds
    c.walk = b.leanFor > kBurst;
    return c;
}

Command Instincts::fight(const Bot& b, const World& world, bool crouched, float dt) {
    constexpr float kStops = .13f, kRoom = 95;  // seconds before the next shot; cm to each side
    Command c;
    c.yaw = b.yaw;
    if (!began_) began_ = true, from_ = b.j.pos, since_ = 0;
    c.crouch = crouched || ducksFor_ > 0 || (ducks_ && b.shooting && b.nShot > 1);
    ducksFor_ = std::max(0.f, ducksFor_ - dt);
    if (crouched || b.shooting) return c;
    // the good ones are also hard to hit before their first bullet. Not with a sniper rifle: it only begins to aim once it stands
    const bool reacts = !isSniper(b.gun) && b.seesPlayer && b.tSees < b.reacts && luck_ < .15f + .8f * b.skill;
    if (reacts ? b.reacts - b.tSees < .2f && b.wait < kStops : b.nShot == 0 || b.wait < kStops) return c;
    since_ += dt;
    const Vec3 right{-std::sin(b.yaw), std::cos(b.yaw), 0}, d = b.j.pos - from_;
    const float off = d.x * right.x + d.y * right.y;
    if (since_ > every_ || off * side_ > kRoom) {
        // now and then the same way again, and never in the same time: a rhythm is easy to follow
        const unsigned luck = step_ * 2654435761u >> 24;
        if (off * side_ > 0 && (luck % 100 >= 18 || off * side_ > kRoom)) side_ = -side_;
        every_ = .17f + .2f * float(luck) / 255 + .08f * (1 - b.skill);
        since_ = 0;
    }
    if (++step_ % 8 == 0 || since_ == 0) {
        blocked_ = !open(b, world, right, side_);
        if (blocked_ && open(b, world, right, -side_)) side_ = -side_, since_ = 0, blocked_ = false;
    }
    if (!blocked_) c.side = side_;
    return c;
}
