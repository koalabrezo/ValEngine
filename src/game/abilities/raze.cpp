#include "game/abilities/raze.h"
#include <algorithm>
#include <cmath>
#include <utility>
namespace{
float len(Vec3 v){return std::sqrt(dot(v,v));}Vec3 unit(Vec3 v){const float l=len(v);return l>.001f?v*(1/l):Vec3{1,0,0};}
constexpr float kPi=3.14159265f;
}
const char* Raze::label(size_t k)const{static const char* n[]={"BOOM BOT","BLAST PACK","PAINT SHELLS","SHOWSTOPPER"};return k<4?n[k]:"";}
std::string Raze::hint()const{
    if(selected_==AbilityC)return "BOOM BOT | FIRE to deploy";
    if(selected_==AbilityE)return "PAINT SHELLS | FIRE to throw";
    if(selected_==AbilityX)return "SHOWSTOPPER | FIRE to launch";
    if(std::any_of(active_.begin(),active_.end(),[](const auto&i){return i.type==Pack;}))return "BLAST PACK | Q to detonate";
    return {};
}
void Raze::refill(){c_=1;q_=2;e_=1;kills_=0;ultimate={8,8,false};recharge={0,2};equip_=ultTime_=0;selected_=-1;wasFire_=false;active_.clear();markers.clear();sparks_.clear();pulses.clear();events.clear();boost_={};updateHud();}
void Raze::drop(){selected_=-1;ultimate.active=false;active_.clear();markers.clear();sparks_.clear();boost_={};updateHud();}
void Raze::push(Command& c,const Player&,const World&,float dt)const{c.force=c.force+boost_*(1/std::max(.001f,dt));}
void Raze::launch(Type t,const AbilityInput& in){
    Vec3 d=unit(in.look);
    if(t==Bot)d=unit({d.x,d.y,0});
    Vec3 pos=in.eye+d*25;
    if(t==Bot)pos.z-=145;
    Vec3 v=d*(t==Show?3200.f:t==Bot?430.f:t==Pack?1000.f:1250.f);
    if(t==Shell||t==Pack)v.z+=t==Shell?230.f:90.f;
    active_.push_back({t,pos,v});
}
void Raze::boom(Item& i,const Player& p){
    float radius=0,damage=0;PracticePulse::Kind kind=PracticePulse::Area;
    switch(i.type){
        case Bot:radius=330;damage=80;kind=PracticePulse::Seek;break;
        case Pack:{radius=250;damage=50;kind=PracticePulse::Shock;
            const Vec3 delta=p.pos+Vec3{0,0,85}-i.pos;
            const float distance=len(delta);
            if(distance<350.f){Vec3 d=unit(delta);d.z=std::max(.55f,d.z);boost_=boost_+unit(d)*(920.f*(1-distance/520.f));}break;}
        case Shell:radius=475;damage=55;break;
        case Cluster:radius=330;damage=45;break;
        case Show:radius=600;damage=150;break;
    }
    const char* name=i.type==Bot?"Raze:C":i.type==Pack?"Raze:Q":i.type==Show?"Raze:X":"Raze:E";
    pulses.push_back({kind,i.pos,{},radius,damage,0,name});
    sparks_.push_back({PracticeMarker::Blast,i.pos,{},radius,.42f});
    i.age=99;
}
void Raze::select(int k,const AbilityInput& in,const Player& p,const World& w){
    if(k==AbilityQ){
        auto it=std::find_if(active_.begin(),active_.end(),[](const auto& i){return i.type==Pack&&i.age<99;});
        if(it!=active_.end()){
            // Do not push through a solid obstacle.
            const auto old=boost_;
            boom(*it,p);
            if(w.raycast(it->pos,p.pos+Vec3{0,0,85}).found)boost_=old;
            return;
        }
        if(q_>0){launch(Pack,in);if(!endless)--q_;}return;
    }
    if((k==AbilityC&&c_<=0)||(k==AbilityE&&e_<=0)||(k==AbilityX&&ultimate.now<ultimate.most))return;
    selected_=k;equip_=.5f;ultimate.active=k==AbilityX;
    if(k==AbilityX){ultimate.now=endless?ultimate.most:0;ultTime_=10.f;}
}
void Raze::step(const AbilityInput& in,const Player& p,const World& w,float dt){
    boost_={};
    equip_=std::max(0.f,equip_-dt);
    if(selected_==AbilityX&&(ultTime_-=dt)<=0){selected_=-1;ultimate.active=false;}
    if(in.leaves){selected_=-1;ultimate.active=false;}
    for(int k=0;k<kAbilities;k++)if(in.clicked[k])select(k,in,p,w);
    if(equip_<=0&&in.fire&&!wasFire_&&selected_>=0){
        if(selected_==AbilityC){launch(Bot,in);if(!endless)--c_;}
        if(selected_==AbilityE){launch(Shell,in);if(!endless){--e_;kills_=0;}}
        if(selected_==AbilityX)launch(Show,in);
        selected_=-1;ultimate.active=false;
    }
    std::vector<Item> child;
    for(auto& i:active_){
        if(i.age>=99)continue;
        i.age+=dt;
        if(i.type==Bot){
            auto floor=w.raycast(i.pos+Vec3{0,0,95},i.pos-Vec3{0,0,180},true);
            if(!floor.found){i.age=99;continue;}
            i.pos.z+=95-275*floor.t+24;
            float best=850.f;Vec3 goal{};
            for(auto target:targets_){
                auto at=target+Vec3{0,0,90};const float dist=len(at-i.pos);
                if(dist<best&&w.sees(i.pos,at)){best=dist;goal=target;}
            }
            if(best<130){boom(i,p);continue;}
            if(best<850){auto d=unit({goal.x-i.pos.x,goal.y-i.pos.y,0});i.vel=d*700;}
            Vec3 next=i.pos+i.vel*dt;
            auto hit=w.raycast(i.pos,next,true);
            if(hit.found)i.vel=i.vel-hit.n*(2*dot(i.vel,hit.n));else i.pos=next;
            if(i.age>5.0f)i.age=99;
            continue;
        }
        if(!i.stuck){
            if(i.type!=Show)i.vel.z-=850.f*dt;
            const auto next=i.pos+i.vel*dt;
            const auto hit=w.raycast(i.pos,next,true);
            if(hit.found){
                i.pos=i.pos+(next-i.pos)*hit.t+hit.n*6.f;
                if(i.type==Pack){i.stuck=true;i.vel={};}
                else if(i.type==Show){boom(i,p);continue;}
                else{i.vel=(i.vel-hit.n*(2*dot(i.vel,hit.n)))*.42f;if(len(i.vel)<100)i.stuck=true;}
            }else i.pos=next;
        }
        if(i.type==Show){for(auto b:targets_)if(len(b+Vec3{0,0,100}-i.pos)<100){boom(i,p);break;}if(i.age>5&&i.age<99)boom(i,p);}
        if(i.type==Pack&&i.age>3.8f&&i.age<99){const auto old=boost_;boom(i,p);if(w.raycast(i.pos,p.pos+Vec3{0,0,85}).found)boost_=old;}
        if(i.type==Shell&&i.age>1.5f&&i.age<99){
            boom(i,p);
            for(int k=0;k<4;k++){float a=float(k)*kPi*.5f+.4f;child.push_back({Cluster,i.pos+Vec3{0,0,14},{std::cos(a)*360,std::sin(a)*360,350}});}
        }
        if(i.type==Cluster&&i.age>.85f&&i.age<99)boom(i,p);
    }
    std::erase_if(active_,[](const auto& i){return i.age>=99;});
    active_.insert(active_.end(),child.begin(),child.end());
    for(auto& s:sparks_)s.left-=dt;
    std::erase_if(sparks_,[](const auto&s){return s.left<=0;});
    wasFire_=in.fire;updateHud();
}
void Raze::killed(bool){if(!ultimate.active)ultimate.now=std::min(ultimate.most,ultimate.now+1);if(!e_&&++kills_>=2){e_=1;kills_=0;}updateHud();}
void Raze::updateHud(){
    slots[AbilityC]={c_,1,c_>0,selected_==AbilityC};slots[AbilityQ]={q_,2,q_>0||std::any_of(active_.begin(),active_.end(),[](const auto&i){return i.type==Pack;}),false};
    slots[AbilityE]={e_,1,e_>0,selected_==AbilityE};slots[AbilityX]={ultimate.now>=ultimate.most?1:0,1,ultimate.now>=ultimate.most||selected_==AbilityX,selected_==AbilityX};
    recharge={kills_,2};timer=selected_==AbilityX?Timer{ultTime_,10.f}:Timer{};
    markers=sparks_;for(const auto& i:active_)markers.push_back({i.type==Bot||i.type==Pack?PracticeMarker::Device:PracticeMarker::Orb,i.pos,i.pos-i.vel*.035f,0,1});
}
