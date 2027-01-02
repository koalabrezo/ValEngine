#include "net/online_match.h"
#include "game/ui/language.h"
#include <algorithm>
#include <cmath>

using namespace wire;

namespace {
    constexpr double kBehind = 6;  // steps: what is on the screen is this old, so that there is always something after it
    constexpr double kGuesses = 12;  // steps one goes on by their speed when nothing else came

    Command commandOf(const RoomInput& i, bool holds, bool defuses) {
        Command c;
        c.yaw = i.yaw, c.pitch = i.pitch, c.crouch = i.crouch, c.walk = i.walk;
        if (defuses) c.crouch = true;
        else if (!holds) c.forward = i.forward, c.side = i.side, c.jump = i.jump;
        return c;
    }
}

OnlineMatch::OnlineMatch(const World& world, Link::Send send) : Deathmatch({}, world, std::make_shared<Ways>(), kGoal), link(std::move(send)) {
    out_.fill(true);
    down_ = true;
    wait_ = 0;
}

void OnlineMatch::arm(const std::map<std::string, WeaponStats>& stats) {
    for (int g = 0; g < kBotGuns; g++)
        if (const auto i = stats.find(gunName(BotGun(g))); i != stats.end()) guns_[size_t(g)] = i->second;
}

void OnlineMatch::update(double now) {
    const double gap = now_ > 0 ? now - now_ : 0;
    now_ = now;
    link.update(now);
    if (std::exchange(link.fresh, false)) {
        came_ = true;
        if (past_.empty() || link.last().tick > past_.back().tick) past_.push_back(link.last());
        else if (link.last().tick + 128 < past_.back().tick) past_ = {link.last()}, shown_ = 0;  // another match, which counts from the start
        newestAt_ = now;
        if (past_.size() > 64) past_.pop_front();
    }
    if (past_.empty()) return;
    const double wanted = double(past_.back().tick) + std::min(now - newestAt_, .25) * 128 - kBehind;
    shown_ += gap * 128;
    if (std::fabs(wanted - shown_) > 32) shown_ = wanted;
    else shown_ += (wanted - shown_) * std::min(1., gap * 4);
    link.sawTick = uint32_t(std::max(0., std::round(shown_)));

    const Snapshot& s = link.last();
    wait_ = s.wait;
    time_ = kRound - s.left;
    sinceEnd_ = s.ended && ended_ ? sinceEnd_ + float(gap) : 0;
    ended_ = s.ended;
    goal_ = std::max<int>(1, s.goal);
    if (const auto& k = s.retake) {
        // the spike of this side is a picture of the one there
        if (!spike_ || round_ != k->round || spike_->ours() != attacks()) spike_.emplace(SpikeSpot{k->at, k->yaw, Spike::kFuse}, attacks()), sinceRound_ = 0;
        round_ = k->round;
        spike_->quick = k->quick;
        spike_->follow(Spike::State(k->state), k->left, k->progress, k->holder == 255 ? Spike::kNobody : k->holder == me() ? Spike::kPlayer : int(k->holder), float(gap));
        sinceRound_ = k->end ? sinceRound_ + float(gap) : 0;
    } else spike_.reset(), round_ = -1;
    safe_ = s.safe ? 1.f : 0.f;
    for (Fighter& f : fighters_)
        if (f.streak > 0 && (f.left -= float(gap)) <= 0) f.streak = 0, f.left = 0;
    for (const Deathmatch::Pack& p : packs_) {
        const Vec3 d = p.at - s.mine.pos;
        if (s.alive && p.left > .3f && dot(d, d) < 150 * 150 && std::none_of(s.packs.begin(), s.packs.end(), [&](const wire::Pack& q) { return q.id == p.id; })) took_ = true;
    }
    packs_.clear();
    for (const wire::Pack& p : s.packs) packs_.push_back({p.id, p.at, p.left});
    if (!link.lines().empty()) {
        out_.fill(true);
        for (const Line& l : link.lines()) {
            const int who = fighterOf(l.place);
            if (who < 0) continue;
            out_[size_t(who)] = false;
            Fighter& f = fighters_[size_t(who)];
            if (l.kills > f.kills) f.since = time_;
            f.kills = l.kills, f.deaths = l.deaths;
        }
    }
    for (Event& e : std::exchange(link.events, {})) {
        if (e.kind == Event::Killed) {
            const int by = fighterOf(e.who), who = fighterOf(e.other);
            if (who >= 0) fighters_[size_t(who)].streak = 0;
            if (by >= 0 && by != who) {
                Fighter& f = fighters_[size_t(by)];
                f.streak++;
                f.window = f.left = windowAfter(f.streak);
            }
            if (who > 0) deaths_.push_back(e);
        } else if (e.kind == Event::Call) {
            if (e.other <= Call::One) calls.push_back({Call::Kind(e.other), std::max(0, fighterOf(e.who))});
        } else if (e.kind == Event::NewMap) {
            fighters_ = {};
            deaths_.clear();
            diedAt_ = {};
        }
        happened.push_back(std::move(e));
    }
    slip = slip * float(std::exp(-gap * 14));
}

void OnlineMatch::step(Player& p, const RoomInput& i, const std::vector<OtherBody>& others) const {
    MovementSettings own = mov_;
    own.weaponFactor = Room::paceOf(i, guns_[link.last().gun]);
    stepMovement(p, commandOf(i, holds(), i.use && mayDefuse(p)), own, *world_, kStep, &others);
}

void OnlineMatch::move(Player& player, RoomInput keys, const Bots& bots) {
    link.press(keys);
    if (down_) return;
    fired_ |= keys.fire && !holds();
    keys.yaw = std::remainder(keys.yaw, 6.2831853f);
    step(player, keys, bots.bodies());
}

bool OnlineMatch::mayDefuse(const Player& p) const {
    const auto& k = retake();
    return k && !link.watches() && !attacks() && !holds() && !k->end && k->state == Spike::Planted && p.onGround && spike_ && spike_->reaches(p.pos);
}

std::optional<std::pair<int, int>> OnlineMatch::score() const {
    const auto& k = retake();
    if (!k) return {};
    const int mine = sideOf(0);
    return std::pair{int(k->won[mine]), int(k->won[1 - mine])};
}

Drill::News OnlineMatch::news() const {
    const auto& k = retake();
    if (!k) return Deathmatch::news();
    if (!k->end || (!ended_ && sinceRound_ > RetakeMatch::kAfter)) return {};
    const bool won = k->winner == sideOf(0);
    const auto [mine, theirs] = *score();
    const char* text = k->end == RetakeMatch::Defused ? trLater("SPIKE DEFUSED") : k->end == RetakeMatch::Exploded ? trLater("SPIKE DETONATED") : won ? trLater("CLEARED") : trLater("SITE LOST");
    const float lasts = ended_ ? RetakeMatch::kResult : RetakeMatch::kAfter;
    if (link.watches()) return {ended_ ? trLater("MATCH OVER") : k->end == RetakeMatch::Defused || k->end == RetakeMatch::Exploded ? text : trLater("CLEARED"), std::to_string(mine) + " - " + std::to_string(theirs), won, sinceRound_, std::max(0.f, lasts - sinceRound_)};
    return {ended_ ? won ? trLater("VICTORY") : trLater("DEFEAT") : text, std::to_string(mine) + " - " + std::to_string(theirs), won, sinceRound_, std::max(0.f, lasts - sinceRound_)};
}

bool OnlineMatch::correct(Player& player, const Bots& bots) {
    const Snapshot& s = link.last();
    if (!isIn() || past_.empty() || !std::exchange(came_, false)) return false;
    const bool born = s.alive && (down_ || s.life != life_);
    down_ = !s.alive;
    life_ = s.life;
    if (down_) return false;
    if (born) fired_ = false;
    Player p = s.mine;
    const auto others = bots.bodies();
    for (const RoomInput& i : link.unplayed())
        if (i.life == s.life) step(p, i, others);
    // what is only of the image goes on as it was
    p.smooth = player.smooth, p.smoothSpeed = player.smoothSpeed, p.climb = player.climb;
    const Vec3 off = player.pos - p.pos;
    if (born || dot(off, off) > 150 * 150) slip = {};
    else if (dot(off, off) > .01f) slip = slip + off;
    player = p;
    return born;
}

std::optional<Other> OnlineMatch::at(int place) const {
    const auto in = [&](const Snapshot& s) -> const Other* {
        for (const Other& o : s.others)
            if (o.place == place) return &o;
        return nullptr;
    };
    if (past_.empty()) return {};
    size_t i = past_.size();
    while (i > 1 && double(past_[i - 1].tick) > shown_) i--;
    const Snapshot& a = past_[i - 1];
    const Other* x = in(a);
    if (!x || a.tick <= diedAt_[size_t(place)]) return {};
    Other r = *x;
    if (i == past_.size()) {
        const double on = std::clamp(shown_ - double(a.tick), 0., kGuesses);
        r.pos = r.pos + Vec3{r.vel.x, r.vel.y, 0} * float(on * kStep);
        return r;
    }
    const Snapshot& b = past_[i];
    const Other* y = in(b);
    if (!y) return r;
    const Vec3 d = y->pos - x->pos;
    if (dot(d, d) > 300 * 300) return r;  // another life
    const float k = std::clamp(float((shown_ - double(a.tick)) / std::max(1., double(b.tick - a.tick))), 0.f, 1.f);
    const auto turn = [&](float p, float q) { return p + std::remainder(q - p, 6.2831853f) * k; };
    r.pos = x->pos + d * k;
    r.vel = x->vel + (y->vel - x->vel) * k;
    r.yaw = turn(x->yaw, y->yaw), r.pitch = turn(x->pitch, y->pitch);
    r.height = x->height + (y->height - x->height) * k;
    return r;
}

void OnlineMatch::follow(Bots& bots) {
    for (const Event& e : std::exchange(deaths_, {})) {
        if (e.other >= kBots || e.who >= kBots) continue;  // a server may say anything
        diedAt_[e.other] = link.last().tick;
        if (e.other >= bots.list.size() || !bots.list[e.other].alive) continue;
        bots.list[e.other].safe = 0;
        Hit h;
        h.found = true;
        h.damage = 100000;
        h.region = e.flags & 1 ? Head : Body;
        const Vec3 from = e.who < bots.list.size() && e.who != me() ? bots.list[e.who].j.pos : state().mine.pos, d = bots.list[e.other].j.pos - from;
        const float away = std::max(1.f, std::sqrt(dot(d, d)));
        bots.hitBy(int(e.who), e.other, h, d * (1 / away), e.flags & 2);
    }
    bots.kills.clear();  // they are told by the server
    for (size_t i = 0; i < bots.list.size(); i++) {
        Bot& b = bots.list[i];
        const bool there = int(i) != me() && at(int(i)).has_value();
        if (b.alive && !there) bots.dismiss(i);
        if (!b.alive && there) b.exists = false, b.tDeath = 99;  // it is back before its body is gone
    }
}

void OnlineMatch::tick(float) {}

std::optional<Vec3> OnlineMatch::appear(size_t which, const std::vector<Bot>&, const Vec3&) {
    if (int(which) == me()) return {};
    const auto o = at(int(which));
    return o ? std::optional(o->pos) : std::nullopt;
}

void OnlineMatch::prepare(size_t which, Bot& b, float) {
    const auto o = at(int(which));
    if (!o) return;
    Player p = b.j;
    const Player standing;
    p.pos = o->pos, p.vel = o->vel, p.onGround = o->ground, p.height = o->height;
    p.eye = standing.eye + (p.height - standing.height);
    b.puppet = p;
    b.yaw = b.gaze = o->yaw;
    b.motion.pitch = o->pitch;
    b.gun = BotGun(o->gun);
    b.zoomed = o->zoomed;
    b.safe = o->safe ? 1.f : 0.f;
    if (o->reloads && b.tReload > 2) b.tReload = 0;
}

Command OnlineMatch::drive(size_t, const Bot& b, float) {
    Command c;
    c.yaw = b.yaw;
    c.crouch = b.puppet && b.puppet->height < mov_.height - 4;
    c.walk = b.puppet && horizontalSpeed(*b.puppet) < mov_.maxSpeed * .62f;
    return c;
}

std::string OnlineMatch::nameOf(int fighter) const {
    const int place = fighter == 0 ? me() : fighter - 1;
    return place >= 0 && size_t(place) < link.names().size() ? link.names()[size_t(place)] : "";
}

int OnlineMatch::pingOf(int fighter) const {
    for (const Line& l : link.lines())
        if (fighterOf(l.place) == fighter) return l.ping;
    return 0;
}
