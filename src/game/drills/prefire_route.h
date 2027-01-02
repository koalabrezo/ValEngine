// Ordered prefire routes. Kept in val_rules so route progression and scoring can be tested without rendering.
#pragma once
#include "game/drills/drill_plan.h"
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

struct PrefireRoute {
    std::string title;
    DrillPlan drill;                 // Reuses the map-relative start and bot placement data.
    std::vector<size_t> order;       // Indices into drill.spots; order is authored, never randomized.

    bool valid(std::string* why = nullptr) const;
};

class PrefireRun {
public:
    enum class End { Running, Completed, Died, Abandoned };

    explicit PrefireRun(PrefireRoute route);

    bool valid() const { return route_.valid(); }
    End end() const { return end_; }
    bool finished() const { return end_ != End::Running; }
    size_t currentIndex() const { return current_; } // Index in route.order, not drill.spots.
    size_t cleared() const { return current_; }
    size_t total() const { return route_.order.size(); }
    std::optional<size_t> currentSpot() const;
    float elapsed() const { return elapsed_; }
    float targetElapsed() const { return targetElapsed_; }
    int shots() const { return shots_; }
    int hits() const { return hits_; }
    int misses() const { return shots_ - hits_; }
    float accuracy() const { return shots_ ? 100.f * float(hits_) / float(shots_) : 0.f; }
    const std::vector<float>& targetTimes() const { return targetTimes_; }
    const PrefireRoute& route() const { return route_; }

    void tick(float seconds);
    void recordShot(bool hit);
    bool clearCurrent(); // Advances exactly one authored target; true when another target remains.
    void die();
    void abandon();
    void restart();

private:
    PrefireRoute route_;
    End end_ = End::Running;
    size_t current_ = 0;
    float elapsed_ = 0, targetElapsed_ = 0;
    int shots_ = 0, hits_ = 0;
    std::vector<float> targetTimes_;
};
