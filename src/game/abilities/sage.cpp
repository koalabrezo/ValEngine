#include "game/abilities/sage.h"
#include <algorithm>
#include <cmath>
#include <utility>
namespace{
float len(Vec3 p){return std::sqrt(dot(p,p));}
Vec3 normalized(Vec3 p){return p*(1.f/std::max(.001f,len(p)));}
Vec3 horizontal(Vec3 p){return normalized({p.x,p.y,0});}
constexpr float segmentLength=260.f,wallHeight=270.f,wallWidth=80.f,wallLife=40.f;
}
const char* Sage::label(size_t k)const{static const char* names[]={"BARRIER ORB","SLOW ORB","HEALING ORB","RESURRECTION"};return k<4?names[k]:"";}
void Sage::refill(){selected_=castSlot_=-1;wallCharge_=1;slowCharge_=2;healAlly_=rezAlly_=-1;equip_=cast_=healCooldown_=healLeft_=healTick_=healPause_=heal_=rezLeft_=0;wasFire_=wasAlt_=rotated_=false;ultimate={8,8,false};segments_.clear();flying_.clear();zones_.clear();events.clear();allyActions.clear();show();}
void Sage::drop(){refill();events.push_back({"reset"});}
void Sage::killed(bool){if(!ultimate.active)ultimate.now=std::min(ultimate.most,ultimate.now+1);show();}
float Sage::takeHealing(){return std::exchange(heal_,0.f);}
void Sage::cancel(){if(selected_>=0){static const char* names[]={"C.cancel","Q.cancel","E.cancel","X.cancel"};events.push_back({names[selected_]});}selected_=-1;equip_=0;}
void Sage::after(int slot,float t){selected_=-1;castSlot_=slot;cast_=t;}
std::optional<Vec3> Sage::wallTarget(const AbilityInput& in,const Player& p,const World& w)const{
    Vec3 initial=in.eye+normalized(in.look)*600.f;
    auto hit=w.raycast(in.eye,initial,true);
    if(hit.found)initial=in.eye+(initial-in.eye)*hit.t+hit.n*15.f;
    auto floor=w.raycast(initial+Vec3{0,0,30},initial-Vec3{0,0,650},true);
    if(!floor.found||floor.n.z<.5f)return {};
    Vec3 point=initial+Vec3{0,0,30-680*floor.t};
    if(len(point-p.pos)>650.f)return {};return point;
}
const PracticeAlly* Sage::target(const AbilityInput& in,const World& w,bool corpse)const{
    const PracticeAlly* chosen=nullptr;float best=.94f;
    for(const auto& a:allies_)if(a.alive!=corpse){const Vec3 at=a.pos+Vec3{0,0,corpse?25.f:120.f};Vec3 d=at-in.eye;
        float dist=len(d),dotLook=dot(normalized(d),normalized(in.look));
        if(dotLook>best&&dist<(corpse?700.f:3500.f)&&w.sees(in.eye,at)&&(corpse||a.health<100)){chosen=&a;best=dotLook;}}
    return chosen;
}
void Sage::hurtUtility(int id,float damage){if(damage<=0)return;for(auto& wall:segments_)if(wall.id==id&&wall.hp>0){wall.hp-=damage;if(wall.hp<=0)events.push_back({"C.destroy",wall.id,wall.pos});}
    std::erase_if(segments_,[](const Segment& s){return s.hp<=0;});show();}
void Sage::openSlow(Vec3 at,const World& w){
    const int id=nextId_++;Zone zone{id,at};zone.cells.push_back(at);
    const Vec3 dirs[]={{200,0,0},{-200,0,0},{0,200,0},{0,-200,0}};
    for(size_t i=0;i<zone.cells.size()&&zone.cells.size()<15;i++){
        for(Vec3 d:dirs){Vec3 raw=zone.cells[i]+d;if(len(raw-at)>900.f)continue;
            auto floor=w.raycast(raw+Vec3{0,0,80},raw-Vec3{0,0,120},true);if(!floor.found||floor.n.z<.5f)continue;
            Vec3 p=raw+Vec3{0,0,80-200*floor.t};if(std::fabs(p.z-zone.cells[i].z)>50||!w.sees(zone.cells[i]+Vec3{0,0,35},p+Vec3{0,0,35}))continue;
            if(std::any_of(zone.cells.begin(),zone.cells.end(),[&](Vec3 a){return std::hypot(a.x-p.x,a.y-p.y)<20;}))continue;
            zone.cells.push_back(p);if(zone.cells.size()>=15)break;
        }
    }
    zones_.push_back(std::move(zone));events.push_back({"Q.open",id,at});
}
void Sage::step(const AbilityInput& in,const Player& p,const World& w,float dt){
    equip_=std::max(0.f,equip_-dt);cast_=std::max(0.f,cast_-dt);healCooldown_=std::max(0.f,healCooldown_-dt);healPause_=std::max(0.f,healPause_-dt);
    if(in.leaves)cancel();
    if(!blocksWeapons()){
        for(int k=0;k<kAbilities;k++)if(in.clicked[k]){
            if(k==selected_)continue;
            if((k==AbilityC&&wallCharge_==0)||(k==AbilityQ&&slowCharge_==0)||(k==AbilityE&&healCooldown_>0)||(k==AbilityX&&ultimate.now<ultimate.most))continue;
            cancel();selected_=k;equip_=k==AbilityC?.7f:k==AbilityX?.8f:.5f;rotated_=false;
            static const char* n[]={"C.equip","Q.equip","E.equip","X.equip"};events.push_back({n[k]});
        }
        bool left=in.fire&&!wasFire_,right=in.burst&&!wasAlt_;
        if(selected_==AbilityC&&equip_<=0){
            if(right)rotated_=!rotated_;
            if(auto point=wallTarget(in,p,w);point&&left){
                Vec3 normal=horizontal(in.look);if(rotated_)normal={-normal.y,normal.x,0};Vec3 axis{-normal.y,normal.x,0};
                std::vector<Segment> ready;
                for(int j=0;j<4;j++){
                    Vec3 raw=*point+axis*((j-1.5f)*segmentLength);
                    auto floor=w.raycast(raw+Vec3{0,0,100},raw-Vec3{0,0,150},true);if(!floor.found||floor.n.z<.5f)continue;
                    Vec3 pos=raw+Vec3{0,0,100-250*floor.t};if(w.deeper(pos+Vec3{0,0,3},40,170).background>15)continue;
                    ready.push_back({nextId_++,pos,normal,axis});
                }
                if(!ready.empty()){events.push_back({"C.cast"});events.push_back({"C.wall",ready.front().id,*point});for(auto seg:ready){segments_.push_back(seg);events.push_back({"C.barrier",seg.id,seg.pos});}if(!endless)--wallCharge_;after(AbilityC,.7f);}
            }
        }else if(selected_==AbilityQ&&equip_<=0&&left){
            Vec3 d=normalized(in.look),at=in.eye+d*25.f;int id=nextId_++;flying_.push_back({id,at,at,d*2900.f});events.push_back({"Q.cast"});events.push_back({"Q.fly",id,at});if(!endless)--slowCharge_;after(AbilityQ,.7f);
        }else if(selected_==AbilityE&&equip_<=0&&(left||right)){
            const auto* ally=left?target(in,w,false):nullptr;
            if((right&&health_<100)||ally){healAlly_=ally?ally->id:-1;healLeft_=5;healTick_=healPause_=0;if(!endless)healCooldown_=45;events.push_back({ally?"E.ally":"E.self"});after(AbilityE,.7f);}
        }else if(selected_==AbilityX&&equip_<=0&&left){
            if(const auto* a=target(in,w,true)){rezAlly_=a->id;rezLeft_=3.f;events.push_back({"X.cast"});events.push_back({"X.rez",nextId_++,a->pos});if(!endless)ultimate.now=0;ultimate.active=true;after(AbilityX,1.f);}
        }
    }
    if(healLeft_>0){float elapsed=std::min(healLeft_,dt);healLeft_-=elapsed;if(healPause_<=0){healTick_+=elapsed;while(healTick_>=.15f){healTick_-=.15f;if(healAlly_<0)heal_+=3.f;else allyActions.push_back({PracticeAllyAction::Heal,healAlly_,3.f});}}if(healLeft_<=0)events.push_back({"E.close"});}
    if(rezLeft_>0){rezLeft_-=dt;if(rezLeft_<=0){allyActions.push_back({PracticeAllyAction::Resurrect,rezAlly_,100});ultimate.active=false;}}
    for(auto& wall:segments_){float old=wall.age;wall.age+=dt;if(old<2&&wall.age>=2)wall.hp+=200;if(wall.age>35)wall.hp-=120.f*dt;if(wall.age>=wallLife||wall.hp<=0){wall.hp=0;events.push_back({"C.destroy",wall.id,wall.pos});}}
    std::erase_if(segments_,[](const Segment& s){return s.hp<=0;});
    for(auto& f:flying_){f.before=f.pos;f.age+=dt;f.vel.z-=980.f*.45f*dt;const auto next=f.pos+f.vel*dt;auto hit=w.raycast(f.pos,next,true);
        if(hit.found){f.pos=f.pos+(next-f.pos)*hit.t+hit.n*4;if(hit.n.z>.5f){events.push_back({"Q.impact",f.id,f.pos});openSlow(f.pos,w);f.age=99;}else f.vel=(f.vel-hit.n*(2*dot(f.vel,hit.n)))*.65f;}
        else f.pos=next;if(f.age>5&&f.age<99){events.push_back({"Q.impact",f.id,f.pos});f.age=99;}
    }
    std::erase_if(flying_,[](const Flight& f){return f.age>=99;});
    for(auto& z:zones_){z.age+=dt;if(z.age>=7.f)events.push_back({"Q.close",z.id,z.pos});}
    std::erase_if(zones_,[](const Zone& z){return z.age>=7.f;});wasFire_=in.fire;wasAlt_=in.burst;show();
}
void Sage::show(){
    slots[AbilityC]={wallCharge_,1,wallCharge_>0,selected_==AbilityC};slots[AbilityQ]={slowCharge_,2,slowCharge_>0,selected_==AbilityQ};slots[AbilityE]={healCooldown_<=0?1:0,1,healCooldown_<=0,selected_==AbilityE};slots[AbilityX]={ultimate.now>=ultimate.most?1:0,1,ultimate.now>=ultimate.most||ultimate.active,selected_==AbilityX||ultimate.active};timer=healLeft_>0?Timer{healLeft_,5}:Timer{};
    solidWalls.clear();slowFields.clear();thrown.clear();groundPatches.clear();
    for(const auto& w:segments_){float height=wallHeight*std::clamp(w.age/.5f,.025f,1.f);solidWalls.push_back({w.id,w.pos,w.along,segmentLength*.5f,wallWidth,height});Thrown t{w.id,w.pos,w.pos,w.normal,w.age};t.slot=AbilityC;t.worldAnim="barrier";t.worldOffset=height-wallHeight;thrown.push_back(t);}
    for(const auto& f:flying_)thrown.push_back({f.id,f.pos,f.before,f.vel,f.age});
    for(const auto& z:zones_)for(const auto& c:z.cells)if(z.age>=.5f+len(c-z.pos)/800.f){slowFields.push_back({c,142.f,90.f,.5f});groundPatches.push_back({c,std::clamp((7.f-z.age),0.f,1.f)});}
}
