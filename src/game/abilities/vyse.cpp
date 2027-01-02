#include "game/abilities/vyse.h"
#include <algorithm>
#include <cmath>
#include <utility>
namespace{
float len(Vec3 d){return std::sqrt(dot(d,d));}
float xy(Vec3 d){return std::hypot(d.x,d.y);}
Vec3 unit(Vec3 d){return d*(1.f/std::max(.001f,len(d)));}
Vec3 planar(Vec3 d){d.z=0;return unit(d);}
float tick(float a,float dt){return std::max(0.f,a-dt);}
constexpr float vineRadius=625,wallSpawn=.4f,wallLife=6.4f,roseRadius=20000,ultRadius=2800;
constexpr float shearHalfWidth=49.5f,shearHeight=274.f,shearMeshLength=1198.52f,shearMeshHeight=273.84f;
// Native GameObject_Nox_Wall RisingDynamicCollisionTimeline stores HALF-height.
float shearCollisionHeight(float age){const float t=age-wallSpawn;const float time[]={.1f,.13364075f,.18986705f,.3f,5.26f,5.67181f,5.75f};const float half[]={0.f,34.876953f,127.f,137.f,137.f,16.961868f,0.f};
 if(t<=time[0]||t>=time[6])return 0;for(int j=1;j<7;j++)if(t<=time[j])return 2*(half[j-1]+(half[j]-half[j-1])*(t-time[j-1])/(time[j]-time[j-1]));return 0;}
float shearVisualScale(float age){float t=age-wallSpawn;if(t<=0||t>=6)return 0;if(t<.4f)return .9934579f*t/.4f;if(t<5.f)return .9934579f+(1-.9934579f)*(t-.4f)/4.6f;return 6-t;}
// Capsule overlap: authored rectangular enter 16uu, exit 32uu; radius42 for virtual agents.
bool sweepBox(Vec3 a,Vec3 b,Vec3 lo,Vec3 hi){float t0=0,t1=1;auto slab=[&](float x,float y,float low,float high){float d=y-x;if(std::abs(d)<.0001f)return x>=low&&x<=high;float t=(low-x)/d,u=(high-x)/d;if(t>u)std::swap(t,u);t0=std::max(t0,t);t1=std::min(t1,u);return t0<=t1;};return slab(a.x,b.x,lo.x,hi.x)&&slab(a.y,b.y,lo.y,hi.y)&&slab(a.z,b.z,lo.z,hi.z);}
bool aims(Vec3 from,Vec3 look,Vec3 at,float range){Vec3 d=at-from;return len(d)<=range&&dot(unit(d),unit(look))>.96f;}
float distLine(Vec3 p,Vec3 a,Vec3 b){p.z=a.z=b.z=0;Vec3 delta=b-a;float t=std::clamp(dot(p-a,delta)/std::max(1.f,dot(delta,delta)),0.f,1.f);return xy(p-(a+delta*t));}
}
const char* Vyse::label(size_t k)const{static const char* n[]={"RAZORVINE","SHEAR","ARC ROSE","STEEL GARDEN"};return k<4?n[k]:"";}
std::string Vyse::hint()const{
    if(selected_==AbilityQ)return shearPreview_?"FIRE TO PLACE SHEAR":"INVALID WALL SURFACE";
    if(selected_==AbilityE)return placement_?"FIRE TO PLACE | ALT FIRE TO PLACE THROUGH WALL":"INVALID ARC ROSE SURFACE";
    if(selected_==AbilityC)return "FIRE TO THROW | INTERACT TO ACTIVATE TRAP";
    if(rose_&&roseCooldown_<=0&&rose_->age>=.8f)return "E TO FLASH | INTERACT TO RECALL";
    return {};
}
void Vyse::refill(){selected_=castSlot_=-1;c_=2;q_=1;nextId_=1;xId_=0;equip_=cast_=roseCooldown_=flash_=selfDamage_=selfTravel_=0;roseCooldownTotal_=20;xWind_=-1;previewQ_=previewE_=previewThrough_=false;previousFire_=previousAlt_=hadVines_=selfWasIn_=false;ultimate={8,8,false};placement_.reset();through_.reset();shearPreview_.reset();rose_.reset();shear_.reset();flying_.clear();vines_.clear();enemies_.clear();events.clear();pulses.clear();show();}
void Vyse::drop(){refill();events.push_back({"reset"});}
void Vyse::killed(bool){if(!ultimate.active)ultimate.now=std::min(ultimate.most,ultimate.now+1);show();}
float Vyse::takeSelfDamage(){return std::exchange(selfDamage_,0.f);}
void Vyse::cancel(){stopPreviews();if(selected_>=0){static const char* n[]={"C.cancel","Q.cancel","E.cancel","X.cancel"};events.push_back({n[selected_]});}selected_=-1;equip_=0;placement_.reset();through_.reset();shearPreview_.reset();}
void Vyse::after(int k,float t){stopPreviews();selected_=-1;castSlot_=k;cast_=t;placement_.reset();through_.reset();shearPreview_.reset();}
void Vyse::choose(int k){if(k==selected_||cast_>0||(k==AbilityC&&c_<=0)||(k==AbilityQ&&(q_<=0||shear_))||(k==AbilityE&&(rose_||roseCooldown_>0))||(k==AbilityX&&(ultimate.active||ultimate.now<ultimate.most)))return;
    cancel();selected_=k;static const float t[]={.8f,.7f,.8f,.7f};equip_=t[k];static const char* n[]={"C.equip","Q.equip","E.equip","X.equip"};events.push_back({n[k]});
}
std::vector<UtilityTargetInfo> Vyse::utilityTargets()const{
    std::vector<UtilityTargetInfo> r;
    for(const auto& v:vines_)if(v.hp>0&&v.active<0)r.push_back({v.id,v.pos+Vec3{0,0,15},32,v.age>=.75f?350.f:1e9f});
    if(rose_&&rose_->hp>0)r.push_back({rose_->id,rose_->where.pos+rose_->where.normal*12,27,rose_->age<.8f||rose_->wind>=0?1e9f:1000.f});
    return r;
}
std::optional<Vec3> Vyse::utilityTarget()const{auto t=utilityTargets();return t.empty()?std::nullopt:std::optional<Vec3>{t.front().pos};}
float Vyse::utilityRadius()const{auto t=utilityTargets();return t.empty()?0:t.front().radius;}
int Vyse::utilityId()const{auto t=utilityTargets();return t.empty()?-1:t.front().id;}
void Vyse::removeRose(float cd,const char* e){if(!rose_)return;events.push_back({e,rose_->id,rose_->where.pos});rose_.reset();roseCooldownTotal_=cd;roseCooldown_=cd;}
void Vyse::hurtUtility(int id,float damage){if(damage<=0)return;for(auto& v:vines_)if(v.id==id&&v.active<0){v.hp-=damage;if(v.hp<=0)events.push_back({"C.destroy",v.id,v.pos});else events.push_back({"C.hit",v.id,v.pos});}std::erase_if(vines_,[](const Vine& v){return v.hp<=0;});if(rose_&&rose_->id==id){rose_->hp-=damage;if(rose_->hp<=0)removeRose(45,rose_->wind>=0?"E.destroyWind":"E.destroy");}show();}
void Vyse::targets(const AbilityInput& in,const World& w){
    placement_.reset();through_.reset();shearPreview_.reset();if(selected_!=AbilityQ&&selected_!=AbilityE)return;
    const Vec3 dir=unit(in.look);float range=selected_==AbilityQ?1500.f:2000.f;auto hit=w.raycast(in.eye,in.eye+dir*range,true);
    if(!hit.found||std::fabs(hit.n.z)>(selected_==AbilityQ?.17364818f:.25f))return;
    Vec3 at=in.eye+dir*(hit.t*range)+hit.n*5;const auto normal=planar(hit.n);
    if(selected_==AbilityQ){
        auto floor=w.raycast(at+Vec3{0,0,100},at-Vec3{0,0,300},true);if(!floor.found||floor.n.z<.5f)return;
        Vec3 a=at+Vec3{0,0,100-400*floor.t};if(std::abs(at.z-a.z)>300.f)return;
        Vec3 p=a+Vec3{0,0,50};auto opposite=w.raycast(p,p+normal*1200,true);
        float reach=opposite.found?1200*opposite.t-5.f:1200.f;
        if(reach<100.f)return;
        // Targeter locally authored MinWallLength100, Max1200, MaxSlopeHeight60,
        // MaxGapLength100. Validate successive ground spans; absence of an opposing wall
        // alone is not an invalid vertical-wall anchor.
        float lastGood=0,gap=0;
        for(float d=50;;d=std::min(d+50,reach)){
            Vec3 q=a+normal*d;auto f=w.raycast(q+Vec3{0,0,100},q-Vec3{0,0,200},true);
            if(f.found&&f.n.z>=.5f&&std::abs(100-300*f.t)<=60.f){lastGood=d;gap=0;}
            else{gap+=50;if(gap>100)break;}
            if(d>=reach)break;
        }
        if(lastGood>=100.f)shearPreview_=std::make_pair(a,a+normal*lastGood);
    }else {
        auto floor=w.raycast(at+Vec3{0,0,20},at-Vec3{0,0,450},true);
        if(!floor.found||floor.n.z<.5f||470*floor.t-20>450.f)return;
        placement_=Placement{at,normal};
        // Original through-wall placement. The reverse trace is an offline approximation of the authored surface targeter.
        Vec3 raw=at-hit.n*5;
        for(float distance=25;distance<=1000;distance+=25){
            Vec3 p=raw+dir*distance,near=raw+dir*(distance-25);auto back=w.raycast(p,near,true);
            if(back.found&&dot(back.n,dir)>.35f&&std::fabs(back.n.z)<.25f){Vec3 out=p+(near-p)*back.t+back.n*5;if(len(out-in.eye)<=3000){auto support=w.raycast(out+Vec3{0,0,20},out-Vec3{0,0,450},true);if(support.found&&support.n.z>=.5f)through_=Placement{out,planar(back.n)};}break;}
        }
    }
}
void Vyse::step(const AbilityInput& in,const Player& p,const World& w,float dt){
    equip_=tick(equip_,dt);cast_=tick(cast_,dt);roseCooldown_=tick(roseCooldown_,dt);flash_=tick(flash_,dt);
    const bool fire=in.fire&&!previousFire_,alt=in.burst&&!previousAlt_;
    if(in.leaves)cancel();
    if(in.useClicked){
        if(rose_&&aims(in.eye,in.look,rose_->where.pos,3250)&&rose_->wind<0){removeRose(20,"E.recall");events.push_back({"E.recallHand"});after(AbilityE,.7f);}
        else{Vine* best=nullptr;float score=.96f;for(auto& v:vines_)if(v.active<0&&v.age>=.75f){float a=dot(unit(v.pos+Vec3{0,0,15}-in.eye),unit(in.look));if(a>score){score=a;best=&v;}}if(best){best->active=0;events.push_back({"C.activate",best->id,best->pos});}}
    }
    if(cast_<=0)for(int k=0;k<kAbilities;k++)if(in.clicked[k]){
        if(k==AbilityE&&rose_){if(roseCooldown_<=0&&rose_->age>=.8f&&rose_->wind<0){rose_->wind=0;events.push_back({"E.warn",rose_->id,rose_->where.pos});}}
        else choose(k);
    }
    targets(in,w);updatePreviews();
    if(selected_>=0&&equip_<=0&&(fire||alt)){
        int k=selected_;
        if(k==AbilityC&&fire){const Vec3 d=unit(in.look),at=in.eye+d*40;int id=nextId_++;flying_.push_back({id,at,at,d*2900.f});events.push_back({"C.cast"});events.push_back({"C.fly",id,at});if(!endless)--c_;after(k,.8f);}
        else if(k==AbilityQ&&fire&&shearPreview_){auto [a,b]=*shearPreview_;shear_=Shear{nextId_++,a,b};if(!endless)--q_;events.push_back({"Q.cast"});events.push_back({"Q.place",shear_->id,a});after(k,.8f);}
        else if(k==AbilityE){auto place=alt?through_:placement_;if(place){rose_=Rose{nextId_++,*place};events.push_back({"E.cast"});events.push_back({alt?"E.placeThrough":"E.place",rose_->id,place->pos});after(k,.7f);}}
        else if(k==AbilityX&&fire){xOrigin_=p.pos;xWind_=0;xId_=nextId_++;ultimate.active=true;if(!endless)ultimate.now=0;events.push_back({"X.cast"});events.push_back({"X.warn",xId_,xOrigin_});after(k,.8f);}
    }
    for(auto& f:flying_){f.age+=dt;f.before=f.pos;f.vel.z-=980.f*.45f*dt;auto next=f.pos+f.vel*dt;auto hit=w.raycast(f.pos,next,true);if(hit.found){f.pos=f.pos+(next-f.pos)*hit.t+hit.n*3;if(hit.n.z>.6f){vines_.push_back({f.id,f.pos});events.push_back({"C.land",f.id,f.pos});f.age=99;}else f.vel=(f.vel-hit.n*(2*dot(f.vel,hit.n)))*.65f;}else f.pos=next;if(f.age>8&&f.age<99){events.push_back({"C.destroy",f.id,f.pos});f.age=99;}}
    std::erase_if(flying_,[](const Flight& f){return f.age>=99;});
    PracticePulse pulse{PracticePulse::VyseVines,{}, {},vineRadius,10,0,"Vyse:C"};pulse.effectRadius=300;
    for(auto& v:vines_){float before=v.age;v.age+=dt;if(before<.75f&&v.age>=.75f)events.push_back({"C.arm",v.id,v.pos});if(v.active>=0){float old=v.active;v.active+=dt;if(old<.2f&&v.active>=.2f){events.push_back({"C.open",v.id,v.pos});for(int x=-3;x<=3;++x)for(int y=-3;y<=3;++y){if(std::hypot(float(x*200),float(y*200))>vineRadius)continue;Vec3 center=v.pos+Vec3{float(x*200),float(y*200),0};auto floor=w.raycast(center+Vec3{0,0,100},center-Vec3{0,0,300},true);if(!floor.found||floor.n.z<.5f)continue;center.z+=103-400*floor.t;const int id=nextId_++;v.patchIds.push_back(id);events.push_back({"C.patch",id,center});}}if(v.active>=.2f&&v.active<6)pulse.coverage.push_back(v.pos);if(old<5.f&&v.active>=5.f)events.push_back({"C.decay",v.id,v.pos});if(v.active>=6){events.push_back({"C.close",v.id,v.pos});for(int id:v.patchIds)events.push_back({"C.patchEnd",id});}}}
    std::erase_if(vines_,[](const Vine& v){return v.active>=6||v.hp<=0;});
    bool selfIn=std::any_of(pulse.coverage.begin(),pulse.coverage.end(),[&](Vec3 c){return xy(p.pos-c)<=vineRadius&&std::fabs(p.pos.z-c.z)<=300;});
    if(selfIn&&selfWasIn_){selfTravel_+=xy(p.pos-previousSelf_);while(selfTravel_>=125){selfTravel_-=125;selfDamage_+=10.f*.33f;}}else selfTravel_=0;selfWasIn_=selfIn;previousSelf_=p.pos;
    if(!pulse.coverage.empty()||hadVines_)pulses.push_back(pulse);hadVines_=!pulse.coverage.empty();
    if(shear_){
        auto& s=*shear_;float before=s.age;s.age+=dt;
        if(before<2&&s.age>=2)events.push_back({"Q.arm",s.id,s.a});
        if(s.active<0&&s.age>=2){
            bool sameCount=s.previous.size()==enemies_.size();if(!sameCount){s.entered.assign(enemies_.size(),false);s.previous=enemies_;}
            const Vec3 axis=planar(s.b-s.a),normal{-axis.y,axis.x,0};const float span=xy(s.b-s.a);
            auto local=[&](Vec3 pos){Vec3 d=pos-s.a;return Vec3{dot(d,axis),dot(d,normal),d.z};};
            auto inside=[&](Vec3 pos,float width){return pos.x>=-42&&pos.x<=span+42&&std::abs(pos.y)<=width&&pos.z<260.f&&pos.z+196.f>=0;};
            for(size_t i=0;i<enemies_.size();++i){
                Vec3 q=local(enemies_[i]),prior=local(s.previous[i]);const bool enter=inside(q,58),stay=inside(q,74);
                bool swept=false;if(sameCount&&!enter&&!s.entered[i]&&len(enemies_[i]-s.previous[i])<1000.f)
                    swept=sweepBox(prior,q,{-42,-58,-196},{span+42,58,260});
                // Riot 11.08: any enterÔåÆleave triggers, including baiting back to the same side.
                // Different enter/exit overlap extents give native hysteresis and a swept crossing
                // catches rapid traversal between two frame samples.
                if((s.entered[i]&&!stay)||(swept&&!stay)){s.active=.01f;events.push_back({"Q.trigger",s.id,(s.a+s.b)*.5f});break;}
                if(!s.entered[i]&&enter)events.push_back({"Q.warning",s.id,enemies_[i]});
                s.entered[i]=s.entered[i]?stay:enter||swept;
                s.previous[i]=enemies_[i];
            }
        }else if(s.active>=0){
            float old=s.active;s.active+=dt;if(old<wallSpawn&&s.active>=wallSpawn)events.push_back({"Q.spawn",s.id,(s.a+s.b)*.5f});
            if(old<wallSpawn+4.f&&s.active>=wallSpawn+4.f)events.push_back({"Q.decay",s.id,(s.a+s.b)*.5f});if(s.active>=wallLife){events.push_back({"Q.close",s.id,(s.a+s.b)*.5f});shear_.reset();}
        }
    }
    if(rose_){auto& rose=*rose_;float before=rose.age;rose.age+=dt;if(before<.8f&&rose.age>=.8f)events.push_back({"E.arm",rose.id,rose.where.pos});if(rose.wind>=0){rose.wind+=dt;if(rose.wind>=.5f){Vec3 at=rose.where.pos+rose.where.normal*12;pulses.push_back({PracticePulse::Flash,at,{},roseRadius,0,2,"Vyse:E"});Vec3 toward=at-in.eye;if(w.sees(in.eye,at)){flashAt_=at;float facing=dot(unit(toward),unit(in.look));flash_=std::max(flash_,2.f*(.2f+.8f*std::clamp((facing+.15f)/1.15f,0.f,1.f)));}events.push_back({"E.flash",rose.id,at});rose.wind=-1;roseCooldown_=roseCooldownTotal_=20;}}}
    if(selected_==AbilityX)xOrigin_=p.pos;if(xWind_>=0){xWind_+=dt;if(xWind_>=4.4f){PracticePulse jam{PracticePulse::VyseJam,xOrigin_,{},ultRadius,0,8,"Vyse:X"};pulses.push_back(jam);events.push_back({"X.jam",xId_,xOrigin_});xWind_=-1;ultimate.active=false;}}
    previousFire_=in.fire;previousAlt_=in.burst;show();
}
void Vyse::stopPreviews(){if(previewQ_)events.push_back({"Q.untarget",-203});if(previewE_)events.push_back({"E.untarget",-204});if(previewThrough_)events.push_back({"E.outEnd",-205});previewQ_=previewE_=previewThrough_=false;}
void Vyse::updatePreviews(){
    if(shearPreview_&&!previewQ_){previewQ_=true;events.push_back({"Q.target",-203,shearPreview_->first});}else if(!shearPreview_&&previewQ_){events.push_back({"Q.untarget",-203});previewQ_=false;}
    if(placement_&&!previewE_){previewE_=true;events.push_back({"E.target",-204,placement_->pos});}else if(!placement_&&previewE_){events.push_back({"E.untarget",-204});previewE_=false;}
    if(through_&&!previewThrough_){previewThrough_=true;events.push_back({"E.out",-205,through_->pos});}else if(!through_&&previewThrough_){events.push_back({"E.outEnd",-205});previewThrough_=false;}
}
void Vyse::push(Command& c,const Player& p,const World&,float dt)const{
    // Clear a player occupying the new wall just before it becomes solid. Offline approximation of the native force module.
    if(!shear_||shear_->active<wallSpawn+.10f||shear_->active>=wallSpawn+.30f||std::fabs(p.pos.z-shear_->a.z)>250||distLine(p.pos,shear_->a,shear_->b)>95)return;
    const Vec3 d=planar(shear_->b-shear_->a);Vec3 n{-d.y,d.x,0};if(dot(p.pos-shear_->a,n)<0)n=n*-1.f;c.force=c.force+n*1800.f;
}
void Vyse::show(){
    slots[AbilityC]={c_,2,c_>0,selected_==AbilityC};
    slots[AbilityQ]={q_,1,q_>0,selected_==AbilityQ};
    slots[AbilityE]={roseCooldown_<=0?1:0,1,roseCooldown_<=0&&(!rose_||rose_->age>=.8f),selected_==AbilityE};
    slots[AbilityX]={ultimate.now>=ultimate.most?1:0,1,ultimate.now>=ultimate.most||ultimate.active,selected_==AbilityX};
    timer=roseCooldown_>0?Timer{roseCooldown_,roseCooldownTotal_}:Timer{};thrown.clear();wires.clear();solidWalls.clear();walls.clear();bulletBarriers.clear();slowFields.clear();
    for(const auto& f:flying_){Thrown t{f.id,f.pos,f.before,f.vel,f.age};t.slot=AbilityC;thrown.push_back(t);}
    for(const auto& v:vines_){if(v.active<.2f){Thrown t{v.id,v.pos,v.pos,{1,0,0},v.age};t.slot=AbilityC;thrown.push_back(t);}if(v.active>=.2f)slowFields.push_back({v.pos,vineRadius,300,.85f});}
    if(shearPreview_)wires.push_back({-203,shearPreview_->first+Vec3{0,0,15},shearPreview_->second+Vec3{0,0,15}});
    if(shear_){auto& s=*shear_;Vec3 d=planar(s.b-s.a),center=(s.a+s.b)*.5f;float half=xy(s.b-s.a)*.5f;
        if(s.active<wallSpawn)wires.push_back({s.id,s.a+Vec3{0,0,15},s.b+Vec3{0,0,15}});
        if(float height=shearCollisionHeight(s.active);height>1.f){
            World::SolidWall wall;wall.id=s.id;wall.center=center;wall.along=d;wall.halfLength=half;wall.halfWidth=shearHalfWidth;wall.height=height;wall.bullets=true;solidWalls.push_back(wall);walls.push_back({s.a,s.b,height});bulletBarriers.push_back({s.a,s.b,height});
        }
        if(float scale=shearVisualScale(s.active);scale>.001f){
            // Native Nox_S0_Q_FullWall: local X width +/-49.42, local Y length -1198.52..0,
            // Z ground-pivot 0..273.84. Anchor at endpoint and orient -Y along the actual span.
            // Existing worldStretch scales the authored mesh during its rise/decay.
            Thrown t{s.id,s.a,s.a,{-d.y,d.x,0},s.active};t.slot=AbilityQ;t.worldStretch={1,2*half/shearMeshLength,scale};thrown.push_back(t);
        }
    }
    if(rose_){auto& rose=*rose_;Thrown t{rose.id,rose.where.pos,rose.where.pos,rose.where.normal,rose.age};t.slot=AbilityE;thrown.push_back(t);}
    if(shearPreview_){auto [a,b]=*shearPreview_;thrown.push_back({-203,a,a,planar(b-a),0});}if(placement_){thrown.push_back({-204,placement_->pos,placement_->pos,placement_->normal,0});}if(through_){thrown.push_back({-205,through_->pos,through_->pos,through_->normal,0});}
}





