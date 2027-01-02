#include "game/abilities/brimstone.h"
#include <algorithm>
#include <cmath>
#include <utility>
namespace{
float len(Vec3 d){return std::sqrt(dot(d,d));}
float xy(Vec3 d){return std::hypot(d.x,d.y);}
Vec3 unit(Vec3 d){return d*(1.f/std::max(.001f,len(d)));}
constexpr float kStrikeWind=2.f,kStrikeLive=3.25f,kStrikeFade=.8f,kStrikeRadius=900.f;
constexpr float fireLife=7.f,smokeRadius=472.f,smokeLife=20.f,stimLife=12.f,stimRadius=600.f;
}
const char* Brimstone::label(size_t k)const{static const char* names[]={"STIM BEACON","INCENDIARY","SKY SMOKE","ORBITAL STRIKE"};return k<4?names[k]:"";}
void Brimstone::refill(){selected_=castSlot_=-1;c_=q_=1;e_=3;equip_=cast_=buff_=selfDamage_=0;wasFire_=wasAlt_=hadBuff_=false;ultimate={8,8,false};target_.reset();marks_.clear();flying_.clear();beacons_.clear();fires_.clear();incoming_.clear();strikes_.clear();clouds.clear();thrown.clear();events.clear();pulses.clear();show();}
void Brimstone::drop(){refill();events.push_back({"reset"});}
void Brimstone::killed(bool){if(!ultimate.active)ultimate.now=std::min(ultimate.most,ultimate.now+1);show();}
std::vector<Brimstone::OrbitalVolume> Brimstone::orbitalVolumes()const{
    std::vector<OrbitalVolume> out;
    for(const auto& s:strikes_)if(s.opened&&!s.closed){
        const float a=s.age-kStrikeWind;
        const float t=std::clamp((a-kStrikeLive)/kStrikeFade,0.f,1.f);
        const float scale=1.f-t*t*(3.f-2.f*t);
        if(scale>0)out.push_back({s.pos,kStrikeRadius*scale,a,scale});
    }return out;
}
float Brimstone::takeSelfDamage(){return std::exchange(selfDamage_,0.f);}
void Brimstone::push(Command& c,const Player&,const World&,float)const{if(buff_>0)c.top*=1.1f;}
void Brimstone::cancel(){if(selected_>=0){static const char* n[]={"C.cancel","Q.cancel","E.cancel","X.cancel"};events.push_back({n[selected_]});}selected_=-1;equip_=0;target_.reset();marks_.clear();}
void Brimstone::after(int k,float t){selected_=-1;castSlot_=k;cast_=t;marks_.clear();target_.reset();}
void Brimstone::select(int k){
    if(k==AbilityC||cast_>0||k==selected_||(k==AbilityQ&&q_<=0)||(k==AbilityE&&e_<=0)||(k==AbilityX&&(ultimate.now<ultimate.most||ultimate.active)))return;
    cancel();selected_=k;equip_=k==AbilityQ?1.1f:k==AbilityE?.8f:.74f;
    static const char* n[]={"","Q.equip","E.equip","X.equip"};events.push_back({n[k]});
}
std::optional<Vec3> Brimstone::utilityTarget()const{for(const auto& b:beacons_)if(b.hp>0)return b.pos+Vec3{0,0,25};return {};}
int Brimstone::utilityId()const{for(const auto& b:beacons_)if(b.hp>0)return b.id;return -1;}
void Brimstone::hurtUtility(int id,float damage){if(damage<=0)return;for(auto& b:beacons_)if(b.id==id&&b.hp>0){b.hp-=damage;if(b.hp<=0)events.push_back({"C.close",b.id,b.pos});}std::erase_if(beacons_,[](const Beacon& b){return b.hp<=0;});show();}
void Brimstone::openFire(Vec3 at,const World& w){
    const int id=nextId_++;Fire f{id,at};f.cells.push_back({nextId_++,at,0,false});
    // The original Patch_Global_Spreading asset uses 200-uu cells, 700-uu clamp and 200-uu/s spreading.
    const Vec3 dirs[]={{200,0,0},{-200,0,0},{0,200,0},{0,-200,0}};
    for(size_t i=0;i<f.cells.size()&&f.cells.size()<40;i++){
        for(Vec3 d:dirs){const Vec3 raw=f.cells[i].pos+d;if(xy(raw-at)>700)continue;
            auto floor=w.raycast(raw+Vec3{0,0,80},raw-Vec3{0,0,120},true);if(!floor.found||floor.n.z<.5f)continue;
            Vec3 cell=raw+Vec3{0,0,80-200*floor.t};
            if(std::fabs(cell.z-f.cells[i].pos.z)>55||w.raycast(f.cells[i].pos+Vec3{0,0,35},cell+Vec3{0,0,35}).found)continue;
            if(std::any_of(f.cells.begin(),f.cells.end(),[&](const Cell& c){return xy(c.pos-cell)<15;}))continue;
            f.cells.push_back({nextId_++,cell,.2f+xy(cell-at)/200.f,false});if(f.cells.size()>=40)break;
        }
    }
    fires_.push_back(std::move(f));events.push_back({"Q.open",id,at});
}
void Brimstone::step(const AbilityInput& in,const Player& p,const World& w,float dt){
    cast_=std::max(0.f,cast_-dt);equip_=std::max(0.f,equip_-dt);
    if(in.leaves)cancel();
    const bool left=in.fire&&!wasFire_,right=in.burst&&!wasAlt_;
    if(cast_<=0){
        for(int k=0;k<kAbilities;k++)if(in.clicked[k]){
            if(k==AbilityC&&c_>0){cancel();auto d=unit(in.look);const Vec3 at=in.eye+d*30.f;Vec3 v=d*1250.f;v.z+=135.f;int id=nextId_++;
                flying_.push_back({id,AbilityC,at,at,v});events.push_back({"C.cast"});events.push_back({"C.fly",id,at});if(!endless)--c_;after(AbilityC,.7f);break;
            }else select(k);
        }
        if(mapTargeting()){
            target_.reset();if(in.mapTarget&&xy(*in.mapTarget-p.pos)<=mapRange())target_=in.mapTarget;
            if(equip_<=0&&selected_==AbilityE){
                if(left&&target_){
                    const auto i=std::find_if(marks_.begin(),marks_.end(),[&](Vec3 m){return xy(m-*target_)<smokeRadius*.65f;});
                    if(i!=marks_.end()){marks_.erase(i);events.push_back({"E.unmark"});}
                    else if(int(marks_.size())<e_){marks_.push_back(*target_);events.push_back({"E.mark"});}
                }
                if(right&&!marks_.empty()){
                    for(Vec3 m:marks_){int id=nextId_++;incoming_.push_back({id,m,1.f});events.push_back({"E.incoming",id,m});}
                    if(!endless)e_-=int(marks_.size());events.push_back({"E.fire"});after(AbilityE,.7f);
                }
            }else if(equip_<=0&&selected_==AbilityX&&left&&target_){
                int id=nextId_++;strikes_.push_back({id,*target_});events.push_back({"X.fire"});events.push_back({"X.warn",id,*target_});
                if(!endless)ultimate.now=0;ultimate.active=true;after(AbilityX,1.f);
            }else if(selected_==AbilityX&&right)cancel();
        }else if(selected_==AbilityQ&&equip_<=0&&left){
            auto d=unit(in.look);const Vec3 at=in.eye+d*65.f;int id=nextId_++;
            flying_.push_back({id,AbilityQ,at,at,d*2900.f});events.push_back({"Q.fire"});events.push_back({"Q.fly",id,at});if(!endless)--q_;after(AbilityQ,.7f);
        }
    }
    for(auto& f:flying_){
        f.before=f.pos;f.age+=dt;f.vel.z-=980.f*(f.slot==AbilityQ?.45f:1.f)*dt;auto next=f.pos+f.vel*dt;auto hit=w.raycast(f.pos,next,true);
        if(hit.found){f.pos=f.pos+(next-f.pos)*hit.t+hit.n*4.f;
            if(hit.n.z>.45f){
                if(f.slot==AbilityC){beacons_.push_back({f.id,f.pos});events.push_back({"C.land",f.id,f.pos});f.age=99;}
                // Q Incendiary must keep bouncing until the authored 200 uu/s stop threshold; never explode just on first floor collision.
            }
            if(f.age<99){
                if(f.slot==AbilityQ){
                    events.push_back({"Q.bounce",f.id,f.pos});const float normal=dot(f.vel,hit.n);
                    // Authored GrenadeBounce: Bounciness 0.35, Friction 0.65, stop threshold 200.
                    f.vel=(f.vel-hit.n*normal)*.35f-hit.n*normal*.35f;
                    if(len(f.vel)<200.f&&hit.n.z>.35f){events.push_back({"Q.impact",f.id,f.pos});openFire(f.pos,w);f.age=99;}
                }else f.vel=(f.vel-hit.n*(2*dot(f.vel,hit.n)))*.65f;
            }
        }else f.pos=next;
        if(f.age>8&&f.age<99){events.push_back({f.slot==AbilityQ?"Q.impact":"C.land",f.id,f.pos});f.age=99;}
    }
    std::erase_if(flying_,[](const Flight& f){return f.age>=99;});
    bool insideStim=false;
    for(auto& b:beacons_){b.age+=dt;if(!b.opened&&b.age>=.2f){b.opened=true;events.push_back({"C.open",b.id,b.pos});}if(b.age>=stimLife+.2f){b.hp=0;events.push_back({"C.close",b.id,b.pos});}
        else if(b.opened&&len(p.pos-b.pos)<stimRadius)insideStim=true;}
    std::erase_if(beacons_,[](const Beacon& b){return b.hp<=0;});
    buff_=insideStim?4.f:std::max(0.f,buff_-dt);
    if((buff_>0)!=hadBuff_){events.push_back({buff_>0?"C.buff":"C.unbuff"});hadBuff_=buff_>0;}
    for(auto& s:incoming_){s.left-=dt;if(s.left<=0){SmokeCloud cloud{s.id,s.pos,0,smokeRadius,smokeLife};cloud.rise=.75f;cloud.fall=.5f;clouds.push_back(cloud);events.push_back({"E.open",s.id,s.pos});}}
    std::erase_if(incoming_,[](const Incoming& s){return s.left<=0;});
    for(auto& s:clouds){float before=s.age;s.age+=dt;if(before<smokeLife&&s.age>=smokeLife)events.push_back({"E.close",s.id,s.center});}
    std::erase_if(clouds,[](const SmokeCloud& s){return s.gone();});
    for(auto& f:fires_){
        f.age+=dt;f.tick+=dt;
        for(auto& c:f.cells)if(!c.fx&&f.age>=c.starts){c.fx=true;events.push_back({"Q.cell",c.id,c.pos});}
        if(f.tick>=.016667f){
            const int count=int(f.tick/.016667f);f.tick-=count*.016667f;PracticePulse pulse{PracticePulse::Fire,f.pos,{},142.f,float(count),0,"Brimstone:Q"};pulse.effectRadius=180;
            for(const auto& c:f.cells)if(c.fx)pulse.coverage.push_back(c.pos);
            if(!pulse.coverage.empty()){if(std::any_of(pulse.coverage.begin(),pulse.coverage.end(),[&](Vec3 c){return xy(p.pos-c)<=142&&std::fabs(p.pos.z-c.z)<120;}))selfDamage_+=count;pulses.push_back(std::move(pulse));}
        }
        if(f.age>=fireLife){for(auto& c:f.cells)if(c.fx)events.push_back({"Q.cellEnd",c.id,c.pos});events.push_back({"Q.close",f.id,f.pos});}
    }
    std::erase_if(fires_,[](const Fire& f){return f.age>=fireLife;});
    for(auto& s:strikes_){s.age+=dt;
        if(!s.opened&&s.age>=kStrikeWind){s.opened=true;events.push_back({"X.open",s.id,s.pos});}
        if(s.opened&&!s.closed){
            s.tick+=dt;
            while(s.tick>=.16f){
                s.tick-=.16f;const float a=s.age-kStrikeWind-s.tick;
                const float t=std::clamp((a-kStrikeLive)/kStrikeFade,0.f,1.f);
                const float radius=kStrikeRadius*(1-t*t*(3.f-2.f*t));
                if(radius<=0)continue;
                PracticePulse pulse{PracticePulse::Fire,s.pos,{},radius,20.f,0,"Brimstone:X"};pulse.effectRadius=4000;pulses.push_back(pulse);
                if(xy(p.pos-s.pos)<=radius&&std::fabs(p.pos.z-s.pos.z)<4000)selfDamage_+=20;
            }
            if(s.age>=kStrikeWind+kStrikeLive&&!s.fading){events.push_back({"X.close",s.id,s.pos});s.fading=true;}
            if(s.age>=kStrikeWind+kStrikeLive+kStrikeFade){s.closed=true;ultimate.active=false;}
        }
    }
    std::erase_if(strikes_,[](const Strike& s){return s.age>=9.25f;});
    wasFire_=in.fire;wasAlt_=in.burst;show();
}
void Brimstone::show(){
    slots[AbilityC]={c_,1,c_>0,cast_>0&&castSlot_==AbilityC};slots[AbilityQ]={q_,1,q_>0,selected_==AbilityQ};slots[AbilityE]={e_,3,e_>0,selected_==AbilityE};slots[AbilityX]={ultimate.now>=ultimate.most?1:0,1,ultimate.now>=ultimate.most||ultimate.active,selected_==AbilityX||ultimate.active};timer=buff_>0?Timer{buff_,4.f}:Timer{};
    thrown.clear();groundPatches.clear();walls.clear();
    // Sight-only polygon follows the native 850 cm inner capsule as it fades, does not block bullets.
    for(const auto& v:orbitalVolumes()){const float radius=v.radius*(850.f/900.f);for(int i=0;i<32;++i){
        const float a=float(i)*6.2831853f/32.f,b=float(i+1)*6.2831853f/32.f;
        Vec3 p=v.pos+Vec3{std::cos(a)*radius,std::sin(a)*radius,-4000},q=v.pos+Vec3{std::cos(b)*radius,std::sin(b)*radius,-4000};
        walls.push_back({p,q,8000});
    }}
    for(const auto& f:fires_)for(const auto& c:f.cells)if(c.fx)groundPatches.push_back({c.pos,std::clamp((fireLife-f.age)*2.f,0.f,1.f)});
    for(const auto& f:flying_){Thrown t{f.id,f.pos,f.before,f.vel,f.age};t.slot=f.slot;thrown.push_back(t);}
    for(const auto& b:beacons_){Thrown t{b.id,b.pos,b.pos,{1,0,0},b.age};t.slot=AbilityC;t.worldAnim="world.idle";thrown.push_back(t);}
}


