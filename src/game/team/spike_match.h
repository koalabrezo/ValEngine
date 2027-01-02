// A local two-team match. Team membership is stable across the change of ends.
// The human owns exactly one living body at a time, including after a takeover.
#pragma once
#include "game/drills/drill.h"
#include "game/drills/walker.h"
#include "game/maps/ways.h"
#include <array>

class SpikeMatch final : public Drill {
public:
    static constexpr int kTeam = 5, kFriends = kTeam - 1, kBots = kTeam * 2 - 1, kWin = 13;
    static constexpr float kRound = 100, kPlant = 4;
    SpikeMatch(const World& world, std::shared_ptr<const Ways> ways, Bots& bots, Player& human, bool defendFirst);
    // Map spawns are in two groups. As in free play the first group defends.
    bool configure(const std::vector<Vec3>& spawns, const std::vector<BombSite>& sites);
    DrillPlace place() const;
    void reset(unsigned seed) override;
    void playerBack() override;
    void playerDied() override;
    Command steer(Command c) const override { return holds() || !alive_ ? Command{} : c; }
    void confine(Player&) override {}
    int number() const override { return kills_; }
    void playerKill() { ++kills_; }
    std::vector<std::pair<const char*, std::string>> columns() const override;
    bool over() const override { return ended_ && !finished() && since_ >= pause_; }
    bool attacks() const override { return attack_; }
    bool holds() const override { return wait_ > 0 || ended_; }
    std::optional<std::pair<int, int>> score() const override { return std::pair{ours_, theirs_}; }
    std::optional<float> clock() const override { return spike_ ? spike_->left() : left_; }
    int remaining() const override;
    News news() const override;
    int round() const { return round_; }
    bool finished() const { return ours_ >= kWin || theirs_ >= kWin; }
    bool canPlant() const;
    void holdPlant(float yaw);
    bool carrying() const { return carrier_ == Spike::kPlayer; }
    float progress() const { return planting_ / kPlant; }
    std::string objective() const;
    std::optional<Vec3> marker() const;
    std::optional<Vec3> knownSpike() const;
    int spectator(int current, int direction) const;
    bool takeOver(int which);

    void tick(float dt) override;
    std::optional<Vec3> appear(size_t which, const std::vector<Bot>&, const Vec3&) override;
    void prepare(size_t which, Bot& b, float dt) override;
    Command drive(size_t which, const Bot& b, float dt) override;
    bool arrived(size_t, const Bot&) override { return false; }
    void died(size_t which) override;

private:
    struct Site {
        BombSite zone;
        Vec3 plant;
        std::array<Vec3, kTeam> posts;
    };
    struct Seat {
        bool spawned = false, out = false, busy = false;
        SpikeRun run;
        std::optional<Vec3> goal;
        float retry = 0;
    };
    const World& world_;
    std::shared_ptr<const Ways> ways_;
    Bots& bots_;
    Player& human_;
    bool defendFirst_;
    std::array<Vec3, kTeam * 2> starts_{};
    std::vector<Site> sites_;
    std::array<Seat, kBots> seats_{};
    std::mt19937 rng_;
    int ours_ = 0, theirs_ = 0, round_ = 0, kills_ = 0;
    bool attack_ = false, alive_ = true, ended_ = false, won_ = false;
    float left_ = 0, since_ = 0, pause_ = 0;
    std::string reason_;
    size_t site_ = 0;
    std::optional<size_t> alarm_;
    float alert_ = 0;
    int carrier_ = Spike::kNobody, runner_ = Spike::kNobody;
    Vec3 dropped_;
    std::optional<float> plantYaw_;
    float planting_ = 0;
    int start(bool attacker) const { return attacker ? kTeam : 0; }
    bool attacker(size_t i) const { return (i < kFriends) == attack_; }
    int count(bool ours) const;
    void finish(bool attackersWon, const char* reason);
    void drop(Vec3 at);
    int closest(bool attackers, Vec3 point) const;
    void coordinate(float dt);
    void plant(float dt);
    void defuse(float dt);
    void send(size_t which, const Bot& b, Vec3 goal, float dt);
};
