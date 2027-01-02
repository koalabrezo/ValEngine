#include "game/abilities/veto.h"
#include <algorithm>
#include <cmath>
#include <utility>
namespace{
float len(Vec3 a){return std::sqrt(dot(a,a));}Vec3 unit(Vec3 a){return a*(1.f/std::max(.0001f,len(a)));}float flat(Vec3 a){return std::hypot(a.x,a.y);}
float tick(float a,float dt){return std::max(0.f,a-dt);}
constexpr float cRange=3000,cPlace=2000,cArm=.75f,cDeparture=1,cArrival=.8f;
constexpr float qRadius=658,qDetect=900,qArm=1.5f,qWindup=.5f,qLife=4.5f,qDecay=75;
constexpr float ePlace=700,eFly=.35f,eArm=.5f,eActivation=.5f,eRadius=1800,eLife=9,eCooldown=45,eRecallCD=20;
constexpr float eTick=.125f,eInitial=80,eDamage=100,eSwitch=.2f,xChannel=1,xHeal=40;
}
const char* Veto::label(size_t k)const{static const char* n[]={"CROSSCUT","CHOKEHOLD","INTERCEPTOR","EVOLUTION"};return k<4?n[k]:"";}
std::string Veto::hint()const{if(selected_==AbilityC||selected_==AbilityE)return preview_?"FIRE TO PLACE":"INVALID PLACEMENT";if(selected_==AbilityQ)return "FIRE TO THROW | ALT FIRE FOR UNDERHAND";return {};}
void Veto::event(const char* n,int id,Vec3 v){events.push_back({n,id,v});}
void Veto::refill(){selected_=castSlot_=-1;chargeC_=2;chargeQ_=1;tpId_=mainTarget_=-1;equip_=cast_=tpWindup_=xWindup_=eCD_=healDelay_=healing_=immuneAudio_=hitCD_=switchCD_=0;health_=100;buyPhase_=wasFire_=wasAlt_=healingActive_=interceptorActivationCast_=qRecallCommit_=false;eCDTotal_=eCooldown;anchors_.clear();projectiles_.clear();bound_.clear();intercepted_.clear();tetherIds_.clear();zaps_.clear();trap_.reset();interceptor_.reset();preview_.reset();teleport_.reset();hostile_.clear();intercepts_.clear();events.clear();pulses.clear();wires.clear();ultimate={7,7,false};show();}
void Veto::drop(){refill();event("reset");}
void Veto::killed(bool){if(!ultimate.active)ultimate.now=std::min(ultimate.most,ultimate.now+1);show();}
void Veto::push(Command& c,const Player&,const World&,float)const{if(tpWindup_>0){c.forward=c.side=0;c.jump=c.jumpHeld=false;}}
std::optional<Vec3> Veto::takeTeleport(){return std::exchange(teleport_,{});}
float Veto::takeHealing(){return std::exchange(healing_,0.f);}
bool Veto::blockHostileUtilityDamage(){if(!ultimate.active)return false;if(immuneAudio_<=0){event("X.immune");immuneAudio_=.75f;}return true;}
std::vector<Veto::Interception> Veto::takeInterceptions(){return std::exchange(intercepts_,{});}
void Veto::observeHostileUtility(const std::vector<HostileUtility>& u){hostile_=u;std::erase_if(intercepted_,[&](int id){return std::none_of(u.begin(),u.end(),[&](const HostileUtility& h){return h.id==id;});});}
std::vector<Veto::MapMark> Veto::visualMap()const{std::vector<MapMark> out;for(auto& a:anchors_)out.push_back({AbilityC,a.pos,cRange,a.armed});if(trap_)out.push_back({AbilityQ,trap_->pos,qRadius,trap_->active});if(interceptor_)out.push_back({AbilityE,interceptor_->pos,eRadius,interceptor_->active});if(preview_)out.push_back({selected_,*preview_,selected_==AbilityC?cRange:eRadius,false});return out;}
void Veto::cancel(){if(preview_&&(selected_==AbilityC||selected_==AbilityE))event(selected_==AbilityC?"C.previewEnd":"E.previewEnd",900002,*preview_);if(selected_>=0){static const char* n[]={"C.cancel","Q.cancel","E.cancel","X.cancel"};event(n[selected_]);}selected_=-1;equip_=0;preview_.reset();}
void Veto::select(int k){if(k==selected_){cancel();return;}if(cast_>0||tpWindup_>0||xWindup_>0)return;if(k==AbilityC&&(chargeC_<=0||anchors_.size()>=2))return;if(k==AbilityQ&&(chargeQ_<=0||trap_||!projectiles_.empty()))return;if(k==AbilityE&&(eCD_>0||interceptor_))return;cancel();selected_=k;equip_=.8f;static const char* n[]={"C.equip","Q.equip","E.equip"};event(n[k]);}
void Veto::after(int k,float sec){interceptorActivationCast_=qRecallCommit_=false;if(preview_&&(selected_==AbilityC||selected_==AbilityE))event(selected_==AbilityC?"C.previewEnd":"E.previewEnd",900002,*preview_);selected_=-1;castSlot_=k;cast_=sec;equip_=0;preview_.reset();}
std::optional<Vec3> Veto::placement(const AbilityInput& in,const Player& p,const World& w,int k)const{
    const Vec3 dir=unit(in.look);if(k==AbilityC){const Vec3 to=in.eye+dir*cPlace;auto h=w.raycast(in.eye,to,true);if(!h.found||h.n.z<.55f)return {};Vec3 at=in.eye+(to-in.eye)*h.t+Vec3{0,0,1};if(w.deeper(at+Vec3{0,0,2},42,196).background>4)return {};if(flat(at-p.pos)>cPlace||std::any_of(anchors_.begin(),anchors_.end(),[&](const Device& a){return len(a.pos-at)<100;}))return {};return at;}
    // The interceptor floats at a projected fixed distance, not a fabricated ground trap.
    const Vec3 to=in.eye+dir*ePlace;auto h=w.raycast(in.eye,to,true);float range=h.found?std::max(0.f,ePlace*h.t-45.f):ePlace;
    for(;range>=80;range-=15){Vec3 at=in.eye+dir*range;if(w.deeper(at-Vec3{0,0,42},42,84).background<3)return at;}
    return {};
}
std::vector<UtilityTargetInfo> Veto::utilityTargets()const{std::vector<UtilityTargetInfo> t;for(const auto& a:anchors_)if(a.hp>0)t.push_back({a.id,a.pos+Vec3{0,0,40},35});for(const auto& p:projectiles_)t.push_back({p.id,p.pos,25});if(trap_&&trap_->hp>0&&!trap_->active)t.push_back({trap_->id,trap_->pos+Vec3{0,0,30},30,trap_->armed?qDetect:1e9f});if(interceptor_&&interceptor_->hp>0)t.push_back({interceptor_->id,interceptor_->pos,42});return t;}
void Veto::hurtUtility(int id,float damage){for(auto& a:anchors_)if(a.id==id){a.hp-=damage;if(a.hp<=0){event("C.destroy",a.id,a.pos);if(tpId_==id){tpId_=-1;tpWindup_=0;}}}std::erase_if(anchors_,[](const Device& d){return d.hp<=0;});for(auto& p:projectiles_)if(p.id==id){p.age=99;event("Q.destroy",id,p.pos);}std::erase_if(projectiles_,[](auto& p){return p.age>=99;});if(trap_&&trap_->id==id&&!trap_->active){trap_->hp-=damage;if(trap_->hp<=0){event("Q.destroy",id,trap_->pos);trap_.reset();}}if(interceptor_&&interceptor_->id==id){interceptor_->hp-=damage;if(interceptor_->hp<=0){event("E.destroy",id,interceptor_->pos);event("E.activeEnd");interceptor_.reset();eCD_=endless?0:eCooldown;eCDTotal_=eCooldown;}}show();}
void Veto::interact(const AbilityInput& in,const Player& p,const World& w){
    // Aim-based usable: Crosscut teleport need not require visibility through world; recall still needs direct aim.
    int best=-1;float score=.975f;for(const auto& a:anchors_){Vec3 d=a.pos+Vec3{0,0,35}-in.eye;float s=dot(unit(d),unit(in.look));if(s>score&&(buyPhase_||a.armed)&&(buyPhase_?(len(a.pos-p.pos)<=1400&&w.sees(in.eye,a.pos+Vec3{0,0,35})):flat(a.pos-p.pos)<=cRange)){best=a.id;score=s;}}
    if(trap_&&buyPhase_&&!trap_->active){Vec3 d=trap_->pos+Vec3{0,0,30}-in.eye;float s=dot(unit(d),unit(in.look));if(s>score){best=trap_->id;score=s;}}
    if(interceptor_&&!interceptor_->active){Vec3 d=interceptor_->pos-in.eye;float s=dot(unit(d),unit(in.look));if(s>score){best=interceptor_->id;score=s;}}
    if(best<0)return;
    if(interceptor_&&best==interceptor_->id){event("E.recall",best,interceptor_->pos);interceptor_.reset();eCD_=buyPhase_||endless?0:eRecallCD;eCDTotal_=eRecallCD;after(AbilityE,.5f);return;}
    if(trap_&&best==trap_->id){event("Q.recall",best,trap_->pos);trap_.reset();chargeQ_=1;/* Native recall has .5s start + .5s commit; both prevent unequip. */after(AbilityQ,1.f);qRecallCommit_=true;return;}
    for(auto& a:anchors_)if(a.id==best){if(buyPhase_){a.hp=0;chargeC_=std::min(2,chargeC_+1);event("C.recall",a.id,a.pos);/* Native TimedState_RecallTrap=.75s. */after(AbilityC,.75f);}else if(w.deeper(a.pos+Vec3{0,0,1},42,196).background<4){cancel();tpId_=a.id;tpWindup_=cDeparture;event("C.depart",0,p.pos);event("C.departWorld",next_++,p.pos);event("C.telegraph",a.id,a.pos);after(AbilityC,cDeparture);}break;}
    std::erase_if(anchors_,[](const Device& a){return a.hp<=0;});
}
void Veto::cast(const AbilityInput& in,const Player& p,const World&,bool alt){
    if(selected_==AbilityC&&preview_){int id=next_++;anchors_.push_back({id,*preview_});event("C.cast");event("C.land",id,*preview_);if(!endless)--chargeC_;after(AbilityC,.5f);}
    else if(selected_==AbilityQ){int id=next_++;Vec3 v=unit(in.look)*(alt?700.f:2000.f)+p.vel;projectiles_.push_back({id,in.eye,in.eye,v});event(alt?"Q.under":"Q.cast");event("Q.fly",id,in.eye);if(!endless)--chargeQ_;after(AbilityQ,.5f);}
    else if(selected_==AbilityE&&preview_){int id=next_++;interceptor_=Interceptor{id,in.eye,*preview_,unit(*preview_-in.eye)};event("E.cast");event("E.fly",id,in.eye);after(AbilityE,.7f);}
}
void Veto::updateIntercept(const World& w,float dt){
    if(!interceptor_||!interceptor_->active||interceptor_->activeAge<eActivation)return;
    auto& e=*interceptor_;hitCD_=tick(hitCD_,dt);switchCD_=tick(switchCD_,dt);
    auto valid=[&](const HostileUtility& h){return !intercepted_.contains(h.id)&&h.visible&&!h.weapon&&(h.shootable||h.bouncesOnPlayer)&&len(h.pos-e.pos)<=eRadius&&w.sees(e.pos,h.pos);};
    // Stateless projectiles without an HP pool are destroyed in parallel with the beam.
    for(const auto& h:hostile_)if(valid(h)&&h.hitpoints<=0&&std::none_of(intercepts_.begin(),intercepts_.end(),[&](const Interception& i){return i.id==h.id;})){intercepts_.push_back({h.id,0,true});intercepted_.insert(h.id);int id=next_++;zaps_.push_back({id,e.pos,h.pos,.20f});wires.push_back({id,e.pos,h.pos});event("E.zap",id,h.pos);event("E.utilDestroyed",next_++,h.pos);}
    bool newly=false;const HostileUtility* target=nullptr;for(const auto& h:hostile_)if(h.id==mainTarget_&&h.hitpoints>0&&valid(h)){target=&h;break;}
    if(!target&&mainTarget_!=-1){event("E.beamEnd",e.id);mainTarget_=-1;switchCD_=eSwitch;}
    if(!target&&switchCD_<=0){float best=eRadius+1;for(const auto& h:hostile_)if(h.hitpoints>0&&valid(h)&&len(h.pos-e.pos)<best){best=len(h.pos-e.pos);target=&h;}if(target){mainTarget_=target->id;hitCD_=0;newly=true;event("E.beam",e.id,target->pos);}}
    if(target&&hitCD_<=0){float damage=newly?eInitial:eDamage;const bool destroyed=damage>=target->hitpoints;intercepts_.push_back({target->id,damage,destroyed});event("E.hit",e.id,target->pos);if(destroyed){intercepted_.insert(target->id);event("E.utilDestroyed",next_++,target->pos);}hitCD_=eTick;}
    if(target)wires.push_back({e.id,e.pos,target->pos});
}
void Veto::step(const AbilityInput& in,const Player& p,const World& w,float dt){
    equip_=tick(equip_,dt);cast_=tick(cast_,dt);if(qRecallCommit_&&cast_<=.5f){qRecallCommit_=false;event("Q.recallCommit");}eCD_=tick(eCD_,dt);healDelay_=tick(healDelay_,dt);immuneAudio_=tick(immuneAudio_,dt);wires.clear();for(auto& z:zaps_){z.life-=dt;if(z.life>0)wires.push_back({z.id,z.from,z.to});else event("E.zapEnd",z.id);}std::erase_if(zaps_,[](const Zap& z){return z.life<=0;});
    if(tpWindup_>0){tpWindup_=tick(tpWindup_,dt);if(tpWindup_<=0){auto it=std::find_if(anchors_.begin(),anchors_.end(),[&](const Device& a){return a.id==tpId_;});if(it!=anchors_.end()&&w.deeper(it->pos+Vec3{0,0,2},42,196).background<4&&std::none_of(enemies_.begin(),enemies_.end(),[&](Vec3 pos){return std::abs(pos.z-it->pos.z)<190&&flat(pos-it->pos)<85;})){teleport_=it->pos;event("C.arrive",it->id,it->pos);anchors_.erase(it);after(AbilityC,cArrival);}tpId_=-1;}}
    if(xWindup_>0){xWindup_=tick(xWindup_,dt);if(xWindup_<=0){ultimate.active=true;healDelay_=0;event("X.active");}}
    if(ultimate.active){if(health_<100&&healDelay_<=0){if(!healingActive_){event("X.heal");healingActive_=true;}healing_+=std::min(100-health_,xHeal*dt);}else if(healingActive_){healingActive_=false;event("X.healEnd");}}
    if(in.leaves&&tpWindup_<=0&&xWindup_<=0)cancel();
    if(in.useClicked&&cast_<=0&&tpWindup_<=0&&xWindup_<=0)interact(in,p,w);
    if(cast_<=0&&tpWindup_<=0&&xWindup_<=0){
        if(in.clicked[AbilityX]&&!ultimate.active&&!buyPhase_&&ultimate.now>=ultimate.most){cancel();xWindup_=xChannel;if(!endless)ultimate.now=0;event("X.cast");after(AbilityX,xChannel);}
        else if(in.clicked[AbilityE]&&interceptor_&&interceptor_->armed&&!interceptor_->active){interceptor_->active=true;interceptor_->activeAge=0;mainTarget_=-1;hitCD_=switchCD_=0;event("E.activate",interceptor_->id,interceptor_->pos);event("E.active",0);/* Native UnequipDelay_Activate: .5 sec PreventUnequip + Instant EquipSpeed. */cancel();after(AbilityE,eActivation);interceptorActivationCast_=true;}
        else for(int k=0;k<3;++k)if(in.clicked[k])select(k);
        if(selected_==AbilityC||selected_==AbilityE){auto newPreview=placement(in,p,w,selected_);if(bool(newPreview)!=bool(preview_)){event(newPreview?(selected_==AbilityC?"C.preview":"E.preview"):(selected_==AbilityC?"C.previewEnd":"E.previewEnd"),900002,newPreview.value_or(preview_.value_or(Vec3{})));}preview_=newPreview;}
        bool fire=in.fire&&!wasFire_,alt=in.burst&&!wasAlt_;if(selected_>=0&&equip_<=0&&(fire||(alt&&selected_==AbilityQ)))cast(in,p,w,alt);
    }
    for(auto& a:anchors_){a.age+=dt;if(!a.armed&&a.age>=cArm){a.armed=true;event("C.arm",a.id,a.pos);}}
    for(auto& f:projectiles_){f.age+=dt;f.prev=f.pos;f.vel.z-=980.f*dt;Vec3 to=f.pos+f.vel*dt;auto h=w.raycast(f.pos,to,true);if(h.found){f.pos=f.pos+(to-f.pos)*h.t+h.n*2;if(h.n.z>.55f){if(!trap_){trap_=Device{f.id,f.pos};event("Q.land",f.id,f.pos);}f.age=99;}else{f.vel=(f.vel-h.n*(2*dot(h.n,f.vel)))*.45f;event("Q.bounce",next_++,f.pos);}}else f.pos=to;if(f.age>=6&&f.age<99){event("Q.destroy",f.id,f.pos);f.age=99;}}
    std::erase_if(projectiles_,[](const Projectile& f){return f.age>=99;});
    if(trap_){auto& q=*trap_;q.age+=dt;if(!q.armed&&q.age>=qArm){q.armed=true;event("Q.arm",q.id,q.pos);}if(q.armed&&q.windup<0&&!q.active&&!buyPhase_){for(const auto& b:enemies_)if(flat(b-q.pos)<=qRadius&&std::abs(b.z-q.pos.z)<400&&w.sees(q.pos+Vec3{0,0,30},b+Vec3{0,0,100})){q.windup=qWindup;event("Q.warn",q.id,q.pos);break;}}
        if(q.windup>=0&&!q.active){q.windup-=dt;if(q.windup<=0){q.active=true;q.left=qLife;event("Q.open",q.id,q.pos);PracticePulse a{PracticePulse::FadeSeize,q.pos+Vec3{0,0,30},{},qRadius,qDecay,qLife,"Veto:Q"};a.effectRadius=400;pulses.push_back(a);}}
        if(q.active){q.left-=dt;std::unordered_set<int> alive;for(const auto& b:bound_){if(len(b.from-q.pos)>200)continue;int id=1000+b.id;alive.insert(id);if(!tetherIds_.contains(id))event("Q.tether",id,b.to);wires.push_back({id,q.pos+Vec3{0,0,20},b.to});}for(int id:tetherIds_)if(!alive.contains(id))event("Q.tetherEnd",id);tetherIds_=std::move(alive);if(q.left<=0){for(int id:tetherIds_)event("Q.tetherEnd",id);tetherIds_.clear();event("Q.close",q.id,q.pos);trap_.reset();}}
    }
    if(interceptor_){auto& e=*interceptor_;float prior=e.age;e.age+=dt;if(prior<eFly&&e.age>=eFly){event("E.land",e.id,e.pos);}if(!e.armed&&e.age>=eFly+eArm){e.armed=true;event("E.arm",e.id,e.pos);}if(e.active){e.activeAge+=dt;if(e.activeAge>=eLife+eActivation){event("E.close",e.id,e.pos);event("E.activeEnd");interceptor_.reset();eCD_=endless?0:eCooldown;eCDTotal_=eCooldown;}else updateIntercept(w,dt);}}
    wasFire_=in.fire;wasAlt_=in.burst;show();
}
void Veto::show(){slots[AbilityC]={chargeC_,2,chargeC_>0||!anchors_.empty(),selected_==AbilityC};slots[AbilityQ]={chargeQ_,1,chargeQ_>0,selected_==AbilityQ};slots[AbilityE]={eCD_<=0?1:0,1,eCD_<=0,selected_==AbilityE};slots[AbilityX]={ultimate.now>=ultimate.most?1:0,1,ultimate.active||ultimate.now>=ultimate.most,castSlot_==AbilityX&&cast_>0};timer=interceptor_&&interceptor_->active?Timer{std::clamp(eLife+eActivation-interceptor_->activeAge,0.f,eLife),eLife}:eCD_>0?Timer{eCD_,eCDTotal_}:Timer{};thrown.clear();
    for(const auto& a:anchors_){Thrown t{a.id,a.pos,a.pos,{1,0,0},a.age};t.slot=AbilityC;t.worldScale=2.f;t.worldAnim="world.idle";thrown.push_back(t);}
    for(const auto& f:projectiles_){Thrown t{f.id,f.pos,f.prev,f.vel,f.age};t.slot=AbilityQ;thrown.push_back(t);}
    if(trap_){Thrown t{trap_->id,trap_->pos,trap_->pos,{1,0,0},trap_->age};t.slot=AbilityQ;t.worldAnim=trap_->active?"world.active":"world.idle";thrown.push_back(t);}
    if(interceptor_){auto& e=*interceptor_;Vec3 p=e.start+(e.pos-e.start)*std::clamp(e.age/eFly,0.f,1.f);Thrown t{e.id,p,p,e.dir,e.age};t.slot=AbilityE;t.worldAnim=e.age<eFly?"world.flight":e.active?"world.active":"world.idle";t.worldScale=e.age<eFly?.01f:std::clamp((e.age-eFly)/eArm,.01f,1.f);thrown.push_back(t);}
    if(preview_&&selected_>=0){Thrown t{900002,*preview_,*preview_,{1,0,0},0};t.slot=selected_;t.worldScale=selected_==AbilityC?2.f:1.f;t.worldAnim="world.preview";thrown.push_back(t);}
}

