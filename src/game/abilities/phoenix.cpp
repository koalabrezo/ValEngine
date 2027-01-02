#include "game/abilities/phoenix.h"
#include <algorithm>
#include <cmath>
#include <utility>
namespace{
float mag(Vec3 a){return std::sqrt(dot(a,a));}
Vec3 unit(Vec3 a){return mag(a)>.001f?a*(1.f/mag(a)):Vec3{1,0,0};}
Vec3 flat(Vec3 a){a.z=0;return unit(a);}
constexpr float pi=3.14159265f,kWallHeight=675.f,kWallSection=125.f,kWallDuration=8.f,kFireTime=4.2f,kFireRadius=375.f,kHealTime=8.f;
Vec3 rotate(Vec3 v,float a){const float c=std::cos(a),s=std::sin(a);return {v.x*c-v.y*s,v.x*s+v.y*c,v.z};}
// Native authored Hermite PositionOffsetCurve finite differences: 14 original steps.
constexpr float kCurveStep=.6f/14.f;
constexpr float kCurveDelta[14][2]={{-.20054220f,.39412420f},{.40567127f,-.05211240f},{-.03192867f,-.08240504f},{-.03842522f,-.17779252f},{-.01244422f,-.21620449f},{.01292608f,-.19408830f},{-.10982788f,-.27476282f},{-.06354881f,-.26460837f},{-.03620829f,-.23295236f},{-.00424034f,-.20579044f},{-.12846984f,-.13180055f},{-.06005964f,-.09574751f},{-.03997785f,-.01368576f},{-.07891255f,-.01177725f}};
Vec3 rotateAbout(Vec3 v,Vec3 axis,float angle){
    const float c=std::cos(angle),s=std::sin(angle);
    Vec3 cross{axis.y*v.z-axis.z*v.y,axis.z*v.x-axis.x*v.z,axis.x*v.y-axis.y*v.x};
    return v*c+cross*s+axis*(dot(v,axis)*(1-c));
}
std::optional<Vec3> wallFloor(const World& w,Vec3 raw){auto start=raw+Vec3{0,0,25.f};auto below=start-Vec3{0,0,20000.f};auto hit=w.raycast(start,below,true);if(hit.found&&hit.n.z>.3f)return start+(below-start)*hit.t;return {};}
float wallDistance(Vec3 p,Vec3 a,Vec3 dir){auto v=p-a;const float along=std::clamp(v.x*dir.x+v.y*dir.y,0.f,kWallSection);return std::hypot(v.x-along*dir.x,v.y-along*dir.y);}
}
const char* Phoenix::label(size_t k)const{static const char* n[]={"BLAZE","CURVEBALL","HOT HANDS","RUN IT BACK"};return k<4?n[k]:"";}
void Phoenix::refill(){selected_=afterSlot_=-1;c_=1;q_=2;e_=1;kills_=0;equip_=after_=ult_=returnTime_=healingTime_=heal_=flash_=wallTick_=0;wasFire_=wasAlt_=returnDeath_=activating_=false;ultimate={7,7,false};flying_.clear();burns_.clear();wallSounds_.clear();healCasts_.clear();walls.clear();thrown.clear();events.clear();pulses.clear();teleport_.reset();viewRestore_.reset();enemies_.clear();restore_.reset();show();}
void Phoenix::drop(){refill();events.push_back({"reset"});}
void Phoenix::push(Command& c,const Player&,const World&,float)const{if(returnTime_>0){c.forward=c.side=0;c.jump=false;}}
void Phoenix::cancel(){if(selected_>=0&&selected_!=AbilityX){static const char* n[]={"C.cancel","Q.cancel","E.cancel"};events.push_back({n[selected_]});}selected_=-1;equip_=0;}
void Phoenix::after(int slot,float time){afterSlot_=slot;after_=time;selected_=-1;}
void Phoenix::select(int k,const Player& p){
    if(after_>0||returnTime_>0||(k==AbilityC&&!c_)||(k==AbilityQ&&!q_)||(k==AbilityE&&!e_)||(k==AbilityX&&(ultimate.now<ultimate.most||ult_>0||activating_)))return;
    cancel();if(k==AbilityX){anchor_=p.pos;oldArmor_=armor_;anchorId_=nextId_++;ultimate.now=endless?ultimate.most:0;activating_=true;
        events.push_back({"X.equip"});after(AbilityX,1.f);return;}
    selected_=k;equip_=.8f;static const char* n[]={"C.equip","Q.equip","E.equip"};events.push_back({n[k]});
}
void Phoenix::ignite(Vec3 at,Vec3 dir,bool wall,int cast){const int id=nextId_++;burns_.push_back({id,at,dir,wall?kWallDuration:kFireTime,0,wall,cast});events.push_back({wall?"C.segment":"E.open",id,at});}
void Phoenix::beginReturn(bool death){if(ult_<=0)return;ult_=0;ultimate.active=false;returnDeath_=death;returnTime_=1.f;events.push_back({death?"X.death":"X.timeout"});cancel();after(AbilityX,1.f);}
bool Phoenix::preventLethal(){if(ult_<=0)return returnTime_>0;beginReturn(true);return true;}
float Phoenix::takeHealing(){return std::exchange(heal_,0.f);}
std::optional<float> Phoenix::takeRestoredArmor(){return std::exchange(restore_,{});}
std::optional<Vec3> Phoenix::takeTeleport(){return std::exchange(teleport_,{});}
std::optional<Vec3> Phoenix::takeViewRestore(){return std::exchange(viewRestore_,{});}
// Native EQS_State_ClearSpotForCharacter_IgnoreOwner searches within 250.
std::optional<Vec3> Phoenix::clearReturnSpot(const World& w) const {
    auto clear=[&](Vec3 at){return w.deeper(at+Vec3{0,0,2},42,196).background<=1.f&&
        std::none_of(enemies_.begin(),enemies_.end(),[&](Vec3 b){return std::abs(b.z-at.z)<190.f&&std::hypot(b.x-at.x,b.y-at.y)<85.f;});};
    if(clear(anchor_))return anchor_;
    for(float radius:{90.f,140.f,190.f,240.f,250.f})for(int i=0;i<16;++i){
        const float a=2*pi*i/16;const Vec3 at=anchor_+Vec3{radius*std::cos(a),radius*std::sin(a),0};
        const auto floor=w.raycast(at+Vec3{0,0,100},at-Vec3{0,0,100},true);
        if(!floor.found||floor.n.z<.65f)continue;
        const Vec3 feet=at+Vec3{0,0,100-200*floor.t};
        if(clear(feet)&&w.sees(anchor_+Vec3{0,0,90},feet+Vec3{0,0,90}))return feet;
    }
    return {};
}
void Phoenix::killed(bool){if(!ultimate.active)ultimate.now=std::min(ultimate.most,ultimate.now+1);if(q_<2&&++kills_>=2){++q_;kills_=0;}show();}
void Phoenix::step(const AbilityInput& in,const Player& p,const World& w,float dt){
    const float wasAfter=after_;
    equip_=std::max(0.f,equip_-dt);after_=std::max(0.f,after_-dt);flash_=std::max(0.f,flash_-dt);
    if(activating_&&after_<=0){activating_=false;anchor_=p.pos;anchorLook_=flat(in.look);oldArmor_=armor_;ult_=10.f;ultimate.active=true;events.push_back({"X.marker",anchorId_,anchor_});events.push_back({"X.active"});}
    if(ult_>0){if(ult_<=dt)beginReturn(false);else ult_-=dt;}
    else if(afterSlot_==AbilityX&&wasAfter>0&&after_<=0&&returnTime_<=0)events.push_back({"X.end"});
    if(returnTime_>0){returnTime_-=dt;if(returnTime_<=0){teleport_=clearReturnSpot(w);viewRestore_=anchorLook_;restore_=oldArmor_;flash_=0;events.push_back({"X.reform",anchorId_,teleport_.value_or(anchor_)});events.push_back({"X.return"});after(AbilityX,1.4f);}}
    else{
        if(in.leaves&&after_<=0)cancel();
        for(int k=0;k<kAbilities;k++)if(in.clicked[k]&&k!=selected_)select(k,p);
        const bool left=in.fire&&!wasFire_,right=in.burst&&!wasAlt_;
        if(selected_>=0&&equip_<=0&&(left||right)){
            const auto d=unit(in.look);const int id=nextId_++;const auto start=in.eye+d*25.f;
            if(selected_==AbilityC&&left){
                auto f=flat(d);flying_.push_back({id,Lead,start,start,f*6000.f,f});flying_.back().lastPoint=start;
                events.push_back({"C.fire"});events.push_back({"C.lead",id,start});if(!endless)--c_;after(AbilityC,.67f);
            }else if(selected_==AbilityQ){
                auto f=flat(d);const Vec3 axis=unit({-f.x*d.z,-f.y*d.z,std::hypot(d.x,d.y)});const float rad=6*pi/180;Vec3 dir=d*std::cos(rad)+axis*std::sin(rad);const float speed=1400.f*(1.f-.3f*std::clamp((dir.z-.5f)*2.f,0.f,1.f));Vec3 v=dir*speed;flying_.push_back({id,Curve,start,start,v,f,0,0,right,false});flying_.back().curveInitialSpeed=speed;flying_.back().curveAxis=axis;
                events.push_back({right?"Q.right":"Q.left"});events.push_back({"Q.fly",id,start});if(!endless)--q_;after(AbilityQ,.48f);
            }else if(selected_==AbilityE){
                Vec3 v=d*(right?900.f:1800.f);v.z+=right?80.f:180.f;flying_.push_back({id,Fireball,start,start,v,d,0,0,right,false});
                events.push_back({right?"E.under":"E.throw"});events.push_back({"E.fly",id,start});if(!endless)--e_;after(AbilityE,.7f);
            }
        }
    }
    wires.clear();if(selected_==AbilityC&&equip_<=0){const auto start=in.eye+unit(in.look)*25.f;wires.push_back({0,start,start+flat(in.look)*4020.f});}
    for(auto& f:flying_){
        f.before=f.pos;const float beforeAge=f.age;f.age+=dt;
        if(f.kind==Lead){
            // Original BaseBendable caps rotation at 400 degrees/s. Releasing FIRE freezes curvature.
            f.steering=f.steering&&in.fire;
            if(f.steering){auto aim=flat(in.look);const float turn=std::atan2(f.dir.x*aim.y-f.dir.y*aim.x,dot(f.dir,aim));f.dir=rotate(f.dir,std::clamp(turn,-400.f*pi/180.f*dt,400.f*pi/180.f*dt));}
            f.vel=f.dir*6000.f;const float step=6000.f*std::min(dt,std::max(0.f,.67f-beforeAge));f.pos=f.pos+f.dir*step;f.last+=step;
            // Build every traversed authored spline sample, not at most one per long frame.
            while(f.last>=kWallSection){f.last-=kWallSection;const auto raw=f.pos-f.dir*f.last;auto a=wallFloor(w,f.lastPoint),z=wallFloor(w,raw);
                if(a&&z&&std::fabs(a->z-z->z)<kWallHeight)ignite(*a,flat(*z-*a),true,f.id);
                f.lastPoint=raw;
            }
            if(f.age>=.67f){f.age=99;events.push_back({"C.wall",f.id,f.pos});wallSounds_.push_back({f.id,f.pos,kWallDuration});}
        }else if(f.kind==Curve){
            // Preserve native finite differences across the smaller local simulation steps.
            float delta=std::min(dt,std::max(0.f,.60f-beforeAge));
            while(delta>1e-6f){
                if(f.last<=1e-6f){
                    if(f.curveSample>=14)break;
                    const auto& dv=kCurveDelta[f.curveSample++];
                    const float speed=std::max(0.f,mag(f.vel)+dv[0]*f.curveInitialSpeed);
                    f.vel=mag(f.vel)>.001f?rotateAbout(unit(f.vel),f.curveAxis,dv[1]*(f.right?-1.f:1.f))*speed:Vec3{};
                    f.last=kCurveStep;
                }
                const float step=std::min(delta,f.last);delta-=step;f.last-=step;
                const Vec3 next=f.pos+f.vel*step;auto hit=w.raycast(f.pos,next,true);
                if(hit.found){f.pos=f.pos+(next-f.pos)*std::max(0.f,hit.t-.002f)+hit.n*.25f;const float normal=dot(f.vel,hit.n);f.vel=(f.vel-hit.n*normal)*.4f-hit.n*normal*.4f;if(mag(f.vel)<20.f)f.vel={};}else f.pos=next;
            }
            if(f.age>=.3f&&!f.warned){events.push_back({"Q.pre",f.id,f.pos});f.warned=true;}
            if(f.age>=.6f){events.push_back({"Q.flash",f.id,f.pos});pulses.push_back({PracticePulse::Flash,f.pos,{},2500,0,1.5f,"Phoenix:Q"});
                const auto delta=f.pos-in.eye;if(mag(delta)<2500&&w.sees(in.eye,f.pos)){flash_=std::max(flash_,1.5f*(.2f+.8f*std::clamp((dot(unit(delta),unit(in.look))+.15f)/1.15f,0.f,1.f)));events.push_back({"Q.blinded"});}f.age=99;}
        }else{
            // Native Hot Hands drops vertically after 1.5 s with double gravity, rather than teleporting to floor.
            if(f.age>=1.5f&&!f.dropped){f.dropped=true;f.vel={0,0,std::min(0.f,f.vel.z)};events.push_back({"E.drop",f.id,f.pos});}
            f.vel.z-=(f.dropped?1960.f:980.f)*dt;const auto next=f.pos+f.vel*dt;auto hit=w.raycast(f.pos,next,true);
            if(hit.found){f.pos=f.pos+(next-f.pos)*hit.t+hit.n*1.f;if(hit.n.z>.45f){events.push_back({"E.impact",f.id,f.pos});ignite(f.pos,{},false,f.id);f.age=99;}else{const float normal=dot(f.vel,hit.n);f.vel=(f.vel-hit.n*normal)*.4f-hit.n*normal*.4f;events.push_back({"E.bounce",f.id,f.pos});}}
            else f.pos=next;
            if(f.age>12.f&&f.age<99){f.age=99;events.push_back({"E.impact",f.id,f.pos});}
        }
    }
    std::erase_if(flying_,[](auto& f){return f.age>=99;});
    for(auto& s:wallSounds_){s.time-=dt;if(s.time<=0)events.push_back({"C.close",s.id,s.at});}
    std::erase_if(wallSounds_,[](auto& s){return s.time<=0;});
    wallTick_+=dt;const int wallTicks=int(wallTick_/.033333f);wallTick_-=wallTicks*.033333f;
    // All sections of one cast share one damage tick, preventing overlap from multiplying damage.
    std::vector<PracticePulse> wallPulses;std::vector<int> wallCasts;
    for(auto& b:burns_){
        b.time-=dt;b.elapsed+=dt;b.age+=dt;
        const auto delta=p.pos-b.pos;const float distance=b.wall?wallDistance(p.pos,b.pos,b.dir):std::hypot(delta.x,delta.y);
        const float radius=b.wall?150.f:std::clamp(120.f+b.age*200.f,120.f,kFireRadius);
        if(!b.wall&&b.cells.empty()){
            for(int y=-6;y<=6;++y)for(int x=-6;x<=6;++x){
                Vec3 cell=b.pos+Vec3{60.f*x,60.f*y,0};
                if(std::hypot(60.f*x,60.f*y)>kFireRadius)continue;
                auto ground=w.raycast(cell+Vec3{0,0,20},cell-Vec3{0,0,40},true);
                if(ground.found&&ground.n.z>.5f&&w.sees(b.pos+Vec3{0,0,20},cell+Vec3{0,0,20}))b.cells.push_back(cell+Vec3{0,0,20-60.f*ground.t});
            }
            if(b.cells.empty())b.cells.push_back(b.pos);
        }
        if(distance<=radius&&std::abs(delta.z)<250&&(b.wall||std::any_of(b.cells.begin(),b.cells.end(),[&](Vec3 c){return std::hypot(c.x-p.pos.x,c.y-p.pos.y)<65.f&&std::fabs(c.z-p.pos.z)<200.f;}))&&std::find(healCasts_.begin(),healCasts_.end(),b.cast)==healCasts_.end()){
            healCasts_.push_back(b.cast);healingTime_=kHealTime;events.push_back({"Phoenix.heal"});
        }
        if(b.wall&&wallTicks>0){
            auto hit=std::find(wallCasts.begin(),wallCasts.end(),b.cast);
            if(hit==wallCasts.end()){wallCasts.push_back(b.cast);PracticePulse pulse{PracticePulse::Fire,b.pos,{},75.f,float(wallTicks),0,"Phoenix:C"};pulse.effectRadius=kWallHeight;wallPulses.push_back(std::move(pulse));hit=std::prev(wallCasts.end());}
            auto& pulse=wallPulses[hit-wallCasts.begin()];for(int i=0;i<=8;++i)pulse.coverage.push_back(b.pos+b.dir*(kWallSection*i/8.f));
        }else if(!b.wall&&b.elapsed>=.016667f){const int ticks=int(b.elapsed/.016667f);b.elapsed-=ticks*.016667f;
            PracticePulse pulse{PracticePulse::Fire,b.pos,{},radius,float(ticks),0,"Phoenix:E"};pulse.effectRadius=200.f;
            // Do not damage through terrain bordering the patch: coverage samples keep spread local to the impact floor.
            pulse.range=65.f;for(const auto& cell:b.cells)if(std::hypot(cell.x-b.pos.x,cell.y-b.pos.y)<=radius)pulse.coverage.push_back(cell);
            if(pulse.coverage.empty())pulse.coverage.push_back(b.pos);pulses.push_back(std::move(pulse));
        }
        if(b.time<=0)events.push_back({b.wall?"C.segmentEnd":"E.close",b.id,b.pos});
    }
    for(auto& pulse:wallPulses)pulses.push_back(std::move(pulse));
    if(healingTime_>0){auto elapsed=std::min(dt,healingTime_);healingTime_-=elapsed;heal_+=elapsed/.163f;if(healingTime_<=0)events.push_back({"Phoenix.healEnd"});}
    std::erase_if(burns_,[](auto& b){return b.time<=0;});
    wasFire_=in.fire;wasAlt_=in.burst;show();
}
void Phoenix::show(){
    slots[AbilityC]={c_,1,c_>0,selected_==AbilityC};slots[AbilityQ]={q_,2,q_>0,selected_==AbilityQ};slots[AbilityE]={e_,1,e_>0,selected_==AbilityE};slots[AbilityX]={ultimate.now>=ultimate.most?1:0,1,ultimate.now>=ultimate.most||ultimate.active,ultimate.active};recharge={kills_,2};
    timer=ult_>0?Timer{ult_,10.f}:Timer{};
    walls.clear();thrown.clear();
    for(const auto& b:burns_)if(b.wall){walls.push_back({b.pos,b.pos+b.dir*kWallSection,kWallHeight});Thrown t{b.id,b.pos,b.pos,b.dir,kWallDuration-b.time};t.slot=AbilityC;t.worldAnim="wall";thrown.push_back(t);}
    for(const auto& f:flying_)thrown.push_back({f.id,f.pos,f.before,f.vel,f.age});
}
