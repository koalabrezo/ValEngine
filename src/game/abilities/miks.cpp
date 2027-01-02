#include "miks.h"
#include <algorithm>
#include <cmath>
#include <utility>
namespace{
float len(Vec3 v){return std::sqrt(dot(v,v));}
Vec3 unit(Vec3 v){float n=len(v);return n>.001f?v*(1.f/n):Vec3{1,0,0};}
constexpr float stimDuration=8,smokeRefill=40,smokeLife=16.25f,smokeRadius=410,bassRange=4000;
constexpr float pulseRadius=525,healRadius=550,healPerPulse=20;
const char* equipNames[]={"C.equip","Q.equip","E.equip","X.equip"};
const char* cancelNames[]={"C.cancel","Q.cancel","E.cancel","X.cancel"};
}
const char* Miks::label(size_t k)const{static const char* names[]={"M-PULSE","HARMONIZE","WAVEFORM","BASSQUAKE"};return k<4?names[k]:"";}
std::string Miks::hint()const{return selected_==0?modeHeal_?"HEALING OUTPUT":"CONCUSS OUTPUT":selected_==2?"MARK LOCATIONS / CONFIRM":selected_==1?(aimAlly_?"FIRE: ALLY | ALT FIRE: SELF":"AIM AT ALLY | ALT FIRE: SELF"):"";}
void Miks::hud(){slots[0]={c_,2,c_>0,selected_==0};slots[1]={q_,1,q_>0,selected_==1};slots[2]={e_,2,e_>0,selected_==2};slots[3]={0,1,ultimate.now>=ultimate.most,selected_==3||windup_>0};ultimate.active=windup_>0;timer={};if(buff_>0)timer={buff_,stimDuration};else if(rechargeTimer_>0)timer={smokeRefill-rechargeTimer_,smokeRefill};}
void Miks::drop(){flights_.clear();devices_.clear();incoming_.clear();clouds.clear();thrown.clear();markers.clear();pulses.clear();allyActions.clear();allies_.clear();marks_.clear();target_.reset();aimAlly_.reset();waveVisual_=0;events.push_back({"reset"});selected_=castSlot_=stimAlly_=-1;equip_=cast_=buff_=heal_=windup_=rechargeTimer_=0;hud();}
void Miks::refill(){drop();events.clear();c_=2;q_=1;e_=2;modeHeal_=oldFire_=oldAlt_=false;nextId_=1;ultimate={7,7,false};recharge={};health_=100;hud();}
void Miks::killed(bool){if(ultimate.now<ultimate.most)++ultimate.now;if(buff_>0){buff_=stimDuration;events.push_back({"Q.refresh"});}hud();}
void Miks::observeAllyKill(int id){if(id==stimAlly_&&buff_>0){buff_=stimDuration;events.push_back({"Q.refresh"});}}
void Miks::push(Command& c,const Player&,const World&,float)const{if(buff_>0)c.top*=1.1f;}
float Miks::takeHealing(){return std::exchange(heal_,0.f);}
void Miks::cancel(){if(selected_>=0)events.push_back({cancelNames[selected_]});if(selected_==AbilityX)events.push_back({"X.previewEnd",99051});aimAlly_.reset();marks_.clear();target_.reset();selected_=-1;equip_=0;}
void Miks::recover(int k,float t){selected_=-1;castSlot_=k;cast_=t;equip_=0;target_.reset();marks_.clear();}
void Miks::select(int k){if((k==0&&!c_)||(k==1&&!q_)||(k==2&&!e_)||(k==3&&ultimate.now<ultimate.most))return;cancel();selected_=k;equip_=.4f;if(k==AbilityX)events.push_back({"X.preview",99051});events.push_back({k==0&&modeHeal_?"C.equipHeal":equipNames[k]});}
const PracticeAlly* Miks::allyAim(const AbilityInput& in,const World&w)const{const PracticeAlly* found=nullptr;float best=.9961947f;for(const auto&a:allies_)if(a.alive){Vec3 d=a.pos+Vec3{0,0,125}-in.eye;float score=dot(unit(d),unit(in.look));if(score>best&&len(d)<100000.f&&w.sees(in.eye,a.pos+Vec3{0,0,125})){best=score;found=&a;}}return found;}
std::vector<UtilityTargetInfo> Miks::utilityTargets()const{std::vector<UtilityTargetInfo> out;for(auto& x:devices_)out.push_back({x.id,x.pos+Vec3{0,0,35},35});return out;}
void Miks::hurtUtility(int id,float dmg){for(auto i=devices_.begin();i!=devices_.end();++i)if(i->id==id){i->hp-=dmg;if(i->hp<=0){events.push_back({i->heal?"C.destroyHeal":"C.destroy",id,i->pos});devices_.erase(i);}return;}}
void Miks::step(const AbilityInput& in,const Player& p,const World& w,float dt){
    equip_=std::max(0.f,equip_-dt);cast_=std::max(0.f,cast_-dt);
    if(buff_>0){buff_-=dt;if(buff_<=0){events.push_back({"Q.end"});stimAlly_=-1;}}
    if(rechargeTimer_>0){rechargeTimer_-=dt;if(rechargeTimer_<=0){e_=std::min(2,e_+1);if(e_<2)rechargeTimer_=smokeRefill;}}
    for(auto& f:flights_){f.age+=dt;f.before=f.pos;f.vel.z-=800.f*dt;Vec3 end=f.pos+f.vel*dt;auto hit=w.raycast(f.pos,end,true);
        if(hit.found){f.pos=f.pos+(end-f.pos)*hit.t+hit.n*4;if(hit.n.z>.6f){devices_.push_back({f.id,f.pos,f.heal});events.push_back({f.heal?"C.landHeal":"C.land",f.id,f.pos});f.age=100;}else{f.vel=(f.vel-hit.n*(2*dot(f.vel,hit.n)))*.6f;}}
        else f.pos=end;}
    std::erase_if(flights_,[](const Flight& f){return f.age>8;});
    for(auto& d:devices_){const float active=std::min(dt,std::max(0.f,5.f-d.age));d.age+=dt;if(d.heal&&active>0){float amount=6.67f*active;if(len(p.pos-d.pos)<=healRadius&&w.sees(d.pos+Vec3{0,0,35},p.pos+Vec3{0,0,100}))heal_+=std::min(amount,std::max(0.f,100-health_));for(const auto& a:allies_)if(a.alive&&len(a.pos-d.pos)<=healRadius&&w.sees(d.pos+Vec3{0,0,35},a.pos+Vec3{0,0,100}))allyActions.push_back({PracticeAllyAction::Heal,a.id,std::min(amount,std::max(0.f,100-a.health))});PracticePulse hp{PracticePulse::Area,d.pos,{},healRadius,0,amount,"Miks:Heal"};pulses.push_back(hp);}while(d.sent<3&&d.age>=1.f+d.sent*2.f){++d.sent;events.push_back({d.heal?"C.heal":"C.pulse",d.id,d.pos});
        if(d.heal){
            float amount=healPerPulse;PracticePulse hp{PracticePulse::Area,d.pos,{},healRadius,0,amount,"Miks:Heal"};pulses.push_back(hp);if(len(p.pos-d.pos)<=healRadius&&w.sees(d.pos+Vec3{0,0,35},p.pos+Vec3{0,0,100}))heal_+=std::min(amount,std::max(0.f,100-health_));
            for(const auto&a:allies_)if(a.alive&&len(a.pos-d.pos)<=healRadius&&w.sees(d.pos+Vec3{0,0,35},a.pos+Vec3{0,0,100}))allyActions.push_back({PracticeAllyAction::Heal,a.id,std::min(amount,std::max(0.f,100-a.health))});
        }else{PracticePulse pulse{PracticePulse::Concuss,d.pos,{},pulseRadius,0,2.f,"Miks:C"};pulse.effectRadius=pulseRadius;pulses.push_back(pulse);}
    }if(d.sent==3)events.push_back({d.heal?"C.expireHeal":"C.expire",d.id,d.pos});}
    std::erase_if(devices_,[](const Device& d){return d.sent==3;});
    for(auto& s:incoming_){s.left-=dt;if(s.left<=0){clouds.push_back({s.id,s.pos,0,smokeRadius,smokeLife,.75f,1.f});events.push_back({"E.open",s.id,s.pos});}}
    std::erase_if(incoming_,[](const Smoke& s){return s.left<=0;});
    for(auto& c:clouds){c.age+=dt;if(c.gone())events.push_back({"E.close",c.id,c.center});}std::erase_if(clouds,[](const SmokeCloud& c){return c.gone();});
    if(waveVisual_>0){waveVisual_=std::max(0.f,waveVisual_-dt);if(waveVisual_<=0)events.push_back({"X.waveEnd",99052,ultimateOrigin_});}
    if(windup_>0){windup_-=dt;if(windup_<=0){events.push_back({"X.wave",99052,ultimateOrigin_});events.push_back({"X.warningEnd",99051,ultimateOrigin_});waveVisual_=2.f;PracticePulse pulse{PracticePulse::Area,ultimateOrigin_,ultimateDir_,bassRange,0,8.f,"Miks:X"};pulse.innerRange=-1;pulse.effectRadius=3000;pulses.push_back(pulse);recover(AbilityX,.7f);}}
    bool fire=in.fire&&!oldFire_,alt=in.burst&&!oldAlt_;oldFire_=in.fire;oldAlt_=in.burst;
    if(cast_<=0&&windup_<=0){
        if(in.leaves)cancel();
        for(int k=0;k<4;++k)if(in.clicked[k]&&selected_!=k)select(k);
        if(selected_==2){
            target_.reset();if(in.mapTarget){Vec3 at=*in.mapTarget;auto g=w.raycast(at+Vec3{0,0,30},at-Vec3{0,0,100},true);if(g.found&&g.n.z>.6f&&len(at-p.pos)<=mapRange())target_=at+Vec3{0,0,30-130*g.t+smokeRadius*.55f};}
            if(equip_<=0&&fire&&target_){auto it=std::find_if(marks_.begin(),marks_.end(),[&](Vec3 at){return len(at-*target_)<85;});if(it!=marks_.end())marks_.erase(it);else if(int(marks_.size())<e_){marks_.push_back(*target_);events.push_back({"E.mark"});}}
            if(equip_<=0&&alt&&!marks_.empty()){for(Vec3 m:marks_){int id=nextId_++;incoming_.push_back({id,m,1.f});events.push_back({"E.target",id,m});}if(!endless){e_-=int(marks_.size());if(rechargeTimer_<=0)rechargeTimer_=smokeRefill;}events.push_back({"E.cast"});recover(2,.5f);}
        }else if(selected_==0&&equip_<=0){
            if(alt){modeHeal_=!modeHeal_;events.push_back({modeHeal_?"C.toggleHeal":"C.toggle"});equip_=.2f;}
            if(fire&&!alt){int id=nextId_++;Vec3 d=unit(in.look),at=in.eye+d*20;flights_.push_back({id,at,at,d*2900,modeHeal_});events.push_back({modeHeal_?"C.castHeal":"C.cast",id,at});events.push_back({modeHeal_?"C.flyHeal":"C.fly",id,at});if(!endless)--c_;recover(0,.45f);}
        }else if(selected_==1&&equip_<=0&&(fire||alt)){
            auto ally=alt?nullptr:allyAim(in,w);if(alt||ally){stimAlly_=ally?ally->id:-1;buff_=stimDuration;events.push_back({ally?"Q.ally":"Q.self",ally?ally->id:0,ally?ally->pos:p.pos});if(ally)events.push_back({"Q.allyBuff",ally->id,ally->pos+Vec3{0,0,100}});events.push_back({"Q.buff"});if(!endless)--q_;recover(1,.4f);}
        }else if(selected_==3&&equip_<=0&&fire){ultimateOrigin_=in.eye;ultimateDir_=unit({in.look.x,in.look.y,0});events.push_back({"X.previewEnd",99051});events.push_back({"X.cast"});events.push_back({"X.warning",99051,p.pos});windup_=1.6f;cast_=1.6f;castSlot_=3;selected_=-1;if(!endless)ultimate.now=0;}
    }
    if(windup_>0){ultimateOrigin_=p.pos+Vec3{0,0,3};ultimateDir_=unit({in.look.x,in.look.y,0});}
    aimAlly_.reset();if(selected_==AbilityQ)if(const auto* ally=allyAim(in,w))aimAlly_=ally->pos+Vec3{0,0,180};
    thrown.clear();for(auto& f:flights_){Thrown t;t.id=f.id;t.pos=f.pos;t.before=f.before;t.vel=f.vel;t.age=f.age;t.slot=AbilityC;thrown.push_back(t);}for(auto& d:devices_){Thrown t;t.id=d.id;t.pos=t.before=d.pos;t.vel={1,0,0};t.age=d.age;t.slot=AbilityC;thrown.push_back(t);}
    if(selected_==AbilityX||windup_>0){Thrown t;t.id=99051;t.pos=t.before=p.pos+Vec3{0,0,3};t.vel=unit({in.look.x,in.look.y,0});thrown.push_back(t);}
    if(waveVisual_>0){Thrown t;t.id=99052;t.pos=t.before=ultimateOrigin_;t.vel=ultimateDir_;t.age=2.f-waveVisual_;thrown.push_back(t);}
    if(stimAlly_>=0&&buff_>0)for(const auto& ally:allies_)if(ally.id==stimAlly_&&ally.alive){Thrown t;t.id=stimAlly_;t.pos=t.before=ally.pos+Vec3{0,0,100};t.vel={1,0,0};thrown.push_back(t);}
    hud();
}


