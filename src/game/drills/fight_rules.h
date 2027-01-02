// What whoever plays can change of a training mode. Each mode keeps its own changes, on every map, by its title; the ones it does not
// have are as the mode was made.
#pragma once
#include <array>
#include <cstddef>
#include <optional>

enum class FightRule { Hidden, Pace, Gap, Ready, Freeze, InOrder, NextAfterDeath, Learn };

struct FightRuleInfo {
    const char* key;  // in the file of the settings
    float least, most;
};

inline constexpr std::array<FightRuleInfo, 8> kFightRules{{
    {"hidden_spawns", 0, 1},  // who comes never appears where the player sees it
    {"pace", 50, 300},  // %: how fast the bots of a fight come, one after the other
    {"gap", 0, 5},  // seconds from a fight to the next one
    {"ready", 0, 5},  // seconds before the first bot of a fight
    {"freeze", 0, 1},  // the player stands still until then
    {"in_order", 0, 1},  // 0: shuffled
    {"next_after_death", 0, 1},  // 0: the same fight again
    {"learn", 0, 1},  // a fight that was lost comes again soon
}};

class FightChanges {
public:
    std::optional<float>& operator[](FightRule r) { return values_[size_t(r)]; }
    const std::optional<float>& operator[](FightRule r) const { return values_[size_t(r)]; }
    int count() const {
        int n = 0;
        for (const auto& v : values_) n += v.has_value();
        return n;
    }
private:
    std::array<std::optional<float>, kFightRules.size()> values_;
};
