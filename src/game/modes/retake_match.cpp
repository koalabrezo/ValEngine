#include "game/modes/retake_match.h"
#include <algorithm>
#include <cmath>

namespace {
    float flat(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y); }
}

RetakeMatch::RetakeMatch(RetakeRounds rounds, std::vector<FreeStart> starts, const World& world, std::shared_ptr<const Ways> ways)
    : Deathmatch(std::move(starts), world, std::move(ways), RetakeSides::kToWin), rounds_(std::move(rounds)) {
    absent_ = down_ = true;
    reset(1);
}

void RetakeMatch::reset(unsigned seed) {
    Deathmatch::reset(seed);
    won_ = {};
    round_ = 0;
    attackers_ = int(rng_() % 2);
    begin();
    wait_ = kFirst;
}

void RetakeMatch::begin() {
    now_ = rounds_.both(rng_, world_);
    spike_.emplace(now_.spike, false);
    actors_ = {};
    came_ = {};
    noises_ = {};
    end_ = Going;
    after_ = 0;
    defuser_ = -1;
    heard_ = halfBefore_ = false;
    minds_ = {};
    // the better they are, the more of them keep it from outside: who comes in does not find them, and they come back for the touch
    for (int k = 0, n = chance(.1f, 1) + chance(.05f, .95f) + chance(0, .6f); k < n; k++) minds_[size_t(attackers_ + 2 * int(rng_() % RetakeRounds::kTeam))].away = true;
    // those begin there, where nobody who comes in sees them
    for (size_t i = 0; i < size_t(kMostPlaces); i++) {
        if (!minds_[i].away || i / 2 >= now_.keep.size()) continue;
        constexpr float kLeast = 1300, kMost = 3200, kApart = 1500;
        const Vec3 up{0, 0, 165}, spike = spike_->pos();
        for (int k = 0; k < 40; k++) {
            const FreeStart& s = starts_[rng_() % starts_.size()];
            const float d = flat(s.feet, spike);
            if (d < kLeast || d > kMost) continue;
            if (std::any_of(now_.take.begin(), now_.take.end(), [&](const auto& p) { return flat(p.feet, s.feet) < kApart || world_->isOpen(p.feet + up, s.feet + up); })) continue;
            if (std::any_of(now_.keep.begin(), now_.keep.end(), [&](const auto& p) { return flat(p.feet, s.feet) < 300; })) continue;
            now_.keep[i / 2] = {s.feet, std::atan2(spike.y - s.feet.y, spike.x - s.feet.x)};
            break;
        }
    }
    for (auto* side : {&now_.take, &now_.keep})
        for (auto& p : *side) p.yaw = openYaw(world_, p.feet, p.yaw);
    cleared_.assign(now_.posts.size(), false);
    far_ = {};
    measured_ = 0;
    sinceTouch_ = sinceNoise_ = 99;
    began_ = true;
    wait_ = kPrepare;
    round_++;
}

int RetakeMatch::living(int side) const {
    int n = 0;
    for (size_t i = 0; i < size_t(kMostPlaces); i++) n += sideOf(i) == side && actors_[i].alive;
    return n;
}

void RetakeMatch::close(End how, int winner) {
    if (end_ != Going) return;
    end_ = how;
    winner_ = winner;
    after_ = 0;
    won_[size_t(winner)]++;
    RetakeSides s;
    s.wins = won_[0], s.losses = won_[1];
    if (s.over()) finish();
}

bool RetakeMatch::mayDefuse(size_t place, const Player& p) const {
    return !holds() && end_ == Going && isIn(place) && sideOf(place) != attackers_ && spike_->state() == Spike::Planted && p.onGround && spike_->reaches(p.pos);
}

// The bot nearest to the spike, unless a person is already on it.
void RetakeMatch::chooseDefuser() {
    const int holder = spike_->holder();
    if (holder >= 0 && holder != defuser_) { defuser_ = -1; return; }
    if (defuser_ >= 0 && actors_[size_t(defuser_)].alive && actors_[size_t(defuser_)].placed) return;
    defuser_ = -1;
    float nearest = 1e9f;
    for (size_t i = 0; i < size_t(kMostPlaces); i++)
        if (const Actor& a = actors_[i]; sideOf(i) != attackers_ && a.alive && a.placed && flat(a.feet, spike_->pos()) < nearest) nearest = flat(a.feet, spike_->pos()), defuser_ = int(i);
}

void RetakeMatch::tick(float dt) {
    planned_ = false;
    for (Noise& n : noises_) n.left -= dt;
    if (ended_) {
        sinceEnd_ += dt;
        spike_->step(dt);
        return;
    }
    if (wait_ > 0) {
        // with nobody on one of the sides there is nothing to play
        std::array<bool, 2> has{};
        for (size_t i = 0; i < in.size(); i++) has[size_t(sideOf(i))] |= in[i];
        if (!has[0] || !has[1]) wait_ = std::max(wait_, kPrepare);
        else if ((wait_ = std::max(0.f, wait_ - dt)) <= 0) arriveTogether();
        if (measured_ < now_.take.size() && !ways_->empty()) {
            // one way in each step
            far_[measured_] = ways_->length(ways_->route(ways_->nearest(now_.take[measured_].feet), ways_->nearest(spike_->pos()), 20000));
            measured_++;
        }
        return;
    }
    time_ += dt;
    sinceNoise_ += dt;
    sinceTouch_ += dt;
    spike_->quick = living(attackers_) == 0;
    spike_->step(dt);
    if (end_ != Going) {
        if ((after_ += dt) > kAfter) attackers_ = winner_, begin();
        return;
    }
    if (spike_->state() == Spike::Defused) return close(Defused, 1 - attackers_);
    if (spike_->state() == Spike::Exploded) return close(Exploded, attackers_);
    if (living(1 - attackers_) == 0) return close(Killed, attackers_);
    chooseDefuser();
    if (spike_->holder() < 0) heard_ = false;
    else if (!std::exchange(heard_, true)) heardTouch();
    answer();
    clear();
}

bool RetakeMatch::isLate() const { return spike_->holder() < 0 && !spike_->quick && spike_->left() < needs() - .2f; }

// Who begins closer waits for who is farther, so that they come in from every side at once.
void RetakeMatch::arriveTogether() {
    constexpr float kRuns = 480, kMost = 7;  // cm per second; seconds
    const float farthest = *std::max_element(far_.begin(), far_.end());
    if (!chance(.1f, .9f)) return;
    for (size_t i = 0; i < size_t(kMostPlaces); i++)
        if (sideOf(i) != attackers_ && far_[i / 2] > 0) actors_[i].rests = std::min(kMost, (farthest - far_[i / 2]) / kRuns) + between(0, .4f);
}

// The touch is heard in the whole site, but nobody hears that it stopped: it may be only to call them out. The worst come at once, one by one;
// the better wait to know that it is meant, and come together while one of them goes on holding.
void RetakeMatch::heardTouch() {
    sinceTouch_ = 0;
    const bool near = std::exchange(halfBefore_, spike_->half());
    const float after = near ? between(.3f, 1.3f) : chance(.3f, .75f) ? between(2.3f, 3.6f) : between(4.2f, 5.4f);
    size_t farthest = 0;
    float most = -1;
    for (size_t i = 0; i < size_t(kMostPlaces); i++)
        if (sideOf(i) == attackers_ && actors_[i].alive && flat(actors_[i].feet, spike_->pos()) > most) most = flat(actors_[i].feet, spike_->pos()), farthest = i;
    const bool anchors = living(attackers_) >= 3 && chance(.05f, .9f);
    for (size_t i = 0; i < size_t(kMostPlaces); i++) {
        if (sideOf(i) != attackers_ || !actors_[i].alive) continue;
        Mind& m = minds_[i];
        m.answers = false;
        m.answersIn = chance(.75f, .06f) ? between(.1f, .8f) : chance(.35f, 0) ? 1e9f : after + between(0, .35f);
        if (anchors && i == farthest) m.answersIn = std::max(m.answersIn, needs() - 1.8f);
    }
}

void RetakeMatch::answer() {
    for (size_t i = 0; i < size_t(kMostPlaces); i++) {
        Actor& a = actors_[i];
        Mind& m = minds_[i];
        if (sideOf(i) != attackers_ || !a.alive || m.answers || sinceTouch_ < m.answersIn || sinceTouch_ > Spike::kDefuse) continue;
        m.answers = true;
        done.answers++;
        const Vec3 up{0, 0, 165}, body = spike_->pos() + Vec3{0, 0, 90};
        a.senses.told(std::max(0, spike_->holder()) + 1, spike_->pos());
        a.senses.takeNews();
        a.run.reset();
        a.peek.forget();
        a.holds.reset();
        if (world_->isOpen(a.feet + up, body)) {
            // it is already seen from there
            a.holds = Actor::Hold{a.feet, body, 2.5f, false};
            a.hunts = false;
            a.rests = 2.5f;
            continue;
        }
        a.hunts = true;
        a.sneaks = false;
        a.rests = 0;
    }
}

// Of who takes it back, each one looks at some of the places in each step: what somebody saw, everybody knows.
void RetakeMatch::clear() {
    constexpr float kSees = 1900, kThere = 250, kHalfSight = .8f;  // cm; radians
    if (now_.posts.empty()) return;
    const size_t p = size_t(time_ * 128) % now_.posts.size();
    if (cleared_[p]) return;
    const Vec3 to = now_.posts[p].feet;
    for (size_t i = 0; i < size_t(kMostPlaces); i++) {
        const Actor& a = actors_[i];
        if (sideOf(i) == attackers_ || !a.alive || !a.placed) continue;
        const float d = flat(a.feet, to);
        if (d > kSees || std::fabs(a.feet.z - to.z) > 400) continue;
        if (d > kThere && std::fabs(std::remainder(std::atan2(to.y - a.feet.y, to.x - a.feet.x) - a.looks, 6.2831853f)) > kHalfSight) continue;
        if (d <= kThere || world_->isOpen(a.feet + Vec3{0, 0, 165}, to + Vec3{0, 0, 120})) { cleared_[p] = true; return; }
    }
}

// The worst run to the spike; the others once enough of the site is clear, or while there is still time.
bool RetakeMatch::mayGo(const Actor& a) const {
    constexpr float kRuns = 450;
    if (spike_->quick || now_.posts.empty()) return true;
    if (living(attackers_) <= 2 && living(1 - attackers_) > 1) return true;  // one on the spike, and the rest on them
    const float s = skill(), share = float(std::count(cleared_.begin(), cleared_.end(), true)) / float(cleared_.size());
    return share >= .35f * s || spike_->left() < needs() + flat(a.feet, spike_->pos()) * 1.3f / kRuns + 3 + 9 * s;
}

// What to do with the spike, once it is there.
void RetakeMatch::decide(size_t which) {
    Mind& m = minds_[which];
    const float spare = spike_->left() - needs();
    m.way = Mind::Sticks;
    if (spike_->quick || spare < 2.5f) return;
    if (m.touches < 2 && spare > 4 && chance(.03f, m.touches ? .3f : .62f)) m.way = Mind::Touch, m.until = between(0, 1) < .7f ? between(.12f, .5f) : between(.5f, 1.2f);
    else if (!spike_->half() && chance(.05f, .45f)) m.way = Mind::Half;
}

// Out of the explosion, when there is nothing else to do.
bool RetakeMatch::leave(Actor& a, const Bot& b) {
    constexpr float kSafe = 3700;
    const Vec3* best = nullptr;
    float least = 1e9f;
    const auto sees = [&](const Vec3& to) {
        if (flat(to, spike_->pos()) < kSafe) return;
        if (const float d = flat(to, b.j.pos); d < least) least = d, best = &to;
    };
    for (const FreeStart& s : starts_) sees(s.feet);
    for (const auto& p : now_.take) sees(p.feet);
    return best && goTo(a, b, *best, 20000);
}

// The nearest place nobody has looked at yet; when there is none, or somebody is on the spike, one to watch over it from.
bool RetakeMatch::goClear(Actor& a, const Bot& b) {
    constexpr float kFar = 20000, kSame = 200, kCovers = 1800;
    Mind& m = minds_[size_t(&a - actors_.data())];
    const bool covers = spike_->holder() >= 0 && chance(.15f, .95f);
    const RetakeRounds::Place* best = nullptr;
    float least = 1e9f;
    for (size_t i = 0; i < now_.posts.size(); i++) {
        const auto& p = now_.posts[i];
        if (flat(p.feet, b.j.pos) < kSame) continue;
        if (std::any_of(actors_.begin(), actors_.end(), [&](const Actor& o) { return &o != &a && o.alive && flat(o.feet, p.feet) < kSame; })) continue;
        float note = flat(p.feet, b.j.pos) * between(.7f, 1.4f);
        if (covers) note += flat(p.feet, spike_->pos()) > kCovers ? 1e5f : 0;
        else if (cleared_[i]) note += 1e4f * skill();
        if (note < least) least = note, best = &p;
    }
    if (!best || !goTo(a, b, best->feet, kFar)) return false;
    a.yaw = best->yaw;
    Vec3 watches = best->feet + Vec3{std::cos(best->yaw), std::sin(best->yaw), 0} * 1000 + Vec3{0, 0, 165};
    if (covers) {
        // away from the spike: whoever comes for it comes from there
        const Vec3 d = best->feet - spike_->pos();
        const float far = std::max(1.f, std::hypot(d.x, d.y));
        watches = best->feet + Vec3{d.x / far, d.y / far, 0} * 1000 + Vec3{0, 0, 165};
        done.covers += !std::exchange(m.covers, true);
    }
    a.holds = Actor::Hold{best->feet, watches, covers ? between(3, 6) : between(.2f, 2.2f - 1.6f * skill()), false};
    return true;
}

void RetakeMatch::playTime(Actor& a, Mind& m) {
    constexpr float kLittle = 21;  // seconds
    const int mine = living(attackers_), theirs = living(1 - attackers_);
    if (m.chose || m.answers || mine > 2 || (mine > theirs && spike_->left() > kLittle)) return;
    m.chose = true;
    if (!chance(.1f, .85f)) return;
    m.plays = between(0, 1) < .5f ? Mind::Hides : Mind::Calls;
    (m.plays == Mind::Hides ? done.hides : done.calls)++;
    a.holds.reset();
    a.rests = 0;
}

// Near the site, out of sight of it, with the eyes on the way that comes from the spike.
bool RetakeMatch::goAway(Actor& a, const Bot& b) {
    constexpr float kLeast = 1300, kMost = 4200, kFar = 6500;
    const Mind& m = minds_[size_t(&a - actors_.data())];
    const Vec3 up{0, 0, 165}, body = spike_->pos() + Vec3{0, 0, 90};
    if (m.plays != Mind::Site && flat(a.feet, body) > kLeast * .6f && flat(a.feet, body) < kMost && !world_->isOpen(a.feet + up, body)) {
        // it is already well there
        a.holds = Actor::Hold{a.feet, a.senses.knows() ? a.senses.at() + up : a.feet + Vec3{std::cos(b.yaw), std::sin(b.yaw), 0} * 1000 + up, between(6, 14), false};
        a.rests = a.holds->lasts;
        return true;
    }
    const int spike = ways_->nearest(spike_->pos());
    for (int k = 0; k < 24; k++) {
        const Vec3& at = starts_[rng_() % starts_.size()].feet;
        const float d = flat(at, body);
        if (d < kLeast || d > kMost || world_->isOpen(at + up, body)) continue;
        if (std::any_of(actors_.begin(), actors_.end(), [&](const Actor& o) { return &o != &a && o.alive && flat(o.feet, at) < 400; })) continue;
        const std::vector<int> way = ways_->route(ways_->nearest(at), spike, kFar);
        if (way.empty() || !goTo(a, b, at, kFar * 1.5f)) return false;  // another one in the next step
        Vec3 watches = body;
        for (const int i : way)
            if (const Vec3 p = ways_->at(i) + up; world_->isOpen(at + up, p)) watches = p;
            else break;
        a.holds = Actor::Hold{at, watches, between(12, 30), false};
        done.aways++;
        return true;
    }
    return false;
}

// A place that sees the spike from another side than the rest, and not on top of it.
bool RetakeMatch::goKeep(Actor& a, const Bot& b) {
    constexpr float kFar = 20000, kSame = 200, kClose = 1500;  // cm: from there on, as far as they keep it in real matches
    const Vec3 up{0, 0, 165}, body = spike_->pos() + Vec3{0, 0, 90};
    const RetakeRounds::Place* best = nullptr;
    float most = -1e9f;
    bool sees = false;
    const int tries = 1 + int(std::lround(7 * skill()));
    for (int k = 0; k < tries + 3; k++) {
        const auto& p = now_.posts[rng_() % now_.posts.size()];
        if (flat(p.feet, b.j.pos) < kSame || (best && k >= tries)) continue;
        const float side = std::atan2(p.feet.y - body.y, p.feet.x - body.x), d = flat(p.feet, body);
        const bool open = world_->isOpen(p.feet + up, body);
        float apart = 3.14f;
        bool taken = false;
        for (size_t i = 0; i < size_t(kMostPlaces); i++) {
            const Actor& o = actors_[i];
            if (&o == &a || sideOf(i) != attackers_ || !o.alive) continue;
            taken |= flat(o.feet, p.feet) < kSame;
            apart = std::min(apart, std::fabs(std::remainder(std::atan2(o.feet.y - body.y, o.feet.x - body.x) - side, 6.2831853f)));
        }
        if (taken) continue;
        const float note = open * 1.2f + std::min(apart, 1.5f) + 1.2f * std::min(1.f, d / kClose) - flat(p.feet, b.j.pos) / 3000 + between(0, .8f);
        if (note > most) most = note, best = &p, sees = open;
    }
    if (!best || !goTo(a, b, best->feet, kFar)) return false;
    a.yaw = best->yaw;
    const bool watches = sees && chance(.1f, .5f);
    a.holds = Actor::Hold{best->feet, watches ? body : best->feet + Vec3{std::cos(best->yaw), std::sin(best->yaw), 0} * 1000 + up, between(3, 10), false};
    return true;
}

// Nobody stands still while they hold an angle: short steps to one side and the other, too slow to be heard.
Command RetakeMatch::sway(Actor& a, const Bot& b) {
    constexpr float kAside = 55;
    Mind& m = minds_[size_t(&a - actors_.data())];
    Command c;
    c.yaw = b.yaw;
    c.walk = true;
    if (m.plays == Mind::Hides && !m.answers) return c;  // not a sound
    const bool calls = m.plays == Mind::Calls && !m.answers && (!a.senses.knows() || flat(a.senses.at(), a.feet) > 1100);
    const Vec3 d = b.j.pos - a.holds->at;
    const float aside = -d.x * std::sin(b.yaw) + d.y * std::cos(b.yaw);
    if (calls) {
        // a few steps that are heard, and then it listens with the aim on where they would come from
        constexpr float kWide = 130;
        if ((m.sways -= 1 / 128.f) <= 0) m.side = m.side == 0 ? 1.f : 0.f, m.sways = m.side != 0 ? between(.9f, 1.8f) : between(1.5f, 3.5f);
        if (m.side != 0 && aside * m.side > kWide) m.side = -m.side;
        c.walk = m.side == 0;
    } else if ((m.sways -= 1 / 128.f) <= 0) {
        // some of the time it does stop
        m.side = m.side != 0 && chance(.6f, .22f) ? 0.f : aside > 0 ? -1.f : 1.f;
        m.sways = m.side != 0 ? between(.2f, .5f) : between(.3f, 1.2f);
    }
    if (!calls && std::fabs(aside) > kAside && aside * m.side > 0) m.side = -m.side;
    const Vec3 to = b.j.pos + Vec3{-std::sin(b.yaw), std::cos(b.yaw), 0} * (m.side * 45);
    // calling out is not showing itself
    if (calls && m.side != 0 && world_->isOpen(to + Vec3{0, 0, 165}, spike_->pos() + Vec3{0, 0, 120})) m.side = -m.side;
    // not over an edge, nor into a wall
    if (m.side == 0 || !world_->raycast(to + Vec3{0, 0, 50}, to - Vec3{0, 0, 40}, true).found || world_->raycast(b.j.pos + Vec3{0, 0, 80}, to + Vec3{0, 0, 80}, true).found) m.side = 0;
    c.side = m.side;
    return c;
}

std::optional<Vec3> RetakeMatch::appear(size_t which, const std::vector<Bot>&, const Vec3&) {
    // began_: the bodies of the round before are still there
    if (which >= size_t(kMostPlaces) || began_ || ended_ || end_ != Going || wait_ <= 0 || came_[which]) return {};
    const bool keeps = sideOf(which) == attackers_;
    const auto& places = keeps ? now_.keep : now_.take;
    if (which / 2 >= places.size()) return {};
    const RetakeRounds::Place& at = places[which / 2];
    came_[which] = true;
    Actor a;
    a.gun = drawGun();
    a.feet = a.fell = at.feet;
    a.hasFallen = true;
    a.yaw = at.yaw;
    a.alive = true;
    a.instincts.begin(rng_);
    a.senses.begin(rng_);
    a.rests = keeps ? between(4, 14) : between(0, 1.5f);
    actors_[which] = a;
    return at.feet;
}

void RetakeMatch::slain(size_t which, int by) {
    if (which >= size_t(kMostPlaces) || !std::exchange(actors_[which].alive, false)) return;
    if (end_ != Going && by < 0) return;  // the explosion, after the round
    fighters_[which + 1].deaths++;
    if (by < 0 || size_t(by) == which) return;
    Fighter& f = fighters_[size_t(by) + 1];
    f.kills++;
    f.since = time_;
    // whoever was with them goes for who did it, before they can hide
    constexpr float kWith = 1300;
    const bool kept = sideOf(which) == attackers_;
    int go = kept ? 1 : 2;  // the others go on with what they were doing
    for (size_t i = 0; i < size_t(kMostPlaces); i++) {
        Actor& a = actors_[i];
        if (i == which || !a.alive || !a.placed || sideOf(i) != sideOf(which) || flat(a.feet, actors_[which].feet) > kWith || go <= 0 || !chance(.1f, kept ? .25f : .35f)) continue;
        if (int(i) == defuser_ && spike_->holder() == int(i)) continue;
        a.senses.told(by + 1, actors_[size_t(by)].feet);
        a.senses.takeNews();
        a.hunts = true;
        a.sneaks = false;
        a.run.reset();
        a.peek.forget();
        a.rests = 0;
        go--;
        minds_[i].answers = true;
        done.trades++;
    }
    // and who did it does not wait there for them
    if (Actor& a = actors_[size_t(by)]; chance(.1f, .8f) && a.holds) a.holds.reset(), a.rests = std::min(a.rests, between(.3f, .8f));
}

std::array<Noise, Deathmatch::kFighters> RetakeMatch::heardBy(size_t which) const {
    auto r = noises_;
    for (size_t i = 0; i < size_t(kMostPlaces); i++)
        if (sideOf(i) == sideOf(which)) r[i + 1].left = 0;
    return r;
}

bool RetakeMatch::plan(Actor& a, const Bot& b) {
    constexpr float kFollows = 2500, kFar = 20000;
    if (planned_ || ways_->empty()) return false;
    planned_ = true;
    a.holds.reset();
    const auto which = size_t(&a - actors_.data());
    const bool keeps = sideOf(which) == attackers_;
    Mind& m = minds_[which];
    if (isLate()) {
        // the worst do not think of it
        if (!m.leaves && !chance(.1f, 1)) return a.rests = 1, false;
        done.leaves += !std::exchange(m.leaves, true);
        a.hunts = a.chases = false;
        if (flat(a.feet, spike_->pos()) < 3700 && leave(a, b)) return true;
        a.rests = 1;
        return false;
    }
    if (keeps) playTime(a, m);
    m.soft = keeps && !m.answers && chance(.15f, .7f);
    // with two more than the others, or not good enough to wait, it goes
    if (m.plays != Mind::Site && !m.answers) a.hunts = a.chases = false;
    if (keeps && !m.answers && (a.hunts || a.chases) && chance(0, living(attackers_) >= living(1 - attackers_) + 2 ? .6f : .95f)) {
        // time is on its side: it lets them come
        a.hunts = a.chases = false;
        a.rests = between(1, 2.6f);
        return false;
    }
    if (std::exchange(a.chases, false) && !keeps && goTo(a, b, b.guess, kFollows)) return true;
    if (std::exchange(a.hunts, false) && a.senses.knows() && (!keeps || flat(a.senses.at(), spike_->pos()) < kFollows) && goTo(a, b, a.senses.at(), kFollows * 1.5f)) {
        a.hunts = true;
        a.huntsAt = a.senses.at();
        return true;
    }
    if (!keeps && int(which) == defuser_ && mayGo(a)) {
        if (flat(a.feet, spike_->pos()) < Spike::kReach * .6f) {
            a.rests = .3f;
            return false;
        }
        // quietly, if there is time to walk and nobody to go with
        m.quiet = (living(1 - attackers_) == 1 ? chance(.1f, .85f) : chance(0, .25f)) && spike_->left() > needs() + flat(a.feet, spike_->pos()) * 1.3f / 280 + 3;
        if (goTo(a, b, spike_->pos(), kFar)) return true;
    }
    if (!now_.posts.empty() && (keeps ? ((m.away || m.plays != Mind::Site) && !m.answers && goAway(a, b)) || goKeep(a, b) : goClear(a, b))) return true;
    a.fails++;
    a.rests = .2f;
    return false;
}

void RetakeMatch::prepare(size_t which, Bot& b, float dt) {
    if (which >= size_t(kMostPlaces)) return;
    Deathmatch::prepare(which, b, dt);
    b.safe = wait_ > 0 ? 1.f : 0.f;
    if (ended_) b.dozes = b.holdsFire = true;
    if (spike_->holder() == int(which)) b.holdsFire = true;  // its hands are on the spike
}

Command RetakeMatch::drive(size_t which, const Bot& b, float dt) {
    if (which >= size_t(kMostPlaces)) return {};
    Actor& a = actors_[which];
    Mind& m = minds_[which];
    const bool on = spike_->holder() == int(which);
    if (sideOf(which) == attackers_ && a.run && !b.fights()) {
        // from where it sees the spike it goes no farther: that is what it came for
        if (m.answers && a.step % 8 == which % 8 && world_->isOpen(a.feet + Vec3{0, 0, 165}, spike_->pos() + Vec3{0, 0, 90})) {
            a.run.reset();
            a.peek.forget();
            a.hunts = false;
            a.holds = Actor::Hold{a.feet, spike_->pos() + Vec3{0, 0, 90}, 2, false};
            a.rests = between(.8f, 2);
            m.answers = false, m.answersIn = 1e9f;  // until the next touch
        }
        Command c = Deathmatch::drive(which, b, dt);
        c.walk |= m.soft && !m.answers && !m.leaves && !a.peek.on();
        return c;
    }
    if (sideOf(which) == attackers_ && a.holds && !b.fights() && b.j.onGround && a.placed && wait_ <= 0 && !ended_ && a.rests > .2f && a.lost > .5f) {
        a.rests -= dt;
        if (a.step % 64 == which) playTime(a, m);
        return a.holds ? sway(a, b) : Deathmatch::drive(which, b, dt);
    }
    if (int(which) != defuser_ || !mayDefuse(which, b.j)) {
        if (m.quiet && int(which) == defuser_) {
            constexpr float kQuiet = 2300;
            Command c = Deathmatch::drive(which, b, dt);
            c.walk |= flat(a.feet, spike_->pos()) < kQuiet && !b.fights();
            return c;
        }
        return Deathmatch::drive(which, b, dt);
    }
    const float s = skill(), spare = spike_->left() - needs() + (on ? spike_->progress() - (spike_->half() ? Spike::kHalf : 0) : 0);
    bool defuses = false;
    if (on) {
        if (m.way == Mind::Undecided) decide(which);
        const float did = spike_->progress();
        const bool covered = living(1 - attackers_) > 1;
        // so close to the end, or to the half, that it is worth more than a shot
        const bool close = Spike::kDefuse - did < .15f + .9f * s + (covered ? .4f : 0) || (did < Spike::kHalf && Spike::kHalf - did < .1f + .35f * s);
        defuses = !b.fights() || close || spare < .4f || spike_->quick;
        if (defuses && m.way == Mind::Touch && did > m.until && !spike_->quick && spare > 2) {
            m.touches++, done.touches++;
            defuses = false;
        } else if (defuses && m.way == Mind::Half && spike_->half() && spare > 1.5f) {
            done.halves++;
            defuses = false;
        }
        if (!defuses) {
            // out of it, with its eyes on where they would come from
            m.way = Mind::Undecided;
            m.looks = std::min(between(.9f, 2.4f), std::max(0.f, spare - 1.5f));
            a.rests = m.looks;
            a.run.reset();
        }
    } else {
        m.looks -= dt;
        const bool hurries = spare < 2 + 2 * s || spike_->quick;
        // the best wait for a noise to hide the touch, if it came quietly
        const bool hidden = !m.quiet || sinceNoise_ < 1 || spare < 6;
        const float clear = .1f + .7f * s;
        if ((!b.fights() && m.looks <= 0 && a.lost > clear && hidden) || (hurries && (!b.fights() || spare < .4f))) {
            decide(which);
            done.quiet += m.quiet;
            done.sticks += m.way == Mind::Sticks;
            defuses = true;
        } else if (!b.fights()) a.rests = std::max(a.rests, .15f);
    }
    if (!defuses) return Deathmatch::drive(which, b, dt);
    defuse(which);
    a.run.reset();
    a.peek.forget();
    a.rests = .3f;
    Command c;
    c.yaw = b.yaw;
    c.crouch = true;
    return c;
}
