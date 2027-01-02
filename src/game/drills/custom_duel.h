#pragma once
#include "game/drills/drill.h"
#include "game/drills/instincts.h"
#include "game/drills/walker.h"
#include <memory>
#include <string>

struct DuelBotSpawn { Vec3 pos{}; float yaw=0; };
enum class DuelBotSpawnMode { Automatic, Fixed, Circle, Points };

struct DuelConfig {
    Vec3 playerStart{}, botStart{};
    float playerYaw=0, botYaw=0;
    bool skillsEnabled=true;
    int botRank=-1; // -1 inherits existing bot difficulty on entry; 0..8 select an independent rank
    bool botMoves=true; // stationary mode keeps native aiming and firing, only disables voluntary movement
    float botSpawnRadius=0.f; // cm, 0 copies the authored opponent center exactly
    DuelBotSpawnMode botSpawnMode=DuelBotSpawnMode::Automatic; // compatibility with radius-only config
    std::vector<DuelBotSpawn> botSpawnPoints; // unlimited user-authored alternatives, primary remains botStart/botYaw
};

inline DuelBotSpawnMode effectiveBotSpawnMode(const DuelConfig& c){
    return c.botSpawnMode==DuelBotSpawnMode::Automatic?
        (c.botSpawnRadius>0?DuelBotSpawnMode::Circle:DuelBotSpawnMode::Fixed):c.botSpawnMode;
}

// Both points are feet coordinates on the authored map, not eye/capsule centres.
// Empty string means valid. Does not move, clamp or replace the caller's draft.
std::string validateDuelSpawn(Vec3 feet,const World&,const std::vector<FallZone>&);
std::string validateDuelConfig(const DuelConfig&,const World&,const std::vector<FallZone>&);
bool canDuelNavigate(const DuelConfig&,const World&,const Ways*);
std::string validateDuelBotSpawn(const DuelConfig&,const DuelBotSpawn&,const World&,const std::vector<FallZone>&);

inline constexpr float kMaxDuelSpawnRadius=2000.f;
// Deterministic geometry sampler. Returns certified alternate floors (not the authored center).
std::vector<Vec3> duelSpawnCandidates(const DuelConfig&,const World&,const Ways*,const std::vector<FallZone>&);

class CustomDuel final:public Drill {
public:
    static constexpr float kReady=1.f,kBetween=1.f;
    enum class Outcome { None,Win,Loss };
    CustomDuel(DuelConfig config,const World&,std::shared_ptr<const Ways> navigation={},std::vector<FallZone> fallZones={});
    static DrillPlace place(const DuelConfig&);
    const DuelConfig& config()const{return config_;}
    Vec3 actualBotStart()const{return actualBotStart_;}
    float actualBotYaw()const{return actualBotYaw_;}
    size_t spawnCandidateCount()const{return spawnCandidates_.size();}
    size_t invalidSpawnPointCount()const{return invalidSpawnPointCount_;}
    Outcome outcome()const{return outcome_;}
    void reset(unsigned seed) override;
    void playerDied() override{finish(Outcome::Loss);}
    std::optional<std::pair<Vec3,float>> roundStart()const override{return std::pair{config_.playerStart,config_.playerYaw};}
    void playerBack() override;
    Command steer(Command c)const override;
    void confine(Player& p) override{playerFeet_=p.pos;}
    int number()const override{return wins_;}
    std::vector<std::pair<const char*,std::string>> columns()const override;
    bool over()const override{return outcome_!=Outcome::None && elapsedEnd_>=kBetween;}
    bool holds()const override{return wait_>0 || outcome_!=Outcome::None;}
    std::optional<std::pair<int,int>> score()const override{return std::pair{wins_,losses_};}
    std::optional<float> clock()const override{return played_;}
    int remaining()const override{return outcome_==Outcome::Win?0:1;}
    News news()const override;
    void tick(float dt) override;
    std::optional<Vec3> appear(size_t,const std::vector<Bot>&,const Vec3&) override;
    void prepare(size_t,Bot&,float) override;
    Command drive(size_t,const Bot&,float) override;
    bool arrived(size_t,const Bot&) override;
    void died(size_t which) override{if(which==0)finish(Outcome::Win);}
    void heard(const Vec3& point) override{if(!holds()){known_=point;known_.z-=100;repath_=0;}}
    void noise(const Vec3& point) override{if(!holds()){known_=point;repath_=0;}}
private:
    void finish(Outcome);
    DuelConfig config_;
    const World* world_;
    std::shared_ptr<const Ways> navigation_;
    std::vector<FallZone> fallZones_;
    Instincts instincts_;
    DrillSpot route_;
    Walker walker_;
    Vec3 playerFeet_{},known_{},actualBotStart_{};
    float actualBotYaw_=0;
    std::vector<DuelBotSpawn> spawnCandidates_;
    size_t invalidSpawnPointCount_=0;
    size_t previousSpawn_=size_t(-1);
    bool spawned_=false,placed_=false,wasFighting_=false;
    Outcome outcome_=Outcome::None;
    float played_=0,elapsedEnd_=0,repath_=0;
    int wins_=0,losses_=0;
};
