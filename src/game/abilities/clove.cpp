#include "game/abilities/clove.h"
#include <algorithm>
#include <cmath>
#include <utility>
namespace {
float length(Vec3 a){return std::sqrt(dot(a,a));}
Vec3 unit(Vec3 a){return a*(1.f/std::max(.001f,length(a)));}
float tick(float a,float d){return std::max(0.f,a-d);}
constexpr float kPickWindow=4.5f,kOverheal=10.f,kHaste=3.f,kMeddleWindup=.75f,kMeddleLife=5.f;
constexpr float kDeathWindow=4.f,kRevive=1.5f,kGhost=2.f,kEmbody=.8f,kFight=10.f;
constexpr float kSmokeIncoming=1.f;
float smokeLife(bool dead){return dead?6.f:14.f;}
const char* phaseEvent(bool dead,const char* alive,const char* deceased){return dead?deceased:alive;}
}
const char* Clove::label(size_t k)const{static const char* n[]={"PICK-ME-UP","MEDDLE","RUSE","NOT DEAD YET"};return k<4?n[k]:"";}
void Clove::refill(){
 c_=q_=1;e_=2;selected_=castSlot_=-1;equip_=cast_=recharge_=speed_=extra_=sustain_=gainLeft_=waiting_=revive_=ghost_=embody_=fight_=selfDamage_=selfMeddle_=0;
 wasFire_=wasAlt_=restoreArmor_=failed_=dead_=available_=false;corpses_.clear();flights_.clear();smokes_.clear();marks_.clear();target_.reset();ultimate={8,8,false};events.clear();pulses.clear();show();
}
void Clove::drop(){refill();events.push_back({"reset"});}
void Clove::onDeath(Vec3 at){
 cancel();dead_=true;e_=std::min(1,e_);deathOrigin_=at;waiting_=revive_=ghost_=embody_=fight_=cast_=0;ultimate.active=false;
 if(speed_>0||sustain_>0||extra_>0)events.push_back({"C.buffEnd"});
 speed_=sustain_=extra_=gainLeft_=selfMeddle_=0;
 for(const auto& c:corpses_)events.push_back({"C.corpseEnd",c.id,c.pos});
 corpses_.clear();updateAvailable();show();
}
void Clove::killed(bool){if(!ultimate.active)ultimate.now=std::min(ultimate.most,ultimate.now+1);show();}
void Clove::updateAvailable(){
 bool now=c_>0&&!corpses_.empty()&&!postDeathRuse();
 if(now!=available_){available_=now;events.push_back({now?"C.available":"C.unavailable"});}
}
void Clove::observeKill(Vec3 p){
 if(c_>0&&!postDeathRuse()){int id=nextId_++;corpses_.push_back({id,p,0});events.push_back({"C.corpse",id,p});updateAvailable();}
 if(fight_>0){fight_=0;ultimate.active=false;events.push_back({"X.success"});}
}
float Clove::absorbTemporary(float damage){if(damage<=0)return damage;const float used=std::min(extra_,damage);extra_-=used;return damage-used;}
float Clove::selfDecay()const{
 if(selfMeddle_<=0)return 0;const float age=kMeddleLife-selfMeddle_,factor=age<.75f?age/.75f:age<3.25f?1.f:selfMeddle_/1.75f;
 return std::min(std::max(0.f,health_+armor_-1.f),90.f*std::clamp(factor,0.f,1.f));
}
float Clove::takeSelfDamage(){return std::exchange(selfDamage_,0.f);}
std::optional<float> Clove::takeRestoredArmor(){if(std::exchange(restoreArmor_,false))return 0.f;return {};}
bool Clove::preventLethal(){
 if(waiting_>0||revive_>0||ghost_>0)return true;
 if(ultimate.now<ultimate.most||fight_>0||embody_>0||failed_||dead_)return false;
 cancel();e_=std::min(1,e_);deathOrigin_=lastPos_;waiting_=kDeathWindow;extra_=sustain_=gainLeft_=speed_=0;events.push_back({"C.buffEnd"});events.push_back({"X.pending"});show();return true;
}
void Clove::finishRes(){
 ghost_=0;embody_=kEmbody;events.push_back({"X.embody"});castSlot_=AbilityX;
}
void Clove::push(Command& c,const Player&,const World&,float)const{
 if(dead_||waiting_>0||revive_>0||embody_>0){c.forward=c.side=0;c.jump=false;}
 else if(speed_>0)c.top*=1.1f;
}
void Clove::cancel(){
 if(selected_>=0){static const char* n[]={"C.cancel","Q.cancel","E.cancel","X.cancel"};events.push_back({selected_==AbilityE&&postDeathRuse()?"E.deadCancel":n[selected_]});}
 selected_=-1;equip_=0;marks_.clear();target_.reset();
}
void Clove::after(int k,float t){selected_=-1;castSlot_=k;cast_=t;target_.reset();marks_.clear();}
void Clove::select(int k){
 if(selected_==k||cast_>0||revive_>0||ghost_>0||embody_>0||k==AbilityC||k==AbilityX||(k==AbilityQ&&(q_<=0||postDeathRuse()))||(k==AbilityE&&availableSmokes()<=0))return;
 cancel();selected_=k;equip_=k==AbilityQ?.8f:.6f;events.push_back({k==AbilityQ?"Q.equip":postDeathRuse()?"E.deadEquip":"E.equip"});
}
void Clove::step(const AbilityInput& in,const Player& p,const World& w,float dt){
 lastPos_=p.pos;const float beforeEquip=equip_;equip_=tick(equip_,dt);cast_=tick(cast_,dt);selfMeddle_=tick(selfMeddle_,dt);
 // Native FXC starts EquipSparks at .5s; resolve its current weapon bone at that instant then follow the camera.
 if(selected_==AbilityQ&&beforeEquip>.3f&&equip_<=.3f)events.push_back({"Q.equipSparks"});
 float oldSpeed=speed_,oldSustain=sustain_;speed_=tick(speed_,dt);sustain_=tick(sustain_,dt);
 if(oldSpeed>0&&speed_<=0)events.push_back({"C.hasteEnd"});
 if(sustain_>0&&gainLeft_>0){const float cap=std::clamp(150-health_-armor_,0.f,50.f);float gained=std::min({gainLeft_,std::max(0.f,cap-extra_),50.f*dt});extra_+=gained;gainLeft_-=gained;}
 if(oldSustain>0&&sustain_<=0){gainLeft_=0;events.push_back({"C.buffEnd"});if(extra_>0)events.push_back({"C.decay"});}
 if(sustain_<=0)extra_=tick(extra_,dt*25);
 if(recharge_>0){recharge_=tick(recharge_,dt);int cap=postDeathRuse()?1:2;if(recharge_<=0&&e_<cap){++e_;if(e_<cap)recharge_=40;}}
 for(auto& c:corpses_){float old=c.age;c.age+=dt;if(old<kPickWindow&&c.age>=kPickWindow)events.push_back({"C.corpseEnd",c.id,c.pos});}
 std::erase_if(corpses_,[](const Corpse& c){return c.age>=kPickWindow;});updateAvailable();
 const bool press=in.fire&&!wasFire_,alt=in.burst&&!wasAlt_;
 if(waiting_>0){
    if(in.clicked[AbilityX]){cancel();waiting_=0;revive_=kRevive;ultimate.active=true;if(!endless)ultimate.now=0;events.push_back({"X.start"});}
    else{waiting_=tick(waiting_,dt);if(waiting_<=0){failed_=true;selfDamage_=500;events.push_back({"X.windowEnd"});}}
 }else if(revive_>0){
    revive_=tick(revive_,dt);if(revive_<=0){ghost_=kGhost;restoreArmor_=true;if(e_<2&&recharge_<=0)recharge_=40;events.push_back({"X.ghost"});}
 }else if(ghost_>0){
    ghost_=tick(ghost_,dt);if(ghost_<=0||in.clicked[AbilityX])finishRes();
 }else if(embody_>0){
    embody_=tick(embody_,dt);if(embody_<=0){fight_=kFight;events.push_back({"X.fighting"});}
 }else if(fight_>0){fight_=tick(fight_,dt);if(fight_<=0){failed_=true;selfDamage_=500;ultimate.active=false;events.push_back({"X.fail"});}}
 if(in.leaves)cancel();
 if(revive_<=0&&ghost_<=0&&embody_<=0&&cast_<=0&&(!failed_||dead_)){
    if(in.clicked[AbilityC]&&c_>0&&!postDeathRuse()){
      auto best=corpses_.end();float score=.90f;
      for(auto it=corpses_.begin();it!=corpses_.end();++it){Vec3 d=it->pos+Vec3{0,0,70}-in.eye;float a=dot(unit(d),unit(in.look));if(length(d)<2000&&a>score&&w.sees(in.eye,it->pos+Vec3{0,0,40})){best=it;score=a;}}
      if(best!=corpses_.end()){
        events.push_back({"C.cast"});events.push_back({"C.absorb",best->id,best->pos});extra_=0;gainLeft_=std::clamp(150-health_-armor_,0.f,50.f);sustain_=kOverheal;speed_=kHaste;
        events.push_back({"C.buff"});events.push_back({"C.haste"});if(!endless)--c_;
        for(const auto& c:corpses_)if(c.id!=best->id)events.push_back({"C.corpseEnd",c.id,c.pos});corpses_.clear();updateAvailable();after(AbilityC,.7f);
      }
    }
    for(int k:{AbilityQ,AbilityE})if(in.clicked[k])select(k);
    if(selected_==AbilityQ&&press&&equip_<=0){int id=nextId_++;Vec3 dir=unit(in.look);flights_.push_back({id,in.eye,in.eye,dir*2900.f});events.push_back({"Q.cast"});events.push_back({"Q.fly",id,in.eye});if(!endless)--q_;after(AbilityQ,.7f);}
    if(selected_==AbilityE){
      target_.reset();Vec3 from=ruseCenter(p.pos);
      const auto withinRange=[&](Vec3 at){return std::hypot(at.x-from.x,at.y-from.y)<=mapRange();};
      // Ruse stays centered as Clove walks. Never retain stale marks outside the current cast radius.
      std::erase_if(marks_,[&](Vec3 at){return !withinRange(at);});
      if(in.mapTarget&&withinRange(*in.mapTarget))target_=in.mapTarget;
      if(press&&equip_<=0&&target_&&size_t(availableSmokes())>marks_.size()){if(std::none_of(marks_.begin(),marks_.end(),[&](Vec3 a){return length(a-*target_)<100;}))marks_.push_back(*target_);}
      if(alt&&equip_<=0&&!marks_.empty()){
        bool post=postDeathRuse();for(auto at:marks_){int id=nextId_++;smokes_.push_back({id,at,0,false,post});events.push_back({phaseEvent(post,"E.incoming","E.deadIncoming"),id,at});if(!endless){--e_;if(recharge_<=0)recharge_=40;}}
        events.push_back({post?"E.deadCast":"E.cast"});after(AbilityE,.7f);
      }
    }
 }
 for(auto& f:flights_){
    f.age+=dt;
    if(f.land<0){f.prev=f.pos;f.vel.z-=980*.45f*dt;auto to=f.pos+f.vel*dt;auto hit=w.raycast(f.pos,to,true);
       if(hit.found){f.pos=f.pos+(to-f.pos)*hit.t+hit.n*3;if(hit.n.z>.55f){f.land=0;events.push_back({"Q.land",f.id,f.pos});}
          else{f.vel=(f.vel-hit.n*(2*dot(f.vel,hit.n)))*.6f;events.push_back({"Q.bounce",f.id,f.pos});}}
       else f.pos=to;
    }else{float old=f.land;f.land+=dt;if(old<kMeddleWindup&&f.land>=kMeddleWindup){
       events.push_back({"Q.burst",f.id,f.pos});Vec3 at=f.pos+Vec3{0,0,10};PracticePulse a{PracticePulse::Meddle,at,{},400,90,kMeddleLife,"Clove:Q"};pulses.push_back(a);
       if(length(p.pos+Vec3{0,0,90}-at)<=400&&!w.raycast(at,p.pos+Vec3{0,0,90},true).found&&!returnImmune())selfMeddle_=kMeddleLife;
    }}
 }
 std::erase_if(flights_,[](const Flight& f){return f.age>8||f.land>=1.4f;});
 for(auto& s:smokes_){float old=s.age;s.age+=dt;float life=smokeLife(s.dead);
    if(old<kSmokeIncoming&&s.age>=kSmokeIncoming){s.opened=true;events.push_back({phaseEvent(s.dead,"E.open","E.deadOpen"),s.id,s.pos});}
    if(old<kSmokeIncoming+life-2&&s.age>=kSmokeIncoming+life-2)events.push_back({phaseEvent(s.dead,"E.warn","E.deadWarn"),s.id,s.pos});
    if(old<kSmokeIncoming+life&&s.age>=kSmokeIncoming+life)events.push_back({phaseEvent(s.dead,"E.close","E.deadClose"),s.id,s.pos});
 }
 std::erase_if(smokes_,[](const Smoke& s){return s.age>=kSmokeIncoming+smokeLife(s.dead)+.3f;});wasFire_=in.fire;wasAlt_=in.burst;show();
}
void Clove::show(){
 slots[AbilityC]={c_,1,c_>0&&!corpses_.empty()&&!postDeathRuse(),false};slots[AbilityQ]={q_,1,q_>0&&!postDeathRuse(),selected_==AbilityQ};
 slots[AbilityE]={availableSmokes(),postDeathRuse()?1:2,availableSmokes()>0,selected_==AbilityE};slots[AbilityX]={ultimate.now>=ultimate.most?1:0,1,ultimate.now>=ultimate.most||ultimate.active,revive_>0||ghost_>0||embody_>0};
 timer=waiting_>0?Timer{waiting_,kDeathWindow}:revive_>0?Timer{revive_,kRevive}:ghost_>0?Timer{ghost_,kGhost}:embody_>0?Timer{embody_,kEmbody}:fight_>0?Timer{fight_,kFight}:speed_>0?Timer{speed_,kHaste}:sustain_>0?Timer{sustain_,kOverheal}:Timer{};
 thrown.clear();clouds.clear();for(const auto& f:flights_){Thrown t{f.id,f.pos,f.prev,f.vel,f.age};t.slot=AbilityQ;thrown.push_back(t);}
 for(const auto& s:smokes_)if(s.opened&&s.age<kSmokeIncoming+smokeLife(s.dead)){SmokeCloud c{s.id,s.pos+Vec3{0,0,25},s.age-kSmokeIncoming,400,smokeLife(s.dead)};c.rise=.5f;c.fall=.5f;clouds.push_back(c);}
}