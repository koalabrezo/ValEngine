#pragma once
#include "game/drills/drill.h"
#include "game/drills/walker.h"
#include "game/maps/ways.h"

// Seat 0 is the local player. The rest keep the same identity across respawns.
// Bot indices and Bot::kPlayer are translated only at the API boundary.
class LocalDeathmatch final : public Drill {
public:
    static constexpr int kTarget = 100;
    static constexpr float kRespawn = 1.5f, kLifetime = 6.f;
    struct Pack { Vec3 point; float left = kLifetime; };
    struct Seat { int kills = 0, deaths = 0; };
    LocalDeathmatch(const World& world, std::shared_ptr<const Ways> ways, Bots& bots, Player& human, float& life, bool team, bool duel=false, float half=0);
    DrillPlace place() const;
    void reset(unsigned seed) override;
    void playerBack() override;
    void playerDied() override;
    Command steer(Command c) const override { return holds() || dead_ ? Command{} : c; }
    void confine(Player&) override {}
    int number() const override { return seats_[0].kills; }
    std::vector<std::pair<const char*, std::string>> columns() const override;
    bool over() const override { return dead_ && !finished() && respawn_ <= 0; }
    bool holds() const override { return wait_ > 0 || finished() || between_; }
    std::optional<std::pair<int, int>> score() const override;
    std::optional<float> clock() const override { return {}; }
    int remaining() const override { return -1; }
    News news() const override;
    void tick(float dt) override;
    std::optional<Vec3> appear(size_t which, const std::vector<Bot>&, const Vec3&) override;
    void prepare(size_t which, Bot& b, float dt) override;
    Command drive(size_t which, const Bot& b, float dt) override;
    bool arrived(size_t, const Bot&) override { return false; }
    void died(size_t which) override;

    void frag(int who);
    bool duel() const { return duel_; }
    int target() const { return duel_ ? 10 : kTarget; }
    bool between() const { return between_; }
    bool teams() const { return team_; }
    bool finished() const { return winner_ >= 0; }
    float respawn() const { return respawn_; }
    int healed() const { return heals_; }
    const auto& packs() const { return packs_; }
    const auto& seats() const { return seats_; }
    std::vector<int> order() const;
private:
    const World& world_;
    std::shared_ptr<const Ways> ways_;
    Bots& bots_;
    Player& human_;
    float& life_;
    bool team_,duel_,between_=false;
    float half_;
    Vec3 rival_;
    void duelSpawns();
    std::vector<Seat> seats_;
    std::vector<Pack> packs_;
    struct Route { SpikeRun run; float retry = 0; bool walking = false; };
    std::vector<Route> routes_;
    std::mt19937 rng_;
    Vec3 spawn_, center_;
    bool dead_ = false;
    int winner_ = -1, heals_ = 0;
    float respawn_ = 0, since_ = 0;
    Vec3 spawnPoint(int who);
    void drop(Vec3 feet);
    bool inReach(Vec3 feet, Vec3 point) const;
};
