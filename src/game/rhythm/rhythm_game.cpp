#include "game/rhythm/rhythm_game.h"
#include <algorithm>
#include <cmath>

namespace {
    constexpr double kShotSlack = 1.6;  // a shot covers the hold until a little after the next one is due
    constexpr double kMinCover = .12;
    constexpr double kEnoughHold = .5, kFullHold = .9;  // fraction of the hold to score and to be perfect
}

void RhythmGame::start(const Beatmap& map, double from) {
    map_ = map;
    states_.assign(map.orbs.size(), {});
    for (size_t i = 0; i < states_.size(); i++) states_[i].skipped = map.orbs[i].time < from;
    score = combo = bestCombo = possible_ = 0;
}

bool RhythmGame::isInside(const Beatmap& map, const Orb& o, float x, float y) {
    const float dx = (x - o.x) * kVideoAspect, dy = y - o.y;
    return dx * dx + dy * dy <= map.size * map.size;
}

void RhythmGame::finish(size_t i, Judgement result, int points, double time) {
    OrbState& s = states_[i];
    s.result = result;
    s.points = points;
    s.doneAt = time;
    score += points;
    possible_ += map_.orbs[i].type == OrbType::Hold ? 2 * kPerfectPoints : kPerfectPoints;
    combo = result == Judgement::Miss ? 0 : combo + 1;
    bestCombo = std::max(bestCombo, combo);
}

void RhythmGame::update(double time) {
    for (size_t i = 0; i < states_.size(); i++) {
        const Orb& o = map_.orbs[i];
        OrbState& s = states_[i];
        if (s.skipped || s.result != Judgement::None) continue;
        if (o.time - map_.approach / 1000 > time) break;
        if (!s.holding()) {
            if (time > o.time + map_.late / 1000) finish(i, Judgement::Miss, 0, time);
            continue;
        }
        const double end = std::max(o.end(), s.hitAt + 0.06);
        if (time < end) continue;
        const double dur = std::max(0.06, end - s.hitAt);
        const double kept = std::min(1., s.held / dur);
        const int base = s.first == Judgement::Perfect ? kPerfectPoints : kOkPoints;
        if (kept < kEnoughHold) finish(i, Judgement::Miss, 0, time);
        else
            finish(i, s.first == Judgement::Perfect && kept >= kFullHold ? Judgement::Perfect : Judgement::Ok,
                base + int(std::lround((kept >= kFullHold ? 1 : kept) * base)), time);
    }
}

Judgement RhythmGame::shoot(double time, float x, float y, double interval, bool* touched) {
    return shoot(time, [&](const Orb& o) { return isInside(map_, o, x, y); }, interval, touched);
}

Judgement RhythmGame::shoot(double time, const std::function<bool(const Orb&)>& touches, double interval, bool* touched) {
    if (touched) *touched = false;
    const double cover = std::max(kMinCover, interval * kShotSlack);
    const auto hold = [&](OrbState& s, const Orb& o) {
        const double end = std::max(o.end(), s.hitAt + 0.06);
        s.held += std::max(0., std::min(time + cover, end) - std::max(time, s.coveredUntil));
        s.coveredUntil = time + cover;
        if (touched) *touched = true;
    };
    // If the player shoots a NEW orb that is already due while a previous Hold is nearly done,
    // finish that previous Hold cleanly instead of letting it steal the shot from consecutive Holds/Taps.
    auto finishHoldEarly = [&](size_t i) {
        const Orb& ho = map_.orbs[i];
        OrbState& hs = states_[i];
        const double end = std::max(ho.end(), hs.hitAt + 0.06);
        const double dur = std::max(0.06, end - hs.hitAt);
        const double kept = std::min(1., hs.held / dur);
        const int base = hs.first == Judgement::Perfect ? kPerfectPoints : kOkPoints;
        if (kept < kEnoughHold) finish(i, Judgement::Miss, 0, time);
        else finish(i, hs.first == Judgement::Perfect && kept >= kFullHold ? Judgement::Perfect : Judgement::Ok,
            base + int(std::lround((kept >= kFullHold ? 1 : kept) * base)), time);
    };
    // Check if an orb being held should keep the bullet (unless a newer orb under the cursor is already in its hit window)
    for (size_t i = 0; i < states_.size(); i++) {
        if (!states_[i].holding()) continue;
        bool nextOrbDueUnderCursor = false;
        for (size_t j = i + 1; j < states_.size(); j++) {
            const Orb& no = map_.orbs[j];
            if (no.time - map_.approach / 1000 > time) break;
            if (states_[j].skipped || states_[j].result != Judgement::None || states_[j].holding()) continue;
            if (time >= no.time - map_.late / 1000 && time <= no.time + map_.late / 1000 && touches(no)) {
                nextOrbDueUnderCursor = true;
                break;
            }
        }
        if (nextOrbDueUnderCursor) {
            finishHoldEarly(i);
            continue;
        }
        if (touches(map_.orbs[i])) {
            hold(states_[i], map_.orbs[i]);
            return Judgement::None;
        }
    }
    for (size_t i = 0; i < states_.size(); i++) {
        const Orb& o = map_.orbs[i];
        OrbState& s = states_[i];
        if (o.time - map_.approach / 1000 > time) break;
        if (s.skipped || s.result != Judgement::None || s.holding() || time > o.time + map_.late / 1000
            || !touches(o))
            continue;
        s.first = std::fabs(time - o.time) <= map_.perfect / 1000 ? Judgement::Perfect : Judgement::Ok;
        s.hitAt = time;
        if (o.type == OrbType::Hold) hold(s, o);
        else finish(i, s.first, s.first == Judgement::Perfect ? kPerfectPoints : kOkPoints, time);
        if (touched) *touched = true;
        return s.first;
    }
    return Judgement::None;
}

void RhythmGame::keepHolding(double time, const std::function<bool(const Orb&)>& touches, double dt) {
    if (dt <= 0) return;
    for (size_t i = 0; i < states_.size(); i++) {
        OrbState& s = states_[i];
        const Orb& o = map_.orbs[i];
        if (!s.holding() || !touches(o)) continue;
        const double end = std::max(o.end(), s.hitAt + 0.06);
        const double cover = std::max(0.06, dt * 1.6);
        s.held += std::max(0.0, std::min(time + cover, end) - std::max(time, s.coveredUntil));
        s.coveredUntil = std::max(s.coveredUntil, time + cover);
        return;
    }
}

int RhythmGame::count(Judgement j) const {
    return int(std::count_if(states_.begin(), states_.end(), [&](const OrbState& s) { return s.result == j; }));
}

void SongClock::update(double dt, double videoTime, double rate) {
    if (waits_) {
        if (std::fabs(videoTime - started_) < .001) return;
        waits_ = false;
        time = videoTime;
        return;
    }
    const double next = time + dt * rate, error = videoTime - next;
    time = std::fabs(error) > .12 ? videoTime : std::max(time, next + error * std::min(1., dt * 3));
}
