#include "iso.h"
#include <algorithm>
#include <cmath>
#include <limits>
namespace {
float length(Vec3 p){return std::sqrt(dot(p,p));}
Vec3 unit(Vec3 p){float n=length(p);return n>.001f?p*(1.f/n):Vec3{1,0,0};}
Vec3 flat(Vec3 p){return unit({p.x,p.y,0});}
float tick(float x,float dt){return std::max(0.f,x-dt);}
float dist2seg(Vec3 p,Vec3 a,Vec3 b){Vec3 d=b-a;float k=std::clamp(dot(p-a,d)/std::max(.001f,dot(d,d)),0.f,1.f);Vec3 q=p-a-d*k;return dot(q,q);}
constexpr float waveLife=5.4f,waveDistance=2750.f,focusTime=12.f,orbRadius=45.f;
const char* equipEvent[]={"C.equip","Q.equip","E.cast","X.equip"};
const char* cancelEvent[]={"C.cancel","Q.cancel","E.cancel","X.cancel"};
}
void Iso::refill(){
    c_=q_=e_=1;selected_=castSlot_=-1;equip_=cast_=focus_=shieldTag_=warning_=duelClock_=0;shield_=fire_=alt_=false;
    hp_=100;armor_=0;phase_=None;request_.reset();result_.reset();requestTaken_=duelWon_=duelTimedOut_=false;
    waves_.clear();bolts_.clear();orbs_.clear();hit_.clear();bots_.clear();events.clear();pulses.clear();ultimate={7,7,false};show();
}
void Iso::drop(){auto result=result_;auto req=request_;bool active=duelActive();refill();if(active&&req)result_=DuelResult{*req,false,false};else result_=result;events.push_back({"reset"});}
const char* Iso::label(size_t k)const{static const char* names[]={"CONTINGENCY","UNDERCUT","DOUBLE TAP","KILL CONTRACT"};return k<4?names[k]:"";}
const char* Iso::timerLabel()const{return duelActive()?"KILL CONTRACT":shield_?"SHIELD / FOCUS":"FOCUS";}
std::string Iso::hint()const{
    if(warning_>0)return "KILL CONTRACT: ARENA HOST NOT CONNECTED";
    if(phase_==Awaiting)return "KILL CONTRACT: MATCH FOUND";
    if(phase_==Intro)return "KILL CONTRACT: PREPARE";
    if(phase_==Dueling)return "KILL CONTRACT: ELIMINATE OPPONENT";
    if(phase_==Exit)return "KILL CONTRACT: RETURNING";
    if(selected_==AbilityC)return "FIRE: WALL | ALT FIRE: SLOW WALL";
    if(selected_==AbilityX)return "FIRE TO CAPTURE | ONLY FIRST OPPONENT";
    if(focus_>0&&!orbs_.empty())return "SHOOT THE ORB TO REFRESH SHIELD";
    return {};
}
void Iso::push(Command& c,const Player&,const World&,float)const{
    if(phase_==Awaiting||phase_==Intro||phase_==Exit)c.top=0;
    else if(shieldTag_>0)c.top*=.35f;
}
float Iso::weaponTimeFactor(bool reloading,bool)const{return reloading&&focus_>0?1.5f:1.f;}
void Iso::cancel(){if(selected_>=0)events.push_back({cancelEvent[selected_]});selected_=-1;equip_=0;}
void Iso::select(int k){
    if(selected_==k||cast_>0||phase_!=None||(k==AbilityC&&c_<=0)||(k==AbilityQ&&q_<=0)||(k==AbilityE&&e_<=0)||(k==AbilityX&&ultimate.now<ultimate.most))return;
    cancel();selected_=k;equip_=k==AbilityX?1.1f:.8f;events.push_back({equipEvent[k]});
    if(k==AbilityE){selected_=-1;equip_=0;castSlot_=k;cast_=1.f;if(!endless)--e_;}
}
void Iso::after(int k,float time){selected_=-1;equip_=0;castSlot_=k;cast_=time;}
void Iso::shieldOn(){shield_=true;focus_=focusTime;events.push_back({"E.shield"});}
void Iso::endFocus(){
    if(shield_)events.push_back({"E.shieldEnd"});
    if(focus_>0||shield_)events.push_back({"E.focusEnd"});
    shield_=false;focus_=0;
}
float Iso::absorbTemporary(float damage){
    if(damage<=0||!shield_)return damage;
    shield_=false;shieldTag_=.5f;events.push_back({"E.break"});show();return 0;
}
void Iso::killed(bool){if(!ultimate.active)ultimate.now=std::min(ultimate.most,ultimate.now+1);show();}
void Iso::spawnOrb(Vec3 at,bool ultimateWin){
    Vec3 center=at+Vec3{0,0,220};int id=nextId_++;
    orbs_.push_back({id,center,3});events.push_back({ultimateWin?"E.ultOrb":"E.orb",id,center});
}
void Iso::observeKill(Vec3 at){
    if(phase_==Dueling){finishDuel(true,at);return;}
    if(phase_==None&&focus_>0)spawnOrb(at);
    show();
}
std::optional<float> Iso::shootOrb(Vec3 from,Vec3 dir,float nearestHit){
    dir=unit(dir);auto chosen=orbs_.end();float best=nearestHit;
    for(auto i=orbs_.begin();i!=orbs_.end();++i){
        Vec3 m=from-i->center;float b=dot(m,dir),c=dot(m,m)-orbRadius*orbRadius,d=b*b-c;
        if(d<0)continue;float t=std::max(0.f,-b-std::sqrt(d));
        if(-b+std::sqrt(d)<0||t>=best)continue;best=t;chosen=i;
    }
    if(chosen==orbs_.end())return {};
    events.push_back({"E.collect",chosen->id,chosen->center});orbs_.erase(chosen);
    events.push_back({"E.focus"});shieldOn();show();return best;
}
PracticeResult Iso::resolveUndercut(Bots& bots,const PracticePulse& pulse){
    PracticeResult result;
    if(!pulse.source||std::string(pulse.source)!="Iso:Q"||pulse.coverage.size()!=2)return result;
    auto& seen=hit_[int(pulse.innerRange)];
    for(size_t i=0;i<bots.list.size();++i){
        auto& b=bots.list[i];if(!b.alive||!b.exists||b.practiceFriendly||seen.count(i))continue;
        Vec3 torso=b.j.pos+Vec3{0,0,90};
        if(dist2seg(torso,pulse.coverage[0],pulse.coverage[1])>pulse.range*pulse.range)continue;
        seen.insert(i);b.fragile=std::max(b.fragile,pulse.reveal);b.suppressed=std::max(b.suppressed,pulse.reveal);b.suppressionNotice=2.5f;result.revealed++;
    }
    return result;
}
void Iso::beginCapture(const AbilityInput& in,const Player& p){
    if(!endless)ultimate.now=0;ultimate.active=true;
    phase_=Capture;duelClock_=.9f;captureFrom_=p.pos;captureDir_=flat(in.look);request_.reset();result_.reset();requestTaken_=false;
    events.push_back({"X.cast"});after(AbilityX,.9f);
}
void Iso::advanceCapture(){
    const Vec3 side{-captureDir_.y,captureDir_.x,0};float best=3601;std::optional<Vec3> target;
    for(auto p:bots_){Vec3 delta=p-captureFrom_;float d=dot(delta,captureDir_);if(d<0||d>3600||d>=best||std::abs(dot(delta,side))>750||std::abs(delta.z)>500)continue;best=d;target=p;}
    if(!target){phase_=None;ultimate.active=false;events.push_back({"X.miss"});return;}
    request_=DuelRequest{captureFrom_,*target,captureDir_,hp_,armor_};phase_=Awaiting;duelClock_=1.5f;events.push_back({"X.match"});
}
std::optional<Iso::DuelRequest> Iso::takeDuelRequest(){if(phase_!=Awaiting||requestTaken_)return {};requestTaken_=true;return request_;}
bool Iso::startDuel(){
    if(phase_!=Awaiting||!request_||!requestTaken_)return false;
    phase_=Intro;duelClock_=2.f;events.push_back({"X.enter"});events.push_back({"X.marker",0,request_->playerOrigin});show();return true;
}
void Iso::finishDuel(bool won,Vec3 corpse){
    if(phase_!=Dueling)return;
    duelWon_=won;duelTimedOut_=false;duelOrb_=corpse;phase_=Exit;duelClock_=2.f;events.push_back({"X.exit"});
}
std::optional<Iso::DuelResult> Iso::takeDuelResult(){auto r=result_;result_.reset();return r;}
void Iso::tickDuel(float dt){
    if(phase_==None)return;duelClock_=tick(duelClock_,dt);
    if(duelClock_>0)return;
    if(phase_==Capture){advanceCapture();return;}
    if(phase_==Awaiting){request_.reset();phase_=None;ultimate.active=false;warning_=3;return;}
    if(phase_==Intro){phase_=Dueling;duelClock_=13.f;return;}
    if(phase_==Dueling){duelWon_=false;duelTimedOut_=true;phase_=Exit;duelClock_=2.f;events.push_back({"X.exit"});return;}
    if(phase_==Exit){
        if(request_){result_=DuelResult{*request_,duelWon_,duelTimedOut_};if(duelWon_){focus_=focusTime;events.push_back({"E.focus"});spawnOrb(request_->playerOrigin,true);}}
        request_.reset();phase_=None;ultimate.active=false;events.push_back({"X.markerEnd"});
    }
}
void Iso::step(const AbilityInput& in,const Player& p,const World& w,float dt){
    float oldCast=cast_;equip_=tick(equip_,dt);cast_=tick(cast_,dt);shieldTag_=tick(shieldTag_,dt);warning_=tick(warning_,dt);
    if(oldCast>0&&cast_<=0&&castSlot_==AbilityE){events.push_back({"E.focus"});shieldOn();}
    if(focus_>0){focus_=tick(focus_,dt);if(focus_<=0){events.push_back({"E.focusEnd"});if(shield_)events.push_back({"E.shieldEnd"});shield_=false;}}
    if(in.leaves)cancel();
    if(phase_==None&&cast_<=0){
        for(int k=0;k<4;k++)if(in.clicked[k])select(k);
        const bool fire=in.fire&&!fire_,alt=in.burst&&!alt_;
        if(equip_<=0&&selected_>=0&&(fire||(alt&&selected_==AbilityC))){
            int k=selected_;
            if(k==AbilityC){
                Vec3 d=flat(in.look),at=p.pos+d*500.f;
                if(auto h=w.raycast(at+Vec3{0,0,200},at-Vec3{0,0,600},true);h.found&&h.n.z>.4f)at.z+=200.f-800.f*h.t;
                int id=nextId_++;waves_.push_back({id,at,at,d,0,alt&&!fire});events.push_back({"C.cast"});events.push_back({"C.wall",id,at});if(!endless)--c_;after(k,.5f);
            }else if(k==AbilityQ){
                Vec3 d=unit(in.look);Vec3 at=in.eye+d*35.f;int id=nextId_++;bolts_.push_back({id,at,at,d});events.push_back({"Q.cast"});events.push_back({"Q.fly",id,at});if(!endless)--q_;after(k,.5f);
            }else if(k==AbilityX)beginCapture(in,p);
        }
    }
    for(auto& a:waves_){a.before=a.center;float d=std::min(dt,std::max(0.f,waveLife-a.age));a.age+=d;a.center=a.center+a.dir*(waveDistance/waveLife*(a.slow?.5f:1.f)*d);
        if(auto h=w.raycast(a.center+Vec3{0,0,160},a.center-Vec3{0,0,400},true);h.found&&h.n.z>.4f)a.center.z+=160.f-560.f*h.t;
        if(a.age>=waveLife)events.push_back({"C.end",a.id,a.center});}
    std::erase_if(waves_,[](const Wave& a){return a.age>=waveLife;});
    for(auto& a:bolts_){float d=std::min(dt,std::max(0.f,1.55f-a.age));a.age+=d;a.before=a.pos;a.pos=a.pos+a.dir*(2250.f*d);
        PracticePulse pulse{PracticePulse::Suppression,a.pos,a.dir,300,0,4,"Iso:Q"};pulse.innerRange=float(a.id);pulse.coverage={a.before,a.pos};pulses.push_back(std::move(pulse));
        if(a.age>=1.55f)events.push_back({"Q.end",a.id,a.pos});}
    std::erase_if(bolts_,[](const Bolt& a){return a.age>=1.55f;});
    for(auto& a:orbs_){a.left=tick(a.left,dt);if(a.left<=0)events.push_back({"E.orbEnd",a.id,a.center});}
    std::erase_if(orbs_,[](const Orb&a){return a.left<=0;});
    if(hit_.size()>256&&bolts_.empty())hit_.clear();
    tickDuel(dt);fire_=in.fire;alt_=in.burst;show();
}
void Iso::show(){
    slots[AbilityC]={c_,1,c_>0,selected_==AbilityC};slots[AbilityQ]={q_,1,q_>0,selected_==AbilityQ};slots[AbilityE]={e_,1,e_>0||focus_>0,cast_>0&&castSlot_==AbilityE};slots[AbilityX]={ultimate.now>=ultimate.most?1:0,1,ultimate.active||ultimate.now>=ultimate.most,selected_==AbilityX};
    timer=phase_==Dueling?Timer{duelClock_,13.f}:focus_>0?Timer{focus_,focusTime}:Timer{};
    walls.clear();bulletBarriers.clear();thrown.clear();markers.clear();
    for(const auto& a:waves_){Vec3 side{-a.dir.y,a.dir.x,0};float height=500.f*std::min({1.f,a.age/.4f,(waveLife-a.age)/.4f});
        Vec3 front=a.center-a.dir*5.f,left=front-side*131,right=front+side*131;
        Vec3 ltip=left-a.dir*141.f-side*80.f,rtip=right-a.dir*141.f+side*80.f;
        for(auto barrier:{World::VeilWall{left,right,height},World::VeilWall{ltip,left,height},World::VeilWall{right,rtip,height}}){walls.push_back(barrier);bulletBarriers.push_back(barrier);}
        thrown.push_back({a.id,a.center,a.before,a.dir,a.age});}
    for(const auto& a:bolts_)thrown.push_back({a.id,a.pos,a.before,a.dir,a.age});
    for(const auto& a:orbs_)markers.push_back({PracticeMarker::Orb,a.center,a.center,orbRadius,a.left});
    if(phase_==Capture)markers.push_back({PracticeMarker::Beam,captureFrom_,captureFrom_+captureDir_*3600.f,750,duelClock_});
}