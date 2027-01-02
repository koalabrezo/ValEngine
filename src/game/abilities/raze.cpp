#include "game/abilities/raze.h"
#include <algorithm>
#include <cmath>
#include <utility>
namespace{
float len(Vec3 v){return std::sqrt(dot(v,v));}Vec3 unit(Vec3 v){const float l=len(v);return l>.001f?v*(1/l):Vec3{1,0,0};}
constexpr float kPi=3.14159265f;
constexpr float kBoomEquip=1.1f,kPaintEquip=.8f,kShowEquip=1.4f;
}
const char* Raze::label(size_t k)const{static const char* n[]={"BOOM BOT","BLAST PACK","PAINT SHELLS","SHOWSTOPPER"};return k<4?n[k]:"";}
std::string Raze::hint()const{return {};}
void Raze::refill(){c_=1;q_=2;e_=1;kills_=0;ultimate={8,8,false};recharge={0,2};equip_=ultTime_=castLeft_=0;castSlot_=selected_=-1;wasFire_=wasBurst_=false;pendingBot_.reset();active_.clear();markers.clear();thrown.clear();pulses.clear();events.clear();boost_={};updateHud();}
void Raze::drop(){for(auto& i:active_)expire(i);selected_=castSlot_=-1;castLeft_=0;pendingBot_.reset();ultimate.active=false;active_.clear();markers.clear();thrown.clear();boost_={};updateHud();}
void Raze::push(Command& c,const Player&,const World&,float dt)const{c.force=c.force+boost_*(1/std::max(.001f,dt));}
void Raze::event(const char* name,const Item& i){events.push_back({name,i.id,i.pos});}
void Raze::expire(Item& i){if(i.type==Bot)event("C.expire",i);else if(i.type==Show)event("X.expire",i);else if(i.type==Pack)event("Q.destroy",i);else event(i.type==Shell?"E.expire":"E.clusterexpire",i);i.age=99;}
const Raze::Item* Raze::device()const{for(const auto& i:active_)if(i.type==Bot&&i.age<99&&i.hp>0)return &i;for(const auto& i:active_)if(i.type==Pack&&i.age<99&&i.hp>0)return &i;return nullptr;}
std::optional<Vec3> Raze::utilityTarget()const{if(const auto* i=device())return i->pos;return {};}
int Raze::utilityId()const{if(const auto* i=device())return i->id;return -1;}
float Raze::utilityRadius()const{if(const auto* i=device())return i->type==Bot?32.f:20.f;return 0;}
void Raze::hurtUtility(int id,float damage){if(damage<=0)return;for(auto& i:active_)if(i.id==id&&i.hp>0&&i.age<99){i.hp-=damage;if(i.hp<=0){event(i.type==Bot?"C.destroy":"Q.destroy",i);i.age=99;}break;}
    std::erase_if(active_,[](const auto& i){return i.age>=99;});updateHud();}
void Raze::beginCast(int slot,float left){castSlot_=slot;castLeft_=left;}
void Raze::launch(Type t,const AbilityInput& in,bool underhand){
    Vec3 d=unit(in.look);
    if(t==Bot)d=unit({d.x,d.y,0});
    Vec3 pos=in.eye+d*(t==Pack?40.f:25.f);
    if(t==Bot)pos.z-=145;
    // The presentation and initial speeds are from the original local ability actors.
    // The engine has no networked gameplay tuning, so unsupported overrides remain explicit.
    Vec3 v=d*(t==Show?250.f:t==Bot?630.f:t==Pack?1650.f:underhand?900.f:1800.f);
    if(t==Shell||t==Pack)v.z+=underhand?130.f:160.f;
    Item i{t,pos,v};i.id=nextId_++;i.before=pos;i.dir=d;i.hp=t==Bot?60.f:t==Pack?20.f:0;
    active_.push_back(i);
    event(t==Bot?"C.spawn":t==Pack?"Q.fly":t==Show?"X.fly":"E.fly",i);
}
void Raze::boom(Item& i,const Player& p){
    float radius=0,damage=0,inner=0,minDamage=1;PracticePulse::Kind kind=PracticePulse::Area;
    switch(i.type){
        case Bot:radius=330;damage=80;inner=200;minDamage=30;kind=PracticePulse::Seek;event("C.blast",i);break;
        case Pack:{radius=250;damage=i.armed?50:5;inner=100;kind=PracticePulse::Shock;event(i.armed?"Q.blast":"Q.smallblast",i);
            const Vec3 delta=p.pos+Vec3{0,0,85}-i.pos;const float distance=len(delta);
            if(distance<350.f){Vec3 d=unit(delta);d.z=std::max(.55f,d.z);boost_=boost_+unit(d)*(920.f*(1-distance/520.f));}break;}
        case Shell:radius=550;damage=55;inner=250;event("E.blast",i);break;
        case Cluster:radius=525;damage=55;inner=250;event("E.clusterblast",i);break;
        case Show:radius=700;damage=150;inner=450;minDamage=30;event("X.blast",i);break;
    }
    const char* name=i.type==Bot?"Raze:C":i.type==Pack?"Raze:Q":i.type==Show?"Raze:X":"Raze:E";
    PracticePulse pulse{kind,i.pos,{},radius,damage,0,name};pulse.damageInner=inner;pulse.minimumDamage=minDamage;pulses.push_back(pulse);
    i.age=99;
}
void Raze::select(int k,const AbilityInput& in,const Player& p,const World& w){
    if(k==AbilityQ){
        auto it=std::find_if(active_.begin(),active_.end(),[](const auto& i){return i.type==Pack&&i.age<99;});
        if(it!=active_.end()&&it->age>=.15f){
            const auto old=boost_;boom(*it,p);
            if(w.raycast(it->pos,p.pos+Vec3{0,0,85}).found)boost_=old;
            return;
        }
        if(it!=active_.end())return;
        if(q_>0){selected_=-1;ultimate.active=false;beginCast(AbilityQ,.15f);events.push_back({"Q.throw"});launch(Pack,in);if(!endless)--q_;}return;
    }
    if(castLeft_>0||(k==AbilityC&&c_<=0)||(k==AbilityE&&e_<=0)||(k==AbilityX&&ultimate.now<ultimate.most&&!ultimate.active))return;
    if(selected_==k)return;
    selected_=k;equip_=k==AbilityC?kBoomEquip:k==AbilityE?kPaintEquip:kShowEquip;ultimate.active=k==AbilityX;
    events.push_back({k==AbilityC?"C.equip":k==AbilityE?"E.equip":"X.equip"});
    if(k==AbilityX&&ultTime_<=0){ultimate.now=endless?ultimate.most:0;ultTime_=10.f;}
}
void Raze::step(const AbilityInput& in,const Player& p,const World& w,float dt){
    boost_={};equip_=std::max(0.f,equip_-dt);castLeft_=std::max(0.f,castLeft_-dt);
    if(pendingBot_&&castLeft_<=0){launch(Bot,*pendingBot_);pendingBot_.reset();}
    if(ultTime_>0&&(ultTime_-=dt)<=0){if(selected_==AbilityX)selected_=-1;ultimate.active=false;}
    if(in.leaves){selected_=-1;ultimate.active=false;}
    for(int k=0;k<kAbilities;k++)if(in.clicked[k])select(k,in,p,w);
    if(equip_<=0&&selected_>=0&&((in.fire&&!wasFire_)||(selected_==AbilityE&&in.burst&&!wasBurst_))){
        if(selected_==AbilityC){events.push_back({"C.deploy"});pendingBot_=in;beginCast(AbilityC,.3f);if(!endless)--c_;}
        if(selected_==AbilityE){const bool underhand=in.burst;events.push_back({underhand?"E.underhand":"E.overhand"});launch(Shell,in,underhand);beginCast(AbilityE,.3f);if(!endless){--e_;kills_=0;}}
        if(selected_==AbilityX){events.push_back({"X.fire"});launch(Show,in);beginCast(AbilityX,.4f);ultTime_=0;}
        selected_=-1;ultimate.active=false;
    }
    std::vector<Item> child;
    for(auto& i:active_){
        if(i.age>=99)continue;
        i.before=i.pos;i.age+=dt;
        if(i.type==Bot){
            auto floor=w.raycast(i.pos+Vec3{0,0,95},i.pos-Vec3{0,0,180},true);
            if(!floor.found){expire(i);continue;}
            i.pos.z+=95-275*floor.t+32;
            float best=850.f;Vec3 goal{};
            for(auto target:targets_){
                auto at=target+Vec3{0,0,90};const float dist=len(at-i.pos);
                if(dist<best&&dot(unit(at-i.pos),i.dir)>.25f&&w.sees(i.pos,at)){best=dist;goal=target;}
            }
            if(best<250){boom(i,p);continue;}
            const bool alert=best<850;if(alert!=i.alert){i.alert=alert;event(alert?"C.alert":"C.seek",i);}
            if(i.alert){auto d=unit({goal.x-i.pos.x,goal.y-i.pos.y,0});i.vel=d*700;}
            Vec3 next=i.pos+i.vel*dt;auto hit=w.raycast(i.pos,next,true);
            if(hit.found)i.vel=i.vel-hit.n*(2*dot(i.vel,hit.n));else i.pos=next;
            i.dir=unit({i.vel.x,i.vel.y,0});
            if(i.age>5.0f)expire(i);
            continue;
        }
        if(!i.stuck){
            if(i.type!=Show)i.vel.z-=(i.type==Pack?686.f:980.f)*dt;
            else i.vel=i.dir*std::min(3200.f,250.f+i.age*4500.f); // dynamic tuning not present in local actor
            const auto next=i.pos+i.vel*dt;const auto hit=w.raycast(i.pos,next,true);
            if(hit.found){
                i.pos=i.pos+(next-i.pos)*hit.t+hit.n*6.f;
                if(i.type==Pack){i.stuck=true;i.dir=hit.n;i.vel={};}
                else if(i.type==Show){boom(i,p);continue;}
                else{event(i.type==Shell?"E.bounce":"E.clusterbounce",i);i.vel=(i.vel-hit.n*(2*dot(i.vel,hit.n)))*.42f;if(len(i.vel)<100)i.stuck=true;}
            }else i.pos=next;
            if(!i.stuck)i.dir=unit(i.vel);
        }
        if(i.type==Show){for(auto b:targets_)if(len(b+Vec3{0,0,100}-i.pos)<100){boom(i,p);break;}if(i.age>10&&i.age<99)boom(i,p);}
        if(i.type==Pack&&!i.armed&&i.age-dt<.74f&&i.age>=.74f)event("Q.wind",i);
        if(i.type==Pack&&!i.armed&&i.age>=1.5f){i.armed=true;event("Q.armed",i);}
        if(i.type==Pack&&i.age>3.8f&&i.age<99){const auto old=boost_;boom(i,p);if(w.raycast(i.pos,p.pos+Vec3{0,0,85}).found)boost_=old;}
        if(i.type==Shell&&i.age>2.f&&i.age<99){
            boom(i,p);
            for(int k=0;k<4;k++){float a=float(k)*kPi*.5f+.4f;Item c{Cluster,i.pos+Vec3{0,0,14},{std::cos(a)*500,std::sin(a)*500,748}};c.id=nextId_++;c.before=c.pos;c.dir=unit(c.vel);child.push_back(c);event("E.cluster",c);}
        }
        if(i.type==Cluster&&i.age>1.3f&&i.age<99)boom(i,p);
    }
    std::erase_if(active_,[](const auto& i){return i.age>=99;});active_.insert(active_.end(),child.begin(),child.end());
    wasFire_=in.fire;wasBurst_=in.burst;updateHud();
}
void Raze::killed(bool){if(!ultimate.active)ultimate.now=std::min(ultimate.most,ultimate.now+1);if(!e_&&++kills_>=2){e_=1;kills_=0;}updateHud();}
void Raze::updateHud(){
    slots[AbilityC]={c_,1,c_>0,selected_==AbilityC};slots[AbilityQ]={q_,2,q_>0||std::any_of(active_.begin(),active_.end(),[](const auto&i){return i.type==Pack;}),false};
    slots[AbilityE]={e_,1,e_>0,selected_==AbilityE};slots[AbilityX]={ultimate.now>=ultimate.most?1:0,1,ultimate.now>=ultimate.most||selected_==AbilityX,selected_==AbilityX};
    recharge={kills_,2};timer=selected_==AbilityX?Timer{ultTime_,10.f}:Timer{};
    thrown.clear();markers.clear();
    for(const auto& i:active_){const int slot=i.type==Bot?AbilityC:i.type==Pack?AbilityQ:i.type==Show?AbilityX:AbilityE;
        Thrown t{i.id,i.pos,i.before,i.dir,i.age,0,0,slot};
        if(i.type==Bot){t.worldScale=2.5f;t.worldOffset=-25;t.worldAnim=i.alert?"world.alert":"world.idle";}
        else if(i.type==Shell)t.worldScale=1.25f;
        thrown.push_back(std::move(t));
    }
}
