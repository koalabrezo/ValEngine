#include "game/abilities/deadlock.h"
#include <algorithm>
#include <cmath>
namespace{float len(Vec3 d){return std::sqrt(dot(d,d));}Vec3 unit(Vec3 d){return d*(1.f/std::max(.001f,len(d)));}float tick(float a,float b){return std::max(0.f,a-b);}const char* ev(int k,const char* part){static std::string n;n=std::string(1,"CQEX"[k])+"."+part;return n.c_str();}}
const char* Deadlock::label(size_t k)const{static const char* n[]={"GRAVNET","SONIC SENSOR","BARRIER MESH","ANNIHILATION"};return k<4?n[k]:"";}
void Deadlock::refill(){selected_=castSlot_=-1;c_=e_=1;q_=2;equip_=cast_=cRecharge_=0;wasFire_=wasAlt_=previewVisual_=false;flying_.clear();netPatches_.clear();netted_.clear();nettedLast_.clear();sensors_.clear();barriers_.clear();captured_.reset();preview_.reset();enemies_.clear();previous_.clear();noisy_.clear();events.clear();pulses.clear();ultimate={7,7,false};show();}
void Deadlock::drop(){refill();events.push_back({"reset"});}
void Deadlock::killed(bool){ultimate.now=std::min(ultimate.now+1,ultimate.most);show();}
void Deadlock::cancel(){if(selected_>=0)events.push_back({ev(selected_,"cancel")});selected_=-1;equip_=0;preview_.reset();}
void Deadlock::after(int k,float t){selected_=-1;castSlot_=k;cast_=t;preview_.reset();}
void Deadlock::select(int k){if(selected_==k||cast_>0||(k==AbilityC&&c_<=0)||(k==AbilityQ&&q_<=0)||(k==AbilityE&&e_<=0)||(k==AbilityX&&(ultimate.now<ultimate.most||captured_)))return;cancel();selected_=k;equip_=k==AbilityX?1.1f:.8f;events.push_back({ev(k,"equip")});}
std::vector<UtilityTargetInfo> Deadlock::utilityTargets()const{std::vector<UtilityTargetInfo> r;for(const auto&s:sensors_)r.push_back({s.id,s.pos,24,150});for(const auto&b:barriers_){r.push_back({b.id,b.origin+Vec3{0,0,45},50});for(size_t j=0;j<b.sides.size();j++)if(b.nodeHp[j]>0)r.push_back({b.sides[j].id,b.sides[j].center+b.sides[j].along*b.sides[j].halfLength+Vec3{0,0,25},30});}if(captured_)r.push_back({captured_->id,captured_->pos,70});return r;}
void Deadlock::hurtUtility(int id,float hit){for(auto&s:sensors_)if(s.id==id)s.hp-=hit;for(auto&b:barriers_){if(b.id==id)b.hp-=hit;else for(size_t j=0;j<b.sides.size();j++)if(id==b.sides[j].id)b.nodeHp[j]-=hit;}if(captured_&&captured_->id==id)captured_->hp-=hit;}
void Deadlock::net(const Flight& f){events.push_back({"C.burst",f.id,f.pos});netPatches_.push_back({f.id,f.pos});}
void Deadlock::barrier(const Flight& f,const World& w){Barrier b{f.id,f.pos};const Vec3 forward=unit(Vec3{f.vel.x,f.vel.y,0});b.direction=forward;for(int i=0;i<4;i++){float rad=(i+.5f)*1.5707963f;Vec3 d{forward.x*std::cos(rad)-forward.y*std::sin(rad),forward.x*std::sin(rad)+forward.y*std::cos(rad),0};Vec3 p=f.pos+Vec3{0,0,45};auto h=w.raycast(p,p+d*1000,true);float reach=h.found?1000*h.t:1000;if(reach<75)continue;World::SolidWall wall;wall.id=f.id*10+i+1;wall.center=f.pos+d*(reach*.5f);wall.along=d;wall.halfLength=reach*.5f;wall.halfWidth=15;wall.height=300;wall.bullets=false;b.sides.push_back(wall);b.nodeHp.push_back(320);}if(!b.sides.empty()){events.push_back({"E.spawn",b.id,b.origin});barriers_.push_back(std::move(b));}}
void Deadlock::step(const AbilityInput& in,const Player& p,const World& w,float dt){
 equip_=tick(equip_,dt);cast_=tick(cast_,dt);if(cRecharge_>0){cRecharge_=tick(cRecharge_,dt);if(cRecharge_<=0)c_=1;}const bool fire=in.fire&&!wasFire_,alt=in.burst&&!wasAlt_;if(in.leaves)cancel();for(int j=0;j<4;j++)if(in.clicked[j])select(j);
 preview_.reset();if(selected_==AbilityQ){Vec3 dir=unit(in.look);auto h=w.raycast(in.eye,in.eye+dir*1400,true);if(h.found&&std::abs(h.n.z)<.25f&&std::abs((in.eye+dir*(1400*h.t)).z-in.eye.z)<=450.f){preview_=in.eye+dir*(1400*h.t)+h.n*5;previewNormal_=h.n;}}
 if(in.useClicked){auto i=std::find_if(sensors_.begin(),sensors_.end(),[&](const Sensor&s){Vec3 d=s.pos-in.eye;return len(d)<2700&&dot(unit(d),unit(in.look))>.94f;});if(i!=sensors_.end()){events.push_back({"Q.destroy",i->id,i->pos});sensors_.erase(i);q_=std::min(2,q_+1);}}
 if(selected_>=0&&equip_<=0&&(fire||(alt&&selected_==AbilityC))){
  int k=selected_,id=100*next_++;Vec3 dir=unit(in.look);
  if(k==AbilityQ){if(preview_){sensors_.push_back({id,*preview_,previewNormal_});events.push_back({"Q.throw"});events.push_back({"Q.place",id,*preview_});if(!endless)--q_;after(k,.5f);}}
  else {float speed=k==AbilityX?8250:k==AbilityC?(alt?1050:2250):2000;Vec3 vel=dir*speed;if(k!=AbilityX)vel.z+=alt?100:150;flying_.push_back({id,k,in.eye,in.eye,vel,in.eye});events.push_back({ev(k,k==AbilityX?"fire":alt?"under":"throw")});events.push_back({ev(k,"fly"),id,in.eye});if(!endless){if(k==AbilityC){--c_;cRecharge_=50.f;}else if(k==AbilityE)--e_;else ultimate.now=0;}if(k==AbilityX)ultimate.active=true;after(k,.7f);}
 }
 for(auto& f:flying_){f.age+=dt;f.prev=f.pos;if(f.slot!=AbilityX)f.vel.z-=980*.45f*dt;Vec3 to=f.pos+f.vel*dt;auto hit=w.raycast(f.pos,to,true);float d=len(to-f.pos);if(f.slot!=AbilityX)f.travel+=d;if(f.slot==AbilityX){
    const float remaining=std::max(0.f,4000.f-f.travel);if(d>remaining){to=f.pos+unit(f.vel)*remaining;hit=w.raycast(f.pos,to,true);}
    Vec3 end=hit.found?f.pos+(to-f.pos)*hit.t:to;const float segment=len(end-f.pos);f.travel+=segment;
    const bool bounce=hit.found&&f.bounce==0&&f.travel>=50&&f.travel<4000;
    const bool stop=!bounce&&(hit.found||f.travel>=3999.9f);
    auto best=enemies_.end();float nearest=1e9f;
    for(auto it=enemies_.begin();it!=enemies_.end();++it){Vec3 target=*it+Vec3{0,0,100},seg=end-f.pos;
       float t=std::clamp(dot(target-f.pos,seg)/std::max(1.f,dot(seg,seg)),0.f,1.f);
       float dist=len(target-(f.pos+seg*t));float score=t*segment;
       if(dist<=150&&score<nearest&&w.sees(f.pos,target)){best=it;nearest=score;}
    }
    if(best==enemies_.end()&&stop)for(auto it=enemies_.begin();it!=enemies_.end();++it){const Vec3 target=*it+Vec3{0,0,100};const float dist=len(target-end);if(dist<650&&dist<nearest&&w.sees(end+unit(f.pos-end)*3,target)){best=it;nearest=dist;}}
    if(best!=enemies_.end()){
       captured_=Captured{f.id,*best+Vec3{0,0,100},f.origin};if(f.corner)captured_->corner=*f.corner;
       events.push_back({"X.hit",f.id,captured_->pos});events.push_back({"X.capture",f.id,captured_->pos});
       PracticePulse q{PracticePulse::CableCapture,captured_->pos,captured_->corner.value_or(f.origin),85,0,10.5f,"Deadlock:X"};pulses.push_back(q);f.age=99;
    }else if(bounce){++f.bounce;f.corner=end+hit.n*4;f.pos=*f.corner;f.vel=f.vel-hit.n*(2*dot(f.vel,hit.n));events.push_back({"X.bounce",f.id,end});}
    else if(stop){events.push_back({"X.miss",f.id,end});f.age=99;ultimate.active=false;}else f.pos=end;
  }else if(hit.found){f.pos=f.pos+(to-f.pos)*hit.t+hit.n*3;if(hit.n.z>.7f){if(f.slot==AbilityC)net(f);else barrier(f,w);f.age=99;}else f.vel=(f.vel-hit.n*(2*dot(f.vel,hit.n)))*.55f;}else f.pos=to;
 }
 std::erase_if(flying_,[](const Flight& f){return f.age>8;});
 // Native Patch_Cable_4_NetToss catches after .10s (brief .05s window), then
 // persists as landing visual for 3s. Buff duration itself is Infinite until removed.
 for(auto& n:netPatches_){n.age+=dt;if(!n.caught&&n.age>=.10f){n.caught=true;pulses.push_back({PracticePulse::CableNet,n.pos,{},650,0,1,"Deadlock:C"});}}
 std::erase_if(netPatches_,[](const NetPatch& n){return n.age>=3.f;});
 // Attached 3P net particles and its looping sound follow the host's actual netted bot.
 for(const auto& n:netted_)if(std::none_of(nettedLast_.begin(),nettedLast_.end(),[&](const auto& old){return old.id==n.id;}))events.push_back({"C.snared",900000+n.id,n.pos});
 for(const auto& old:nettedLast_)if(std::none_of(netted_.begin(),netted_.end(),[&](const auto& n){return n.id==old.id;}))events.push_back({"C.snaredEnd",900000+old.id,old.pos});
 nettedLast_=netted_;
 for(auto& s:sensors_){
    s.age+=dt;
    if(s.hp<=0){events.push_back({"Q.destroy",s.id,s.pos});continue;}
    if(s.warning<0&&s.age>1){
       for(size_t i=0;i<enemies_.size();i++){
          const Vec3 eye=enemies_[i]+Vec3{0,0,100},d=eye-s.pos;
          const float along=dot(d,s.normal),side=d.x*s.normal.y-d.y*s.normal.x;
          bool moving=std::any_of(noisy_.begin(),noisy_.end(),[&](Vec3 pos){return len(pos-enemies_[i])<35;});
          if(moving&&along>=0&&along<=900&&std::abs(side)<=400&&std::abs(d.z)<=100&&w.sees(s.pos+s.normal*10,eye)){
             s.warning=.5f;events.push_back({"Q.warn",s.id,s.pos});break;}
       }
    }else if(s.warning>=0){
       s.warning-=dt;if(!s.fired&&s.warning<=.15f){s.fired=true;PracticePulse q{PracticePulse::Concuss,s.pos,s.normal,900,0,2.5f,"Deadlock:Q"};q.innerRange=400;q.effectRadius=100;pulses.push_back(q);events.push_back({"Q.burst",s.id,s.pos});}
       if(s.warning<=0)s.hp=0;
    }
 }
 std::erase_if(sensors_,[](const Sensor&s){return s.hp<=0;});previous_=enemies_;
 for(auto&b:barriers_){float old=b.age;b.age+=dt;if(old<3&&b.age>=3){for(auto& n:b.nodeHp)n=std::min(480.f,n+160);events.push_back({"E.fortify",b.id,b.origin});}if(b.hp<=0||b.age>=30)events.push_back({"E.destroy",b.id,b.origin});}
 std::erase_if(barriers_,[](const Barrier& b){return b.hp<=0||b.age>=30;});
 if(captured_){
    captured_->age+=dt;
    if(captured_->hp<=0){events.push_back({"X.break",captured_->id,captured_->pos});pulses.push_back({PracticePulse::CableRelease,captured_->pos,{},200,0,0,"Deadlock:X"});captured_.reset();ultimate.active=false;}
    else{
       auto& c=*captured_;Vec3 target=c.corner.value_or(c.origin),d=target-c.pos;float dist=len(d);
       if(c.age>.45f&&dist>10)c.pos=c.pos+unit(d)*std::min(dist,850.f*dt);
       if(c.corner&&dist<=100){c.corner.reset();pulses.push_back({PracticePulse::CableCapture,c.pos,c.origin,-1,0,10.5f,"Deadlock:X"});}
       else if((!c.corner&&dist<=100)||c.age>=10){pulses.push_back({PracticePulse::CableExecute,c.pos,{},160,500,0,"Deadlock:X"});events.push_back({"X.kill",c.id,c.pos});captured_.reset();ultimate.active=false;}
    }
 }
 if(preview_.has_value()!=previewVisual_){
     if(preview_)events.push_back({"Q.preview",991,*preview_});
     else events.push_back({"Q.previewEnd",991});
     previewVisual_=preview_.has_value();
 }
 wasFire_=in.fire;wasAlt_=in.burst;show();
}
void Deadlock::show(){slots[AbilityC]={c_,1,c_>0,selected_==AbilityC};slots[AbilityQ]={q_,2,q_>0,selected_==AbilityQ};slots[AbilityE]={e_,1,e_>0,selected_==AbilityE};slots[AbilityX]={ultimate.now>=ultimate.most?1:0,1,ultimate.now>=ultimate.most||ultimate.active,selected_==AbilityX};timer=captured_?Timer{10-captured_->age,10}:Timer{};thrown.clear();solidWalls.clear();wires.clear();for(const auto& f:flying_)if(f.slot!=AbilityX){Thrown t{f.id,f.pos,f.prev,f.vel,f.age};t.slot=f.slot;if(f.slot==AbilityE){t.slot=-1;t.worldAnim="cable.flight";}thrown.push_back(t);}else{Thrown tracer{f.id,f.pos,f.prev,f.vel,f.age};tracer.slot=-1;tracer.worldAnim="cable.flightX";thrown.push_back(tracer);if(f.corner){wires.push_back({-f.id,f.origin,*f.corner});wires.push_back({-f.id-1,*f.corner,f.pos});}else wires.push_back({-f.id,f.origin,f.pos});}for(const auto& n:netted_){Thrown t{900000+n.id,n.pos,n.pos,{1,0,0}};t.slot=-1;t.worldAnim="cable.snared";thrown.push_back(t);}for(const auto& s:sensors_){Thrown t{s.id,s.pos,s.pos,s.normal,s.age};t.slot=AbilityQ;thrown.push_back(t);}if(preview_){Thrown t{991,*preview_,*preview_,previewNormal_};t.slot=AbilityQ;t.worldAnim="world.preview";thrown.push_back(t);}for(const auto& b:barriers_){
        Thrown root{b.id,b.origin,b.origin,b.direction,b.age};root.slot=-1;root.worldAnim="cable.root";root.worldScale=2.f;thrown.push_back(root);
        // PS_Cable_E_Core: Node (authored PointTwist mesh, scale .975/.975/1, attached to root).
                // Root actor origin is +47 above the disc (native disc component Z=-47).
        // PointTwist bounds extend -44.061 below origin: placing it at ground cuts the orb in half.
        const Vec3 coreAt=b.origin+Vec3{0,0,47};
        Thrown core{b.id+2,coreAt,coreAt,b.direction,b.age};
        core.slot=AbilityE;core.worldAnim="cable.core";core.worldStretch={.975f,.975f,1.f};thrown.push_back(core);
        for(size_t i=0;i<b.sides.size();i++)if(b.nodeHp[i]>0){
            const auto& wall=b.sides[i];solidWalls.push_back(wall);
            const Vec3 endpoint=wall.center+wall.along*std::max(0.f,wall.halfLength-12.f)+Vec3{0,0,25};
            Thrown node{wall.id,endpoint,endpoint,wall.along,b.age};node.slot=AbilityE;node.worldAnim="cable.node";node.worldScale=.530892f;thrown.push_back(node);
        }
    }if(captured_){Thrown t{captured_->id,captured_->pos,captured_->pos,unit(captured_->origin-captured_->pos),captured_->age};t.slot=AbilityX;/* Native GameObject_FishingHook_CageSphere.SkeletalMesh relative Z = -160; keep physical center/tether unmodified. */t.worldOffset=-160.f;t.worldAnim=captured_->age<.45f?"world.capture":"world.struggle";if(captured_->age>=.45f)t.age-=.45f;thrown.push_back(t);if(captured_->corner){wires.push_back({captured_->id,captured_->pos,*captured_->corner});wires.push_back({captured_->id+1,*captured_->corner,captured_->origin});}else wires.push_back({captured_->id,captured_->pos,captured_->origin});}}