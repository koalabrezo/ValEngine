#include "game/drills/prefire_route.h"
#include <algorithm>
#include <cmath>
#include <unordered_set>
#include <utility>

bool PrefireRoute::valid(std::string* why) const {
    const auto reject = [&](const char* message) {
        if (why) *why = message;
        return false;
    };
    if (drill.map.empty()) return reject("The route needs a map.");
    if (drill.spots.empty() || order.empty()) return reject("The route needs at least one target.");
    if (order.size() > drill.spots.size()) return reject("The route has more entries than available targets.");
    std::unordered_set<size_t> seen;
    for (size_t spot : order) {
        if (spot >= drill.spots.size()) return reject("A route entry points to a missing target.");
        if (!seen.insert(spot).second) return reject("A target may appear only once in a route.");
    }
    if (why) why->clear();
    return true;
}

PrefireRun::PrefireRun(PrefireRoute route) : route_(std::move(route)) {
    targetTimes_.reserve(route_.order.size());
    if (!route_.valid()) end_ = End::Abandoned;
}

std::optional<size_t> PrefireRun::currentSpot() const {
    if (finished() || current_ >= route_.order.size()) return std::nullopt;
    return route_.order[current_];
}

void PrefireRun::tick(float seconds) {
    if (finished() || !std::isfinite(seconds) || seconds <= 0) return;
    elapsed_ += seconds;
    targetElapsed_ += seconds;
}

void PrefireRun::recordShot(bool hit) {
    if (finished()) return;
    ++shots_;
    if (hit) ++hits_;
}

bool PrefireRun::clearCurrent() {
    if (finished() || current_ >= route_.order.size()) return false;
    targetTimes_.push_back(targetElapsed_);
    ++current_;
    targetElapsed_ = 0;
    if (current_ == route_.order.size()) {
        end_ = End::Completed;
        return false;
    }
    return true;
}

void PrefireRun::die() {
    if (!finished()) end_ = End::Died;
}

void PrefireRun::abandon() {
    if (!finished()) end_ = End::Abandoned;
}

void PrefireRun::restart() {
    end_ = route_.valid() ? End::Running : End::Abandoned;
    current_ = 0;
    elapsed_ = targetElapsed_ = 0;
    shots_ = hits_ = 0;
    targetTimes_.clear();
}
