#include "game/drills/custom_duel.h"
#include "game/bots/rank_tactics.h"
#include "game/ui/language.h"
#include "game/modes/ranks.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>
#include <cstdint>

namespace {
bool finite(Vec3 v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
bool nearZone(Vec3 p,const std::vector<FallZone>& zones){
    for(const auto& z:zones)for(const Vec3 o:{Vec3{},Vec3{30,0,0},Vec3{-30,0,0},Vec3{0,30,0},Vec3{0,-30,0}})
        if(z.touches(p+o,196.f))return true;
    return false;
}
bool clearSight(const DuelConfig& c,const World& w){
    return w.isOpen(c.botStart+Vec3{0,0,165},c.playerStart+Vec3{0,0,165});
}
}

std::string validateDuelSpawn(Vec3 p,const World& w,const std::vector<FallZone>& zones){
    if(!finite(p))return "Invalid position";
    auto floor=w.raycast(p+Vec3{0,0,20},p-Vec3{0,0,20},true);
    if(!floor.found||floor.n.z<.55f||std::abs(20.f-40.f*floor.t)>12.f)return "Choose a walkable floor";
    // raycast orients the hit normal against the ray, including underside hits.
    const Vec3 support=p+Vec3{0,0,20.f-40.f*floor.t};
    const auto raw=w.stepUnder(support+Vec3{0,0,1},support-Vec3{0,0,1},World::kUntyped);
    // Raw triangles are clockwise: original normal points into the solid.
    if(raw.found&&raw.n.z>-.55f)return "Choose the top of a floor, not its underside";
    if(w.deeper(p+Vec3{0,0,46},42,150).background>1.f)return "Not enough standing clearance";
    // A capsule completely buried inside a closed mesh might touch no face.
    const Vec3 middle=p+Vec3{0,0,98};
    for(const auto& span:w.through(middle+Vec3{0,0,1500},middle-Vec3{0,0,1500}))
        if(!span.sheet&&span.in<.499f&&span.out>.501f)return "Position is inside solid geometry";
    if(nearZone(p,zones))return "Position enters a map death zone";
    return {};
}
std::string validateDuelConfig(const DuelConfig& c,const World& w,const std::vector<FallZone>& zones){
    if(c.botSpawnMode!=DuelBotSpawnMode::Automatic&&c.botSpawnMode!=DuelBotSpawnMode::Fixed&&c.botSpawnMode!=DuelBotSpawnMode::Circle&&c.botSpawnMode!=DuelBotSpawnMode::Points)return "Invalid opponent spawn mode";
    if(!std::isfinite(c.botSpawnRadius)||c.botSpawnRadius<0.f||c.botSpawnRadius>kMaxDuelSpawnRadius)return "Invalid opponent spawn radius";
    if(c.botRank < -1 || c.botRank >= int(kRanks.size()))return "Invalid opponent difficulty";
    if(auto error=validateDuelSpawn(c.playerStart,w,zones);!error.empty())return "Player: "+error;
    if(auto error=validateDuelSpawn(c.botStart,w,zones);!error.empty())return "Opponent: "+error;
    if(!std::isfinite(c.playerYaw)||!std::isfinite(c.botYaw))return "Invalid facing direction";
    if(std::hypot(c.playerStart.x-c.botStart.x,c.playerStart.y-c.botStart.y)<100.f&&std::abs(c.playerStart.z-c.botStart.z)<196.f)
        return "Player and opponent positions overlap";
    return {};
}
bool canDuelNavigate(const DuelConfig& c,const World& w,const Ways* ways){
    if(clearSight(c,w))return true; // valid opposite elevations may not have a walking route
    if(!ways||ways->empty())return false;
    int bot=ways->nearest(c.botStart),player=ways->nearest(c.playerStart);
    if(bot<0||player<0)return false;
    const Vec3 a=ways->at(bot)-c.botStart,b=ways->at(player)-c.playerStart;
    if(dot(a,a)>200.f*200.f||dot(b,b)>200.f*200.f)return false;
    return !ways->route(bot,player,30000).empty()||!ways->route(player,bot,30000).empty();
}
std::vector<Vec3> duelSpawnCandidates(const DuelConfig& c,const World& w,const Ways* ways,const std::vector<FallZone>& zones){
    std::vector<Vec3> out;
       if(!std::isfinite(c.botSpawnRadius)||c.botSpawnRadius<=0.f||c.botSpawnRadius>kMaxDuelSpawnRadius)return out;
    constexpr float tau=6.283185307f, goldenAngle=2.39996323f;
    // Area-distributed spiral with deterministic rotated sampling and an inner ring
    // so narrow walkable space near a large authored radius can still produce choices.
    constexpr int samples=64;
    const float minOffset=std::min(70.f,c.botSpawnRadius*.18f);
    const float spacing=std::min(120.f,std::max(4.f,c.botSpawnRadius*.14f));
    const float offset=std::fmod(std::abs(c.botStart.x*.031f+c.botStart.y*.017f),tau);
    for(int i=0;i<samples+12;++i){
        const float radius=i<samples?c.botSpawnRadius*std::sqrt((i+.5f)/samples):std::max(minOffset,std::min(c.botSpawnRadius,c.botSpawnRadius*.12f));
        const float angle=offset+(i<samples?i*goldenAngle:(i-samples)*tau/12);
        Vec3 p=c.botStart+Vec3{std::cos(angle)*radius,std::sin(angle)*radius,0};
        auto floor=w.raycast(p+Vec3{0,0,88},p-Vec3{0,0,98},true);
        if(!floor.found||floor.n.z<.55f)continue;
        p.z+=91.f-186.f*floor.t; // safe feet 3 cm over hit, not a copied floor elevation
        if(std::abs(p.z-c.botStart.z)>90.f)continue;
        if(std::hypot(p.x-c.botStart.x,p.y-c.botStart.y)<minOffset)continue;
        if(std::hypot(p.x-c.playerStart.x,p.y-c.playerStart.y)<100.f&&std::abs(p.z-c.playerStart.z)<196.f)continue;
        if(std::any_of(out.begin(),out.end(),[&](Vec3 q){return std::hypot(q.x-p.x,q.y-p.y)<spacing;}))continue;
        if(!validateDuelSpawn(p,w,zones).empty())continue;
        bool supported=true;
        for(Vec3 foot:{Vec3{30,0,0},Vec3{-30,0,0},Vec3{0,30,0},Vec3{0,-30,0}}){
            auto h=w.raycast(p+foot+Vec3{0,0,28},p+foot-Vec3{0,0,32},true);
            if(!h.found||h.n.z<.55f||std::abs(28.f-60.f*h.t)>25.f){supported=false;break;}
        }
        if(!supported)continue;
        // Same floor band is insufficient by itself: do not pick disconnected ledges
        // or inaccessible chambers. Use real nav route or actual line of sight.
        DuelConfig trial;trial.playerStart=c.playerStart;trial.botStart=p;
        if(!canDuelNavigate(trial,w,ways))continue;
        out.push_back(p);
    }
    return out;
}

std::string validateDuelBotSpawn(const DuelConfig& c,const DuelBotSpawn& spawn,const World& w,const std::vector<FallZone>& zones){
    if(!std::isfinite(spawn.yaw))return "Invalid opponent facing direction";
    if(auto e=validateDuelSpawn(spawn.pos,w,zones);!e.empty())return e;
    if(std::hypot(spawn.pos.x-c.playerStart.x,spawn.pos.y-c.playerStart.y)<100.f&&std::abs(spawn.pos.z-c.playerStart.z)<196.f)
        return "Player and opponent positions overlap";
    return {};
}
namespace {
using SpawnCell=std::tuple<int64_t,int64_t,int64_t>;
SpawnCell spawnCell(Vec3 p){return {int64_t(std::floor(double(p.x)/100)),int64_t(std::floor(double(p.y)/100)),int64_t(std::floor(double(p.z)/196))};}
struct SpawnPool {
    std::vector<DuelBotSpawn> values;
    std::map<SpawnCell,std::vector<size_t>> byCell;
    bool insert(const DuelBotSpawn& spawn){
        auto [x,y,z]=spawnCell(spawn.pos);
        for(int dx=-1;dx<=1;++dx)for(int dy=-1;dy<=1;++dy)for(int dz=-1;dz<=1;++dz){
            const auto it=byCell.find({x+dx,y+dy,z+dz});if(it==byCell.end())continue;
            for(size_t i:it->second){const Vec3 d=values[i].pos-spawn.pos;if(std::hypot(d.x,d.y)<100.f&&std::abs(d.z)<196.f)return false;}
        }
        byCell[{x,y,z}].push_back(values.size());values.push_back(spawn);return true;
    }
};
}

CustomDuel::CustomDuel(DuelConfig c,const World& w,std::shared_ptr<const Ways> nav,std::vector<FallZone> zones)
    :config_(c),world_(&w),navigation_(std::move(nav)),fallZones_(std::move(zones)){
    switch(effectiveBotSpawnMode(config_)){
        case DuelBotSpawnMode::Circle:
            for(Vec3 p:duelSpawnCandidates(config_,w,navigation_.get(),fallZones_))spawnCandidates_.push_back({p,config_.botYaw});
            break;
        case DuelBotSpawnMode::Points:{
            SpawnPool pool;pool.insert({config_.botStart,config_.botYaw});
            // Never copy the whole user vector during each geometric check.
            DuelConfig trial;trial.playerStart=config_.playerStart;
            for(const auto& spawn:config_.botSpawnPoints){
                if(!validateDuelBotSpawn(config_,spawn,w,fallZones_).empty()){++invalidSpawnPointCount_;continue;}
                trial.botStart=spawn.pos;
                if(!canDuelNavigate(trial,w,navigation_.get())||!pool.insert(spawn)){++invalidSpawnPointCount_;continue;}
            }
            spawnCandidates_=std::move(pool.values);
            break;}
        default:break;
    }
    reset(1);
}
DrillPlace CustomDuel::place(const DuelConfig& c){
    DrillPlace p;p.start=c.playerStart;p.yaw=c.playerYaw;p.heals=false;p.botRank=c.botRank;
    p.bots.living=1;p.bots.mode=Blended;p.bots.respawn=.1f;p.bots.lifelike=true;p.bots.knowsPlayer=false;
    p.bots.shootBack=true;p.bots.hears=true;p.bots.guns={BotGun::Vandal};p.bots.corpse=2.f;
    return p;
}
void CustomDuel::reset(unsigned seed){rng_.seed(seed);wins_=losses_=0;previousSpawn_=size_t(-1);playerBack();}
void CustomDuel::playerBack(){
    wait_=kReady;played_=elapsedEnd_=0;outcome_=Outcome::None;spawned_=placed_=wasFighting_=false;
    actualBotStart_=config_.botStart;actualBotYaw_=config_.botYaw;
    if(!spawnCandidates_.empty()){
        size_t index=0;
        if(spawnCandidates_.size()>1&&previousSpawn_<spawnCandidates_.size()){
            index=size_t(rng_())%(spawnCandidates_.size()-1);if(index>=previousSpawn_)++index;
        }else index=size_t(rng_())%spawnCandidates_.size();
        previousSpawn_=index;actualBotStart_=spawnCandidates_[index].pos;actualBotYaw_=spawnCandidates_[index].yaw;
    }
    playerFeet_=known_=config_.playerStart;route_={};walker_={};repath_=0;instincts_={};instincts_.begin(rng_);rememberRoundSeed();
}
void CustomDuel::finish(Outcome o){
    if(outcome_!=Outcome::None)return;
    outcome_=o;elapsedEnd_=0;wait_=0;
    if(o==Outcome::Win)++wins_;else ++losses_;
}
Command CustomDuel::steer(Command c)const{
    if(holds()){c.forward=c.side=0;c.jump=c.jumpHeld=false;}
    return c;
}
std::vector<std::pair<const char*,std::string>> CustomDuel::columns()const{
    return {{tr("WON"),std::to_string(wins_)},{tr("LOST"),std::to_string(losses_)}};
}
Drill::News CustomDuel::news()const{
    if(outcome_==Outcome::None)return {};
    return {outcome_==Outcome::Win?"DUEL WON":"DUEL LOST","",outcome_==Outcome::Win,elapsedEnd_,std::max(0.f,kBetween-elapsedEnd_)};
}
void CustomDuel::tick(float dt){
    dt=std::max(0.f,dt);
    if(outcome_!=Outcome::None){elapsedEnd_+=dt;return;}
    if(!spawned_)return; // countdown starts only once opponent exists, not while loading assets
    if(wait_>0)wait_=std::max(0.f,wait_-dt);else played_+=dt;
}
std::optional<Vec3> CustomDuel::appear(size_t which,const std::vector<Bot>&,const Vec3&){
    if(which!=0||outcome_!=Outcome::None)return {};
    if(spawned_){finish(Outcome::Win);return {};} // lost opponent, e.g. it fell off map, never respawn independently
    spawned_=true;return actualBotStart_;
}
void CustomDuel::prepare(size_t which,Bot& b,float){
    if(which!=0)return;
    if(!placed_){placed_=true;b.yaw=b.gaze=b.motion.look=b.motion.feet=actualBotYaw_;b.before=b.motion;}
    b.dozes=holds();b.holdsFire=holds()||horizontalSpeed(b.j)>60||!b.j.onGround;
    b.zoomed=false;
    if(holds()){b.faces=actualBotYaw_;b.nods=0;b.watches.reset();return;}
    if(b.seesPlayer)known_=playerFeet_;
    b.faces=b.fights()?std::optional<float>{}:std::optional<float>{std::atan2(known_.y-b.j.pos.y,known_.x-b.j.pos.x)};
    b.nods=std::atan2(known_.z-b.j.pos.z,std::max(100.f,std::hypot(known_.x-b.j.pos.x,known_.y-b.j.pos.y)));
    if(b.fights())b.watches.reset();else b.watches=known_+Vec3{0,0,165};
}
Command CustomDuel::drive(size_t which,const Bot& b,float dt){
    Command still;still.yaw=b.yaw;
    if(which!=0||holds()||!config_.botMoves)return still;
    if(b.fights()){
        if(!wasFighting_)instincts_.calm();wasFighting_=true;repath_=0;
        return instincts_.fight(b,*world_,false,dt);
    }
    wasFighting_=false;repath_=std::max(0.f,repath_-dt);
    if(repath_<=0&&(route_.path.empty()||walker_.there||dot(known_-route_.path.back(),known_-route_.path.back())>250.f*250.f)){
        repath_=rankTactics(b.tacticsRank).routePause;walker_={};route_={};route_.pos=b.j.pos;
        if(navigation_)route_.path=navigation_->walk(*world_,b.j.pos,known_,30000);
    }
    if(!route_.path.empty()&&!walker_.there)return walker_.move(route_,b,dt);
    return still;
}
bool CustomDuel::arrived(size_t which,const Bot& b){
    if(which!=0)return true;
    if(outcome_==Outcome::None&&nearZone(b.j.pos,fallZones_)){finish(Outcome::Win);return true;}
    return false;
}
