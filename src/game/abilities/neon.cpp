#include "game/abilities/neon.h"
#include <algorithm>
#include <cmath>

namespace {
float length(Vec3 d){return std::sqrt(dot(d,d));}
Vec3 norm(Vec3 d){return d*(1.f/std::max(.0001f,length(d)));}
Vec3 flat(Vec3 d){return norm({d.x,d.y,0});}
float dec(float a,float dt){return std::max(0.f,a-dt);}
float planar(Vec3 a){return std::hypot(a.x,a.y);}
Vec3 wanted(const Command& c){const float k=std::cos(c.yaw),s=std::sin(c.yaw);return flat({c.forward*k-c.side*s,c.forward*s+c.side*k,0});}
constexpr float laneMax=4500,laneHalfWidth=175,laneRear=150,laneHeight=675,laneDelay=.4f,laneDuration=4,laneFade=2;
constexpr float boltSpeed=4125,boltGravity=.15f*2500,boltLifetime=5,boltRadius=500,boltWindup=1,boltConcuss=2.5f;
constexpr float sprintDrain=.0625f,ultDrain=.1f,regen=1.f/60.f,minimumFuel=.02f,slideDuration=.6f;
constexpr float beamCycle=.05f,beamReload=.5f;
constexpr int ultimateCost=8;
}
int Neon::visualSlot()const {
    if(cast_>0)return castSlot_;
    if(beam_&&ultimate.active)return AbilityX;
    if(sprint_||slide_>0)return AbilityE;
    return -1;
}
const char* Neon::label(size_t k)const {static const char* n[]={"FAST LANE","RELAY BOLT","HIGH GEAR","OVERDRIVE"};return k<4?n[k]:"";}
void Neon::refill(){
    c_=q_=e_=1;kills_=0;beamAmmo_=40;fuel_=1;cast_=slide_=unequip_=reload_=shotCD_=beamEquip_=concuss_=stepMark_=0;
    sprint_=beam_=firing_=wasFire_=wasAlt_=beamLocked_=false;grounded_=true;castSlot_=-1;locomotion_=-1;sprintVisualAge_=0;footLeft_=false;overdriveAge_=0;actualBeamEnd_.reset();beamTrace_.reset();visuals_.clear();
    ultimate={ultimateCost,ultimateCost,false};recharge={0,2};bolts_.clear();zones_.clear();lanes_.clear();walls.clear();thrown.clear();pulses.clear();shots.clear();events.clear();show();
}
void Neon::observeBeamHit(Vec3 origin,Vec3 end,bool wall){
    if(!beam_||!ultimate.active)return;
    if(wall)event("X.hitWorld",next_++,end);
    actualBeamEnd_=end;
    if(beamTrace_)beamTrace_->to=end;
    for(auto& v:visuals_)if(v.slot==AbilityX)v.to=end;
    (void)origin; // damage ray remains authoritative; first-person emitter is separately attached.
}
void Neon::drop(){refill();event("reset");}
void Neon::killed(bool){
    if(ultimate.active)fuel_=1;
    else ultimate.now=std::min(ultimate.most,ultimate.now+1);
    if(e_==0&&++kills_>=2){e_=1;kills_=0;event("E.ready");}
    show();
}
void Neon::stopSprint(bool cooldown){
    if(!sprint_)return;
    sprint_=false;locomotion_=-1;sprintVisualAge_=0;event("E.end");if(cooldown)unequip_=std::max(unequip_,.6f);
}
void Neon::endBeam(){
    if(firing_)event("X.stop");
    if(beam_)event("X.holster");
    firing_=beam_=false;beamEquip_=0;ultimate.active=false;event("X.end");stopSprint(false);
    unequip_=std::max(unequip_,.2f);
}
void Neon::triggerSlide(const AbilityInput& in,const Player& p){
    if(e_<=0||slide_>0||!p.onGround||planar(p.vel)<300||in.moves.forward<-.1f||
       (std::abs(in.moves.forward)+std::abs(in.moves.side)<.1f)||firing_)return;
    slideDir_=wanted(in.moves);if(planar(slideDir_)<.1f)slideDir_=flat(p.vel);
    slide_=slideDuration;if(!endless){e_=0;kills_=0;}stopSprint(false);
    event(beam_?"X.slide":"E.slide",0,p.pos);event(beam_?"X.slideOrigin":"E.slideOrigin",next_++,p.pos);
}
void Neon::push(Command& c,const Player& p,const World&,float dt)const {
    if(concuss_>0){c.top*=.5f;c.jump=false;}
    if(slide_>0&&p.onGround){
        // Camera crouch and actual capsule movement, not teleport. Curve approximates ~7 m/0.6 s.
        const float t=std::clamp(1-slide_/slideDuration,0.f,1.f), speed=1600.f-850.f*t;
        Vec3 desired=slideDir_*speed;
        c.forward=c.side=0;c.crouch=true;c.walk=false;c.jump=c.jumpHeld=false;
        c.top*=8.f; // prevent crouch velocity cap from fighting the impulse
        c.force.x+=(desired.x-p.vel.x)/std::max(dt,.001f);c.force.y+=(desired.y-p.vel.y)/std::max(dt,.001f);
        return;
    }
    if(!(sprint_||beam_))return;
    // Patch 12.09: while in air, no sprint bonus; clamp inherited extra sprint momentum.
    c.top*=p.onGround?1.35f:1.f/1.1f;
    if(!p.onGround&&planar(p.vel)>675.f){
        Vec3 d=flat(p.vel)*675.f;
        c.force.x+=(d.x-p.vel.x)/std::max(dt,.001f);c.force.y+=(d.y-p.vel.y)/std::max(dt,.001f);
    }
}
void Neon::startLane(const AbilityInput& in,const Player& p,const World& w){
    const Vec3 dir=flat(in.look),look=norm(in.look);
    if(planar(dir)<.5f)return;
    const Vec3 end=in.eye+look*(laneMax/std::max(.05f,planar(look)));
    auto hit=w.raycast(in.eye,end,true);const float reach=std::min(laneMax,planar((end-in.eye)*(hit.found?hit.t:1.f)));
    Lane lane{next_++,p.pos,dir,in.eye,reach};lanes_.push_back(std::move(lane));
    event("C.cast");event("C.fly",lanes_.back().id,in.eye);
    if(reach<laneMax-1)event("C.impact",next_++,in.eye+(end-in.eye)*hit.t);
    if(!endless)--c_;cast_=1;castSlot_=AbilityC;
}
void Neon::startBolt(const AbilityInput& in){
    Vec3 v=norm(in.look)*boltSpeed;
    bolts_.push_back({next_++,in.eye,in.eye,v});event("Q.cast");event("Q.fly",bolts_.back().id,in.eye);
    if(!endless)--q_;cast_= .7f;castSlot_=AbilityQ;
}
void Neon::updateLane(Lane& lane,const World& w,float dt){
    lane.age+=dt;
    if(!lane.opening&&lane.age>=laneDelay){
        lane.opening=true;event("C.open",lane.id,lane.origin);event("C.flyEnd",lane.id,lane.origin);
        Vec3 side{-lane.dir.y,lane.dir.x,0};
        // 125 uu authored ground sample spacing; each side follows map floor independently.
        for(int k=0;k<2;k++){
            const float sign=k?1.f:-1.f;
            for(float a=-laneRear;;a=std::min(a+125.f,lane.length)){
                Vec3 at=lane.origin+lane.dir*a+side*(sign*laneHalfWidth);
                auto floor=w.raycast(at+Vec3{0,0,300},at-Vec3{0,0,5000},true);
                if(floor.found&&floor.n.z>.4f)at.z+=300-5300*floor.t;
                lane.sides[k].push_back(at);if(a>=lane.length)break;
            }
            // Visual authored wall particle (asset has its own mesh/texture), segmented to follow terrain.
            for(size_t i=0;i<lane.sides[k].size();i+=4){
                int id=next_++;lane.fxIds.push_back(id);lane.fxState.push_back(0);
            }
        }
    }
    if(lane.opening){
        const float local=lane.age-laneDelay;
        const float head=std::min(lane.length,-laneRear+15000.f*std::max(0.f,local));
        const float tail=-laneRear+(lane.length+laneRear)*std::clamp((local-laneDuration)/laneFade,0.f,1.f);
        size_t j=0;for(const auto& side:lane.sides)for(size_t i=0;i<side.size();i+=4,++j){
            const float a=dot(side[i]-lane.origin,lane.dir);
            if(lane.fxState[j]==0&&a<=head){event("C.wall",lane.fxIds[j],side[i]);lane.fxState[j]=1;}
            if(lane.fxState[j]==1&&local>=laneDuration&&a<=tail){event("C.wallEnd",lane.fxIds[j],side[i]);lane.fxState[j]=2;}
        }
    }
    if(lane.opening&&!lane.fade&&lane.age>=laneDelay+laneDuration-1){lane.fade=true;event("C.decay",lane.id,lane.origin);}
}
void Neon::step(const AbilityInput& in,const Player& p,const World& w,float dt){
    if(ultimate.active)overdriveAge_+=dt;else overdriveAge_=0;
    const float priorBeamEquip=beamEquip_;cast_=dec(cast_,dt);unequip_=dec(unequip_,dt);beamEquip_=dec(beamEquip_,dt);if(priorBeamEquip>0&&beamEquip_<=0&&beam_)event("X.active");
    concuss_=dec(concuss_,dt);shotCD_-=dt;
    if(slide_>0){slide_=dec(slide_,dt);if(slide_==0||(!p.onGround&&grounded_)||planar(p.wall)>300){
        slide_=0;event(beam_?"X.slideEnd":"E.slideEnd");
    }}
    const bool alt=in.burst&&!wasAlt_;
    if(in.leaves&&cast_<=0&&slide_<=0){
        if(beam_){if(firing_)event("X.stop");firing_=beam_=false;event("X.holster");}
        stopSprint(false);
    }
    if(in.clicked[AbilityX]&&cast_<=0){
        if(ultimate.active&&!beam_){stopSprint(false);beam_=true;beamEquip_=.333f;event("X.reequip");}
        else if(!ultimate.active&&ultimate.now>=ultimate.most){
            if(!endless)ultimate.now=0;
            ultimate.active=true;fuel_=1;e_=1;kills_=0;beamAmmo_=40;beamLocked_=false;
            stopSprint(false);beam_=true;beamEquip_=1;shotCD_=0;reload_=0;
            event("X.equip");
        }
    }
    if(in.clicked[AbilityE]&&cast_<=0&&unequip_<=0&&!beam_&&slide_<=0){
        if(sprint_)stopSprint();
        else if(fuel_>=minimumFuel){sprint_=true;sprintVisualAge_=0;locomotion_=-1;event("E.equip");event("E.active");if(e_>0)event("E.ready");}
    }
    if(cast_<=0&&slide_<=0){if(in.clicked[AbilityC]&&c_>0)startLane(in,p,w);else if(in.clicked[AbilityQ]&&q_>0)startBolt(in);}
    if(alt&&(sprint_||beam_)&&cast_<=0)triggerSlide(in,p);
    if(ultimate.active)fuel_=std::max(0.f,fuel_-(endless?0:ultDrain*dt));
    else if(sprint_)fuel_=std::max(0.f,fuel_-(endless?0:sprintDrain*dt));
    else fuel_=std::min(1.f,fuel_+regen*dt);
    if(fuel_<=0){if(ultimate.active)endBeam();else stopSprint();}
    if(sprint_&&cast_<=0&&slide_<=0){
        sprintVisualAge_+=dt;if(sprintVisualAge_>.55f){
            const int state=!p.onGround?2:!grounded_?3:planar(p.vel)>120?1:0;
            if(state!=locomotion_){locomotion_=state;const char* n[]={"E.idle","E.run","E.jump","E.land"};event(n[state]);}
        }
    }
    if((sprint_||beam_)&&p.onGround&&planar(p.vel)>300){
        stepMark_+=planar(p.vel)*dt;
        if(stepMark_>=160){stepMark_=0;footLeft_=!footLeft_;event(beam_?(footLeft_?"X.footprint":"X.footprintR"):(footLeft_?"E.footprint":"E.footprintR"),next_++,p.pos);}
    }else stepMark_=0;
    if(beam_&&ultimate.active&&cast_<=0&&beamEquip_<=0&&in.fire&&beamAmmo_>0&&(!beamLocked_||beamAmmo_>=10)){
        if(!firing_&&beamAmmo_>=10){firing_=true;beamLocked_=false;event("X.start");event(p.onGround?"X.fire":"X.fireAir");shotCD_=0;}
        else if(firing_&&p.onGround!=grounded_)event(p.onGround?"X.fire":"X.fireAir"); // native FXC owns one active muzzle system
        while(firing_&&shotCD_<=0&&beamAmmo_>0){
            Vec3 d=norm(in.look);
            if(!p.onGround){ // actual direction jitter, not spread field (which legacy one-ray path ignores).
                const Vec3 right=flat({-d.y,d.x,0});const Vec3 up=cross(d,right);float a=float(next_++%31)*2.399963f;
                float off=.122173f*std::sqrt(float(next_%13)/13.f);
                d=norm(d+right*(std::cos(a)*off)+up*(std::sin(a)*off));
            }
            AbilityShot s;s.count=1;s.from=in.eye;s.dir=d;s.damage=18;s.headFactor=3;s.legFactor=.85f;s.firearm=3;
            shots.push_back(s);beamDir_=d;
            if(!endless)--beamAmmo_;shotCD_+=beamCycle;reload_=beamReload;
        }
        if(beamAmmo_<=0){beamLocked_=true;firing_=false;event("X.stop");event("X.empty");}
    }else {
        if(firing_){firing_=false;event("X.stop");reload_=beamReload;}
        // Ammo replenishes while active, independent of whether beam holstered.
        if(ultimate.active&&beamAmmo_<40){reload_-=dt;while(reload_<=0&&beamAmmo_<40){++beamAmmo_;reload_+=beamCycle;}}
    }
    beamTrace_.reset();if(!firing_)actualBeamEnd_.reset();
    if(firing_&&beam_&&ultimate.active){
        const Vec3 d=norm(beamDir_),right=flat({-d.y,d.x,0}),up=cross(d,right);
        const auto hit=w.raycast(in.eye,in.eye+d*10000,true);const Vec3 end=in.eye+d*(hit.found?10000*hit.t:10000.f);
        Vec3 source=in.eye+d*42+right*22-up*25;
        if(length(end-in.eye)<90)source=in.eye+d*std::max(2.f,length(end-in.eye)*.25f);
        beamTrace_=BeamVisual{source,actualBeamEnd_.value_or(end),AbilityX,0};
    }
    for(auto& b:bolts_){
        b.age+=dt;b.prev=b.pos;b.vel.z-=boltGravity*dt;const Vec3 to=b.pos+b.vel*dt;auto hit=w.raycast(b.pos,to,true);
        if(!hit.found){b.pos=to;continue;}
        b.pos=b.pos+(to-b.pos)*hit.t+hit.n*1.f;++b.impacts;
        event("Q.impact",next_++,b.pos);
        auto floor=w.raycast(b.pos+Vec3{0,0,20},b.pos-Vec3{0,0,5000},true);
        if(floor.found){Vec3 at=b.pos+Vec3{0,0,20-5020*floor.t};zones_.push_back({next_++,at,b.pos});event("Q.warn",zones_.back().id,at);}
        if(b.impacts==2){b.age=boltLifetime;event("Q.flyEnd",b.id,b.pos);}
        else b.vel=b.vel-hit.n*(2*dot(b.vel,hit.n));
    }
    for(auto& b:bolts_)if(b.age>=boltLifetime&&b.impacts<2)event("Q.flyEnd",b.id,b.pos);
    std::erase_if(bolts_,[](auto& b){return b.age>=boltLifetime;});
    for(auto& z:zones_){
        z.age+=dt;
        if(!z.burst&&z.age>=boltWindup){
            z.burst=true;event("Q.burst",z.id,z.pos);
            pulses.push_back({PracticePulse::Concuss,z.pos+Vec3{0,0,110},{},boltRadius,0,boltConcuss,"Neon:Q"});
            if(planar(p.pos-z.pos)<=boltRadius&&std::abs(p.pos.z-z.pos.z)<250)concuss_=std::max(concuss_,boltConcuss);
        }
    }
    std::erase_if(zones_,[](auto& z){return z.age>boltWindup+1.f;});
    for(auto& l:lanes_){
        updateLane(l,w,dt);
        if(l.age>=laneDelay+laneDuration+laneFade){
            for(size_t j=0;j<l.fxIds.size();++j)if(l.fxState[j]==1)event("C.wallEnd",l.fxIds[j]);event("C.close",l.id,l.origin);
        }
    }
    std::erase_if(lanes_,[](auto& l){return l.age>=laneDelay+laneDuration+laneFade;});
    grounded_=p.onGround;wasFire_=in.fire;wasAlt_=in.burst;show();
}
void Neon::show(){
    slots[AbilityC]={c_,1,c_>0,cast_>0&&castSlot_==AbilityC};
    slots[AbilityQ]={q_,1,q_>0,cast_>0&&castSlot_==AbilityQ};
    slots[AbilityE]={e_,1,fuel_>=minimumFuel||sprint_,sprint_||slide_>0};
    slots[AbilityX]={ultimate.now>=ultimate.most?1:0,1,ultimate.active||ultimate.now>=ultimate.most,beam_};
    recharge={kills_,2};timer={fuel_,1};ammo=beam_?beamAmmo_:-1;magazine=beam_?40:0;
    walls.clear();thrown.clear();visuals_.clear();
    if(beamTrace_)visuals_.push_back(*beamTrace_);
    for(const auto& z:zones_)if(!z.burst&&length(z.impact-z.pos)>12)visuals_.push_back({z.impact,z.pos,AbilityQ,z.age});
    for(const auto& b:bolts_){Thrown t{b.id,b.pos,b.prev,b.vel,b.age};t.slot=AbilityQ;thrown.push_back(t);}
    for(const auto& z:zones_){Thrown t{z.id,z.pos,z.pos,{0,0,1},z.age};t.slot=AbilityQ;thrown.push_back(t);}
    for(const auto& l:lanes_){
        if(!l.opening){Vec3 pos=l.eye+l.dir*std::min(l.length,l.length*l.age/laneDelay);Thrown t{l.id,pos,pos,l.dir,l.age};t.slot=AbilityC;thrown.push_back(t);continue;}
        // Authored walls dissolve from starting end, not simultaneously.
        const float local=l.age-laneDelay;
        const float head=std::min(l.length,-laneRear+15000.f*std::max(0.f,local));
        const float tail=-laneRear+(l.length+laneRear)*std::clamp((local-laneDuration)/laneFade,0.f,1.f);
        for(const auto& side:l.sides)for(size_t i=1;i<side.size();++i){
            const float a=dot(side[i-1]-l.origin,l.dir),b=dot(side[i]-l.origin,l.dir);
            if(b>head||b<=tail||std::abs(side[i].z-side[i-1].z)>800)continue;
            Vec3 start=side[i-1];if(a<tail&&b>a)start=start+(side[i]-start)*((tail-a)/(b-a));
            walls.push_back({start,side[i],laneHeight});
        }
        // Particle attachment can resolve direction from thrown ID. Each visual cell is world-positioned.
        size_t j=0;for(const auto& side:l.sides)for(size_t i=0;i<side.size();i+=4){
            if(j>=l.fxIds.size())break;
            const size_t k=j++;if(l.fxState[k]!=1)continue;Thrown t{l.fxIds[k],side[i],side[i],l.dir,l.age};
            t.slot=AbilityC;thrown.push_back(t);
        }
    }
}

