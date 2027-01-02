#include "game/online/room.h"
#include "game/modes/ranks.h"
#include <algorithm>
#include <cmath>

namespace {
    constexpr float kDegrees = .0174532925f, kTurn = 6.2831853f, kSteepest = 1.553f;
    constexpr size_t kWaits = 12;  // steps kept of each one: with more, who sends too much would only play later
    constexpr float kSilent = .25f;  // seconds: whoever says nothing for this long lets go of the keys
}

Room::Room(std::vector<FreeStart> starts, const World& world, std::shared_ptr<const Ways> ways, const RoomSettings& settings, unsigned seed,
    const std::vector<DrillPlan>* retakes)
    : settings_(settings), world_(&world), seed_(seed) {
    settings_.places = std::clamp(settings_.places, 1, kMostPlaces);
    if (settings_.retake && retakes)
        if (RetakeRounds rounds(*retakes); rounds.any()) {
            settings_.places = std::clamp(settings_.places / 2, 1, RetakeRounds::kTeam) * 2;  // as many on each side
            auto m = std::make_unique<RetakeMatch>(std::move(rounds), starts, world, ways);
            retake_ = m.get();
            match_ = std::move(m);
        }
    if (!match_) {
        match_ = std::make_unique<Deathmatch>(std::move(starts), world, std::move(ways), settings.goal);
        match_->setGuns(settings_.snipers ? Deathmatch::Guns::Snipers : settings_.pistols ? Deathmatch::Guns::Pistols : settings_.headshots ? Deathmatch::Guns::Precise : Deathmatch::Guns::Any);
    } else settings_.snipers = settings_.pistols = settings_.headshots = false;
    settings_.mostRewind = std::clamp(settings_.mostRewind, 0.f, float(kPast - 2) * kStep);
    settings_.rank = std::clamp(settings_.rank, 0, int(kRanks.size()) - 1);
    rules_ = Deathmatch::place().bots;
    applyRank(rules_, settings_.rank);
    rules_.living = settings_.places;
    rules_.playerOut = true;
    if ((rules_.headshotOnly = settings_.headshots)) rules_.head = .97f;  // they know it too
    match_->setAbsent();
    match_->setRank(settings_.rank);
    match_->reset(seed_);
    bots.pilot = this;
    bots.arm({});
    bots.reset(seed_);
}

int Room::people() const {
    return int(std::count_if(seats_.begin(), seats_.end(), [](const Seat& s) { return s.who.here; }));
}

int Room::join() {
    // to the side with fewer people
    std::array<int, 2> on{};
    for (size_t i = 0; i < seats_.size(); i++) on[i & 1] += seats_[i].who.here;
    int best = -1;
    for (int i = 0; i < settings_.places; i++) {
        if (seats_[size_t(i)].who.here) continue;
        if (best < 0) best = i;
        if (!retake_ || on[size_t(i & 1)] <= on[size_t(~i & 1)]) { best = i; break; }
    }
    if (best >= 0) sit(best);
    return best;
}

void Room::sit(int place) {
    if (place < 0 || place >= settings_.places) return;
    const size_t i = size_t(place);
    const uint8_t life = seats_[i].who.life;
    if (retake_ && !people()) match_->reset(++seed_);  // nobody waits for the end of a round only bots were in
    seats_[i] = {};
    seats_[i].who.here = true;
    seats_[i].who.life = life;  // what was still on its way from who had this place is of another life
    match_->forget(place + 1);
    // the bot goes away, and comes back as this person
    if (i < bots.list.size()) {
        bots.dismiss(i);
        bots.list[i].tDeath = rules_.respawn;
    }
}

void Room::leave(int place) {
    if (place < 0 || place >= settings_.places || !seats_[size_t(place)].who.here) return;
    Seat& s = seats_[size_t(place)];
    s.who.here = false;
    s.waiting.clear();
    match_->forget(place + 1);
    if (size_t(place) < bots.list.size()) bots.dismiss(size_t(place));
}

bool Room::clean(RoomInput& i) {
    for (const float v : {i.forward, i.side, i.yaw, i.pitch})
        if (!std::isfinite(v) || std::fabs(v) > 100) return false;
    i.forward = std::clamp(i.forward, -1.f, 1.f);
    i.side = std::clamp(i.side, -1.f, 1.f);
    i.yaw = std::remainder(i.yaw, kTurn);
    i.pitch = std::clamp(i.pitch, -kSteepest, kSteepest);
    if (i.buys < 0 || i.buys >= kBotGuns) i.buys = -1;
    return true;
}

void Room::take(int place, const RoomInput& input) {
    if (place < 0 || place >= settings_.places || !seats_[size_t(place)].who.here) return;
    Seat& s = seats_[size_t(place)];
    RoomInput i = input;
    // they come in order, each one once: the same one again, or an old one, is nothing
    if (i.number <= s.newest || !clean(i)) return;
    s.newest = i.number;
    s.waiting.push_back(i);
    // One is played in each step, whatever comes: nobody is faster for sending more.
    while (s.waiting.size() > kWaits) {
        const bool jumps = s.waiting.front().jump;
        s.waiting.pop_front();
        s.waiting.front().jump |= jumps;
    }
}

std::optional<Vec3> Room::appear(size_t which, const std::vector<Bot>& list, const Vec3& eye) {
    if (!person(which) && !settings_.bots) return {};
    const auto at = match_->appear(which, list, eye);
    if (!at || !person(which)) return at;
    Seat& s = seats_[which];
    s.who.life++;
    s.turned = s.fired = s.held = false;
    s.shootsIn = 0;
    if (!allows(s.who.gun)) s.who.gun = settings_.pistols ? BotGun::Ghost : BotGun::Operator;
    load(s, bots.statsOf(s.who.gun));
    match_->arm(which, s.who.gun);
    return at;
}

void Room::load(Seat& s, const WeaponStats& w) {
    s.who.bullets = w.magazine;
    s.who.reserve = w.reserve;
    s.who.reloads = 0;
    s.recoil.use(&w);
    s.recoil.reset(swayOf(s.who.life, s.who.gun));
    s.recoil.scatter(secret_());
}

void Room::prepare(size_t which, Bot& b, float dt) {
    const size_t packs = match_->packs().size();
    match_->prepare(which, b, dt);
    if (!person(which)) return;
    Seat& s = seats_[which];
    s.defuses = false;
    if (match_->packs().size() < packs) {
        const WeaponStats& w = bots.statsOf(b.gun);
        s.who.bullets = w.magazine, s.who.reserve = w.reserve, s.who.reloads = 0;
    }
    const RoomInput before = s.now;
    if (!s.waiting.empty()) {
        s.now = s.waiting.front();
        s.waiting.pop_front();
        s.who.done = s.now.number;
        s.silent = 0;
    } else {
        // nothing came in time: a bit more of the same, without what is done once
        s.now.jump = s.now.reload = false;
        s.now.buys = -1;
        if ((s.silent += dt) > kSilent) s.now.forward = s.now.side = 0, s.now.fire = false;
    }
    if (s.now.life != s.who.life) {
        // still of the life before: it stays as it appeared
        const int buys = s.now.buys;
        s.now = {};
        s.now.life = uint8_t(s.who.life - 1);
        s.now.buys = buys;
        if (!s.turned) s.now.yaw = b.yaw;
        else s.now.yaw = before.yaw, s.now.pitch = before.pitch;
    } else s.turned = true;
    if (s.now.buys >= 0 && allows(BotGun(s.now.buys))) {
        s.who.gun = BotGun(s.now.buys);
        if (!s.fired && b.gun != s.who.gun) {
            b.gun = s.who.gun;
            match_->arm(which, b.gun);
            load(s, bots.statsOf(b.gun));
        }
    }
    b.yaw = b.gaze = s.now.yaw;
    b.motion.pitch = s.now.pitch;
    b.zoomed = s.now.aim && !s.now.knife && !bots.statsOf(b.gun).zoom.empty();
    b.pace = paceOf(s.now, bots.statsOf(b.gun)) / std::max(.1f, bots.statsOf(b.gun).speed);
}

float Room::paceOf(const RoomInput& i, const WeaponStats& w) {
    return i.knife ? 1 : w.speed * (i.aim && !w.zoom.empty() ? w.zoomSpeed : 1);
}

Command Room::drive(size_t which, const Bot& b, float dt) {
    if (!person(which)) return match_->drive(which, b, dt);
    Seat& s = seats_[which];
    const RoomInput& i = s.now;
    Command c;
    c.yaw = i.yaw;
    c.pitch = i.pitch;
    c.crouch = i.crouch;
    c.walk = i.walk;
    if (match_->holds()) return c;
    s.defuses = i.use && s.now.life == s.who.life && retake_ && retake_->mayDefuse(which, b.j);
    if (s.defuses) {
        retake_->defuse(which);
        c.crouch = true;
        return c;
    }
    c.forward = i.forward;
    c.side = i.side;
    c.jump = i.jump;
    return c;
}

// A kill fills the magazine, and gives some more to carry.
void Room::slain(size_t which, int by) {
    if (by >= 0 && size_t(by) == which) return match_->died(which);  // a fall: nobody did it
    match_->slain(which, by);
    if (retake_ || by < 0 || size_t(by) == which || !person(size_t(by))) return;
    Seat& s = seats_[size_t(by)];
    const WeaponStats& w = bots.statsOf(bots.list[size_t(by)].gun);
    s.who.bullets = w.magazine;
    s.who.reserve = std::min(w.reserve, s.who.reserve + Deathmatch::kAmmo);
    s.who.reloads = 0;
}

void Room::hit(size_t which, const Vec3& from, const Vec3& dir, const std::array<Was, kMostPlaces>& others) {
    // the same three capsules the bots aim at
    struct Capsule { Vec3 a, b; float r; int region; };
    const WeaponStats& w = bots.statsOf(bots.list[which].gun);
    Hit best;
    best.dist = w.shot.range;
    size_t who = 0;
    for (size_t i = 0; i < bots.list.size(); i++) {
        if (i == which || !bots.list[i].alive || !others[i].alive || friends(which, i)) continue;
        const Was& o = others[i];
        const Vec3 eye = o.pos + Vec3{0, 0, o.eye};
        const Capsule body[]{{eye, eye, 13, Head}, {o.pos + Vec3{0, 0, o.height * .5f}, eye - Vec3{0, 0, 38}, 19, Body},
            {o.pos + Vec3{0, 0, 14}, o.pos + Vec3{0, 0, o.height * .42f}, 14, Leg}};
        for (const Capsule& c : body)
            if (const float d = capsuleRadius(from, dir, c.a, c.b, c.r); d >= 0 && d < best.dist) best.dist = d, best.region = c.region, best.found = true, who = i;
    }
    BotShot t;
    t.from = from;
    t.dir = dir;
    t.who = int(which);
    t.agent = bots.list[which].agent;
    t.gun = bots.list[which].gun;
    t.foe = Bot::kNobody;
    t.dist = best.dist;
    float left = best.found ? 1.f : 0.f;
    if (best.found && world_->raycast(from, from + dir * best.dist).found) {
        left = 0;
        if (bots.crosses) {
            const BulletPath path = bots.crosses(*world_, from, dir, best.dist + 1, t.gun);
            if (path.until >= best.dist) left = path.left(best.dist);
        }
    }
    if (left > 0) {
        best.damage = w.shot.damage.at(best.dist, best.region) * left;
        const Hit h = bots.hitBy(int(which), who, best, dir, left < 1);
        t.hits = int(who);
        t.struck = from + dir * best.dist;
        t.regionHit = best.region;
        t.kills = h.killed;
        t.wall = left < 1;
        t.took = h.damage;
    }
    bots.shots.push_back(t);
}

void Room::shoot(size_t which, float dt) {
    Seat& s = seats_[which];
    Bot& b = bots.list[which];
    const WeaponStats& w = bots.statsOf(b.gun);
    const bool held = std::exchange(s.held, s.now.fire);
    s.shootsIn = std::max(s.shootsIn - dt, -dt);
    const ShotState state{.speed = horizontalSpeed(b.j) / (mov_.maxSpeed * w.speed), .onGround = b.j.onGround, .crouched = b.j.height < mov_.height - 1,
        .aiming = b.zoomed, .onRope = b.j.rope != nullptr, .sight = b.zoomed ? 1.f : 0.f};
    s.recoil.step(dt, state);
    if (s.who.reloads > 0) {
        if ((s.who.reloads -= dt) > 0) return;
        const int more = std::min(w.magazine - s.who.bullets, s.who.reserve);
        s.who.bullets += more;
        s.who.reserve -= more;
        s.who.reloads = 0;
    }
    if (match_->holds() || s.now.knife || s.defuses) return;
    if ((s.now.reload && s.who.bullets < w.magazine) || s.who.bullets <= 0) {
        if (s.who.reserve > 0) {
            s.who.reloads = std::max(.01f, w.reload.duration);
            b.tReload = 0;
        }
        return;
    }
    if (!s.now.fire || (!w.automatic && held) || s.shootsIn > 0) return;
    s.shootsIn += 1 / std::max(.1f, w.shot.fireRate);
    s.who.bullets--;
    s.fired = true;
    b.safe = 0;
    b.tFlash = 0;
    b.nShot++;
    const uint32_t most = uint32_t(settings_.mostRewind / kStep), late = tick_ - std::min(tick_, s.now.sawTick), back = std::min(late, std::min(most, tick_));
    const auto others = past_[(tick_ - back) % kPast];
    const Vec3 from = b.j.pos + Vec3{0, 0, b.j.eye};
    for (const Deviation& d : s.recoil.fire(state)) {
        const float yaw = s.now.yaw + d.lateral * kDegrees, pitch = s.now.pitch + d.vertical * kDegrees;
        hit(which, from, {std::cos(yaw) * std::cos(pitch), std::sin(yaw) * std::cos(pitch), std::sin(pitch)}, others);
    }
}

void Room::step() {
    // the dead press keys too: only the weapon they ask for counts, for the next life
    for (size_t i = 0; i < bots.list.size() && i < seats_.size(); i++) {
        Seat& s = seats_[i];
        if (bots.list[i].alive || !s.who.here || s.waiting.empty()) continue;
        if (s.waiting.front().buys >= 0 && allows(BotGun(s.waiting.front().buys))) s.who.gun = BotGun(s.waiting.front().buys);
        s.who.done = s.waiting.front().number;
        s.waiting.pop_front();
    }
    tick_++;
    if (match_->over() && settings_.again) {
        match_->reset(++seed_);
        for (Bot& b : bots.list) b.alive = b.exists = false, b.tDeath = rules_.respawn;
    }
    if (retake_) {
        for (size_t i = 0; i < retake_->in.size(); i++) retake_->in[i] = int(i) < settings_.places && (person(i) || settings_.bots);
        if (retake_->takeRound())
            for (Bot& b : bots.list) b.alive = b.exists = false, b.tDeath = rules_.respawn;
    }
    Player nobody;
    nobody.pos = {0, 0, -1e5f};
    bots.rules = rules_;
    bots.step(*world_, nobody, mov_);
    for (size_t i = 0; i < bots.list.size(); i++)
        if (const Bot& b = bots.list[i]; b.alive)
            for (const FallZone& f : falls)
                if (f.touches(b.j.pos, b.j.height)) {
                    Hit h;
                    h.found = true;
                    h.damage = 10000;
                    bots.hitBy(int(i), i, h, {0, 0, -1}, false);
                    break;
                }
    if (retake_)
        if (const float radius = retake_->planted().blast(); radius > 0) bots.blast(retake_->planted().pos(), radius);
    auto& now = past_[tick_ % kPast];
    now = {};
    for (size_t i = 0; i < bots.list.size() && i < now.size(); i++) {
        const Bot& b = bots.list[i];
        now[i] = {b.j.pos, b.j.height, person(i) ? b.j.eye : bots.head(b), b.alive};
    }
    for (size_t i = 0; i < bots.list.size(); i++)
        if (person(i) && bots.list[i].alive) shoot(i, kStep);
}
