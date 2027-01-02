#include "game/abilities/omen.h"
#include "game/abilities/map_target.h"
#include <algorithm>
#include <cmath>
#include <utility>
namespace {
constexpr float kSmokeLife=15.f,kSmokeRadius=400.f,kSmokeRecharge=40.f,kSmokeSpeed=6400;
constexpr float kParanoiaSpeed=1600.f,kParanoiaReach=2500.f;
float length(Vec3 v){return std::sqrt(dot(v,v));}
Vec3 unit(Vec3 v){float n=length(v);return n>.001f?v*(1/n):Vec3{1,0,0};}
}
const char* Omen::label(size_t k)const{static const char* names[]={"SHROUDED","PARANOIA","DARK COVER","SHADOWS"};return k<4?names[k]:"";}
const char* Omen::timerLabel()const{return ethereal_?"PRESS AGAIN TO CANCEL":selected_==AbilityX?"FROM THE SHADOWS":"TELEPORTING";}
std::string Omen::hint()const{return {};}
void Omen::refill(){
    c_=2;q_=1;e_=2;cloudId_=0;smokeWait_=0;oldFire_=oldAlt_=false;afterCast_=0;afterSlot_=-1;targetShown_=blockedTargetShown_=ethereal_=false;shadeAge_=shadeTail_=0;
    ultimate={7,7,false};recharge={};clouds.clear();flashes_.clear();markers.clear();pulses.clear();events.clear();flights_.clear();falling_.clear();enemies_.clear();thrown.clear();teleport_.reset();
    cancel(false);updateHud();
}
void Omen::stopTarget(){if(targetShown_){events.push_back({selected_==AbilityC?"C.untarget":"E.untarget",targetId_});targetShown_=blockedTargetShown_=false;}}
Vec3 Omen::targetVisualAt()const{return aim_.value_or(Vec3{})+(selected_==AbilityC?Vec3{0,0,97}:Vec3{});}
void Omen::showTarget(){
    if(aim_&&!targetShown_){targetId_=nextId_++;events.push_back({selected_==AbilityC?"C.target":"E.target",targetId_,targetVisualAt()});targetShown_=true;}
    else if(!aim_)stopTarget();
}
void Omen::cancel(bool emit){
    if(ethereal_)shadeTail_=.7f;
    stopTarget();if(shadeId_>=0){events.push_back({"X.destinationEnd",shadeId_,destination_.value_or(Vec3{})});shadeId_=-1;}if(departId_>=0){events.push_back({"C.destinationEnd",departId_,destination_.value_or(Vec3{})});departId_=-1;} if(emit&&selected_>=0){static const char* names[]={"C.cancel","Q.cancel","E.cancel","X.cancel"};events.push_back({names[selected_]});}
    if(selected_==AbilityE&&shadowMode_)events.push_back({"E.viewExit"});
    selected_=-1;equip_=cast_=0;aim_.reset();destination_.reset();smokeLanding_.reset();ultimate.active=false;ethereal_=false;
}
void Omen::beginAfter(int slot,float time){afterSlot_=slot;afterCast_=time;}
void Omen::drop(){for(auto& c:clouds)events.push_back({"E.close",c.id,c.center});events.push_back({"reset"});cancel(false);shadeAge_=shadeTail_=0;clouds.clear();flights_.clear();falling_.clear();markers.clear();flashes_.clear();teleport_.reset();afterCast_=0;afterSlot_=-1;updateHud();}
void Omen::hurtPlayer(){if(selected_==AbilityX&&cast_>0&&ethereal_)cancel();}
std::optional<Vec3> Omen::remoteEye()const{if(ethereal_&&destination_)return *destination_+Vec3{0,0,175};return {};}
std::optional<Vec3> Omen::utilityTarget()const{if(ethereal_&&destination_)return *destination_+Vec3{0,0,100};return {};}
void Omen::hurtUtility(int id,float damage){if(id==shadeId_&&ethereal_&&damage>0){cancel();beginAfter(AbilityX,.75f);}}
// Native FXC Timeline_0 Falloff Distance; used by a dedicated shade renderer.
float Omen::shadeVisionRadius()const{
    if(!shadeVisual())return 0;
    const float t=shadeAge_;
    if(t<1.5f)return 2000.f*t/1.5f;
    if(t<2.f)return 2000.f+6000.f*(t-1.5f);
    if(t<2.25f)return 5000.f+20000.f*(t-2.f);
    return 10000.f;
}
float Omen::shadeFadeFog()const{if(ethereal_)return 0;const float t=std::clamp((.7f-shadeTail_)/.7f,0.f,1.f);return t*t*(3-2*t);}
float Omen::shadeNormalScene()const{if(ethereal_)return 0;const float t=.7f-shadeTail_;return t<=.5f?0:t>=.7f?1:curvePiece(t,.5f,0,0,.7f,1,4.419878f);}
// EQS_State_ClearSpotForCharacter radius500 at original X arrival and range check.
std::optional<Vec3> Omen::clearShadeSpot(Vec3 anchor,const World& w)const{
    auto clear=[&](Vec3 at){return w.deeper(at+Vec3{0,0,2},42,196).background<=1.f&&
        std::none_of(enemies_.begin(),enemies_.end(),[&](Vec3 b){return std::abs(b.z-at.z)<190.f&&std::hypot(b.x-at.x,b.y-at.y)<85.f;});};
    if(clear(anchor))return anchor;
    for(float radius:{90.f,150.f,230.f,320.f,420.f,500.f})for(int i=0;i<24;++i){
        const float a=6.283185307f*i/24;Vec3 at=anchor+Vec3{radius*std::cos(a),radius*std::sin(a),0};
        const auto floor=w.raycast(at+Vec3{0,0,120},at-Vec3{0,0,120},true);
        if(!floor.found||floor.n.z<.65f)continue;
        const Vec3 feet=at+Vec3{0,0,120-240*floor.t+3};
        if(clear(feet)&&w.sees(anchor+Vec3{0,0,90},feet+Vec3{0,0,90}))return feet;
    }
    return {};
}
std::optional<Vec3> Omen::takeTeleport(){return std::exchange(teleport_,{});}
void Omen::push(Command& c,const Player&,const World&,float)const{if(cast_>0||afterCast_>0&&(afterSlot_==AbilityC||afterSlot_==AbilityX)){c.forward=c.side=0;c.jump=false;}}
void Omen::select(int k){
    if(afterCast_>0||(k==AbilityC&&c_==0)||(k==AbilityQ&&q_==0)||(k==AbilityE&&e_==0)||(k==AbilityX&&ultimate.now<ultimate.most))return;
    cancel();selected_=k;equip_=k==AbilityQ?1.1f:k==AbilityE?.5f:.5f;distance_=800;shadowMode_=true;static const char* names[]={"C.equip","Q.equip","E.equip","X.equip"};events.push_back({names[k]});if(k==AbilityE)events.push_back({"E.viewEnter"});
}
std::optional<Vec3> Omen::target(const AbilityInput& in,const Player& p,const World& w)const{
    if(selected_==AbilityX){if(!in.mapTarget)return {};const Vec3 at=*in.mapTarget;if(std::hypot(at.x-p.pos.x,at.y-p.pos.y)>8500.f)return {};auto ground=w.raycast(at+Vec3{0,0,30},at-Vec3{0,0,60},true);if(!ground.found||ground.n.z<.65f)return {};Vec3 feet=at+Vec3{0,0,33-90*ground.t};return w.deeper(feet,42,196).background<=1?std::optional<Vec3>(feet):std::nullopt;}
    const float reach=1500.f;
    Vec3 raw=in.eye+unit(in.look)*reach;
    auto wall=w.raycast(in.eye,raw,true);
    if(wall.found)raw=in.eye+(raw-in.eye)*wall.t+wall.n*8.f;
    if(wall.found&&wall.n.z<.65f)raw=raw-unit({in.look.x,in.look.y,0})*50.f;
    auto floor=w.raycast(raw+Vec3{0,0,100},raw-Vec3{0,0,750},true);
    if(!floor.found||floor.n.z<.65f)return {};
    Vec3 feet=raw+Vec3{0,0,100-850*floor.t+3};
    if(length(feet-p.pos)>reach+5||length(feet-p.pos)<60||w.deeper(feet,42,196).background>1.f)return {};
    // Initial wall-occluded point was already shortened. Native target indicator remains visible through geometry.
    return feet;
}
void Omen::step(const AbilityInput& in,const Player& p,const World& w,float dt){
    if(ethereal_||shadeTail_>0)shadeAge_+=dt;shadeTail_=std::max(0.f,shadeTail_-dt);
    equip_=std::max(0.f,equip_-dt);afterCast_=std::max(0.f,afterCast_-dt);
    if(smokeWait_>0){smokeWait_-=dt;if(smokeWait_<=0){e_=std::min(2,e_+1);if(e_<2)smokeWait_=kSmokeRecharge;}}
    for(auto& c:clouds){float before=c.age;c.age+=dt;
        if(auto it=std::find_if(falling_.begin(),falling_.end(),[&](const FallingSmoke& f){return f.id==c.id;});it!=falling_.end()){
            it->before=c.center;
            // Comp_GameObject_FloatToGround_v2: 250 units/s, authored age multiplier .25->1.5.
            const float a=c.age;const float mult=a<=.25f?0.f:a>=1.5f?1.f:curvePiece(a,.25f,0,0,1.5f,1,.6240999f);
            c.center.z=std::max(it->floor.z,c.center.z-250.f*dt*mult);
        }
if(before<kSmokeLife-1.5f&&c.age>=kSmokeLife-1.5f)events.push_back({"E.warn",c.id,c.center});if(c.gone())events.push_back({"E.close",c.id,c.center});}
    std::erase_if(clouds,[](const auto& c){return c.gone();});
    std::erase_if(falling_,[&](const FallingSmoke& f){return std::none_of(clouds.begin(),clouds.end(),[&](const SmokeCloud& c){return c.id==f.id;});});
    for(auto& f:flights_){
        f.before=f.pos;
        if(f.formLeft>0){f.formLeft=std::max(0.f,f.formLeft-dt);
            if(f.formLeft<=0){clouds.push_back({f.id,f.pos,0,kSmokeRadius,kSmokeLife});falling_.push_back({f.id,f.pos,f.target});events.push_back({"E.open",f.id,f.pos});}
            continue;
        }
        const float step=std::min(f.left,dt*(f.slot==AbilityE?kSmokeSpeed:kParanoiaSpeed));f.pos=f.pos+f.dir*step;f.left-=step;
        if(f.slot==AbilityQ){
            PracticePulse pulse{PracticePulse::Nearsight,f.before,f.dir,step,0,2.f,"Omen:Q"};pulse.effectRadius=430;pulses.push_back(pulse);
            if(f.left<=0)events.push_back({"Q.expire",f.id,f.pos});
        }else if(f.left<=0){f.formLeft=1.f;events.push_back({"E.form",f.id,f.pos});}
    }
    std::erase_if(flights_,[](const auto& f){return f.left<=0&&f.formLeft<=0;});
    if(cast_>0){
        if(selected_==AbilityX&&ethereal_&&(in.clicked[AbilityX]||(in.burst&&!oldAlt_))){cancel();beginAfter(AbilityX,.75f);}
        else{
            cast_-=dt;
            if(selected_==AbilityX&&!ethereal_&&cast_<=2.5f){if(destination_)destination_=clearShadeSpot(*destination_,w);if(!destination_){cancel();beginAfter(AbilityX,.75f);}else{ethereal_=true;shadeAge_=std::max(0.f,2.5f-cast_);shadeTail_=0;events.push_back({"X.shadow"});shadeId_=nextId_++;events.push_back({"X.destination",shadeId_,*destination_});}}
            if(cast_<=0&&selected_>=0){const int slot=selected_;if(destination_&&w.deeper(*destination_,42,196).background<=1)teleport_=destination_;
                events.push_back({slot==AbilityC?"C.arrive":"X.arrive"});cancel(false);beginAfter(slot,slot==AbilityC?.7f:.75f);}
        }
    }else if(afterCast_<=0){
        if(in.leaves)cancel();
        for(int k=0;k<kAbilities;k++)if(in.clicked[k]){
            if(k==AbilityE&&selected_==AbilityE&&equip_<=0&&aim_&&smokeLanding_){
                const Vec3 dir=unit(*aim_-in.eye);const float reach=length(*aim_-in.eye);const int id=nextId_++;
                events.push_back({"E.fire"});events.push_back({"E.travel",id,in.eye});
                flights_.push_back({id,AbilityE,in.eye,in.eye,dir,*smokeLanding_,reach});
                if(!endless){--e_;if(smokeWait_<=0)smokeWait_=kSmokeRecharge;}cancel(false);beginAfter(AbilityE,.5f);
            }else if(k!=selected_)select(k);
        }
        if(selected_==AbilityC||selected_==AbilityX){
            aim_=target(in,p,w);
            if(selected_==AbilityC){
                showTarget();
                if(targetShown_&&aim_){
                    // FXC_Wraith_E_TeleportTargeter: native green arrow only if obstructed.
                    const bool blocked=w.raycast(in.eye,targetVisualAt()).found;
                    if(blocked!=blockedTargetShown_){
                        events.push_back({blocked?"C.targetBlocked":"C.unblocked",targetId_,targetVisualAt()});
                        blockedTargetShown_=blocked;
                    }
                }
            }
            if(selected_==AbilityX&&in.burst&&!oldAlt_)cancel();
            else if(aim_&&equip_<=0&&in.fire&&!oldFire_){
                destination_=aim_;stopTarget();
                if(selected_==AbilityC){if(!endless)--c_;cast_=.7f;events.push_back({"C.depart"});departId_=nextId_++;events.push_back({"C.destination",departId_,*destination_});}
                else{ultimate.now=endless?ultimate.most:0;ultimate.active=true;cast_=4.f;ethereal_=false;events.push_back({"X.depart"});}
            }
        }else if(selected_==AbilityE){
            if(in.reloadClicked){shadowMode_=!shadowMode_;events.push_back({shadowMode_?"E.viewEnter":"E.viewExit"});}
            distance_=std::clamp(distance_+((in.fire?1.f:0.f)-(in.burst?1.f:0.f))*2800*dt,120.f,8000.f);
                        smokeDirection_=unit(in.look);aim_=in.eye+smokeDirection_*distance_;
            // Smoke spheres fall onto the highest valid standing floor below their selected center.
            smokeLanding_.reset();Vec3 from=*aim_+Vec3{0,0,10},to=*aim_-Vec3{0,0,5000};
            for(int j=0;j<24&&from.z>to.z;j++){auto ground=w.raycast(from,to,true);if(!ground.found)break;
                const float z=from.z+(to.z-from.z)*ground.t;Vec3 feet{aim_->x,aim_->y,z+3};
                if(ground.n.z>=.65f&&w.deeper(feet,42,196).background<=1){smokeLanding_=Vec3{feet.x,feet.y,std::min(aim_->z,z+65.f)};break;}
                from.z=z-3.f;
            }
            // No floating cloud when the target ray is above inaccessible geometry or void.
            showTarget();
        }else if(selected_==AbilityQ&&equip_<=0&&in.fire&&!oldFire_){
            const auto d=unit(in.look);const Vec3 from=in.eye+d*75.f;const int id=nextId_++;
            events.push_back({"Q.fire"});events.push_back({"Q.travel",id,from});flights_.push_back({id,AbilityQ,from,from,d,from+d*kParanoiaReach,kParanoiaReach});
            if(!endless)--q_;cancel(false);beginAfter(AbilityQ,.7f);
        }
    }
    oldFire_=in.fire;oldAlt_=in.burst;updateHud();
}
void Omen::killed(bool){if(!ultimate.active)ultimate.now=std::min(ultimate.most,ultimate.now+1);updateHud();}
void Omen::updateHud(){
    slots[AbilityC]={c_,2,c_>0,selected_==AbilityC};slots[AbilityQ]={q_,1,q_>0,selected_==AbilityQ};
    slots[AbilityE]={e_,2,e_>0,selected_==AbilityE};slots[AbilityX]={ultimate.now>=ultimate.most?1:0,1,ultimate.now>=ultimate.most||selected_==AbilityX,selected_==AbilityX};
    timer=cast_>0?Timer{cast_,selected_==AbilityX?4.f:.7f}:Timer{};
    markers.clear();thrown.clear();
    if(targetShown_&&aim_)thrown.push_back({targetId_,targetVisualAt(),targetVisualAt(),{1,0,0},0});
    for(const auto& f:flights_)thrown.push_back({f.id,f.pos,f.before,f.dir,0});
    for(const auto& c:clouds){const auto it=std::find_if(falling_.begin(),falling_.end(),[&](const FallingSmoke& f){return f.id==c.id;});thrown.push_back({c.id,c.center,it!=falling_.end()?it->before:c.center,{1,0,0},c.age});}
}

std::optional<Vec3> Omen::shadowPosition() const{
    if(!shadowTargeting())return {};
    // CurveVector_Wraith_4_Smoke_CameraOffsetByDistance: original X/Z curves, including stored tangents.
    const float d=distance_;
    const float x=d<801?-d:d>=4000?-1500:curvePiece(d,801,-801,-.59047097f,4000,-1500,0);
    const float z=d<=801?0:d>=5000?400:curvePiece(d,801,0,.19083925f,5000,400,0);
    return *aim_+smokeDirection_*x+Vec3{0,0,z};
}

