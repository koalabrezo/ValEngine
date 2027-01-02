#include "game/abilities/cypher.h"
#include <algorithm>
#include <cmath>
#include <utility>
namespace{
float len(Vec3 d){return std::sqrt(dot(d,d));}float xy(Vec3 d){return std::hypot(d.x,d.y);}Vec3 unit(Vec3 d){return d*(1.f/std::max(.001f,len(d)));}
constexpr float wireRange=1500,targetRange=2000,cageRadius=345,cageHeight=475,cageLife=7.25f;
float segmentDistance(Vec3 p,Vec3 a,Vec3 b){const Vec3 d=b-a;const float t=std::clamp(dot(p-a,d)/std::max(1.f,dot(d,d)),0.f,1.f);return len(p-a-d*t);}
}
const char* Cypher::label(size_t k)const{static const char* n[]={"TRAPWIRE","CYBER CAGE","SPYCAM","NEURAL THEFT"};return k<4?n[k]:"";}
std::string Cypher::hint()const{if(remote_)return dart_>0?"SPYCAM | DART RECHARGING | E TO EXIT":"SPYCAM | FIRE TO TAG | E TO EXIT";if(selected_==AbilityC)return aimB_?"FIRE TO PLACE TRAPWIRE":first_?"SELECT SECOND ANCHOR":"FIRE TO SET FIRST ANCHOR";if(selected_==AbilityE)return cameraPreview_?"FIRE TO PLACE CAMERA":"INVALID CAMERA SURFACE";return {};}
void Cypher::refill(){selected_=castSlot_=-1;c_=q_=2;cameraId_=hatId_=-1;pings_=0;equip_=cast_=cameraCooldown_=dart_=ultAge_=0;remote_=cameraPlaced_=wasFire_=usedCam_=false;first_.reset();aimA_.reset();aimB_.reset();cameraPreview_.reset();previewFrom_.reset();previewTo_.reset();previewState_=-1;viewRestore_.reset();trips_.clear();flying_.clear();cages_.clear();corpses_.clear();enemies_.clear();events.clear();pulses.clear();ultimate={7,7,false};show();}
void Cypher::drop(){if(remote_)leaveCamera();auto restore=viewRestore_;refill();viewRestore_=restore;events.push_back({"reset"});}
void Cypher::killed(bool){if(!ultimate.active)ultimate.now=std::min(ultimate.most,ultimate.now+1);show();}
void Cypher::observeKill(Vec3 pos){corpses_.push_back({pos});}
void Cypher::push(Command& c,const Player&,const World&,float)const{if(remote_){c.forward=c.side=0;c.jump=false;c.jumpHeld=false;}}
std::optional<Vec3> Cypher::takeViewRestore(){return std::exchange(viewRestore_,{});}
Vec3 Cypher::remoteAim(Vec3 look)const{if(!remote_)return look;auto d=unit(look),n=unit(cameraNormal_);const float v=dot(d,n);constexpr float limit=.173648f;if(v>=limit)return d;Vec3 side=unit(d-n*v);if(len(side)<.1f)side={-n.y,n.x,0};return unit(n*limit+side*.98480775f);}
void Cypher::leaveCamera(){if(!remote_)return;remote_=false;events.push_back({"E.leave"});events.push_back({"E.stop",cameraId_,cameraPos_});viewRestore_=bodyLook_;}
void Cypher::hurtPlayer(){leaveCamera();}
void Cypher::cancel(){if(selected_==AbilityC)events.push_back({"C.cancel"});if(selected_==AbilityE)events.push_back({"E.cancel"});selected_=-1;equip_=0;first_.reset();aimA_.reset();aimB_.reset();cameraPreview_.reset();previewFrom_.reset();previewTo_.reset();previewState_=-1;}
void Cypher::after(int k,float t){selected_=-1;castSlot_=k;cast_=t;first_.reset();aimA_.reset();aimB_.reset();cameraPreview_.reset();previewFrom_.reset();previewTo_.reset();previewState_=-1;}
void Cypher::select(int k){if(k==selected_||cast_>0||(k==AbilityC&&c_<=0)||(k==AbilityE&&(cameraPlaced_||cameraCooldown_>0)))return;cancel();selected_=k;equip_=.65f;events.push_back({k==AbilityC?"C.equip":"E.equip"});}
std::optional<Cypher::End> Cypher::targetWall(const AbilityInput& in,const World& w)const{const auto d=unit(in.look);auto h=w.raycast(in.eye,in.eye+d*targetRange,true);if(!h.found||std::abs(h.n.z)>.65f)return {};return End{in.eye+d*(h.t*targetRange)+h.n*2,h.n};}
void Cypher::aimTrip(const AbilityInput& in,const World& w){aimA_.reset();aimB_.reset();const auto at=targetWall(in,w);if(!at)return;if(first_){Vec3 d=at->pos-first_->pos;if(len(d)<20||len(d)>wireRange)return;auto h=w.raycast(first_->pos+unit(d)*5,at->pos-unit(d)*5,true);if(h.found)return;aimA_=first_;aimB_=at;return;}aimA_=at;const auto start=at->pos+at->normal*6;auto other=w.raycast(start,start+at->normal*wireRange,true);if(!other.found||std::abs(other.n.z)>.65f||other.t*wireRange<20)return;aimB_=End{start+at->normal*(wireRange*other.t)+other.n*2,other.n};}
void Cypher::placeTrip(End a,End b){int id=nextId_++,aId=nextId_++,bId=nextId_++;trips_.push_back({id,aId,bId,a,b});events.push_back({"C.cast"});events.push_back({"C.connect",id,a.pos});if(!endless)--c_;after(AbilityC,.7f);}
Cypher::Cage* Cypher::aimedCage(const AbilityInput& in){Cage* best=nullptr;float aim=.96f;for(auto& c:cages_)if(!c.active){float a=dot(unit(c.pos+Vec3{0,0,10}-in.eye),unit(in.look));if(a>aim){aim=a;best=&c;}}return best;}
void Cypher::activateCage(Cage& c){if(c.active)return;c.active=true;c.left=cageLife;events.push_back({"Q.open",c.id,c.pos});}
std::optional<Vec3> Cypher::corpseTarget(const AbilityInput& in,const World& w)const{std::optional<Vec3> best;float score=.866f;for(const auto& c:corpses_){const Vec3 at=c.pos+Vec3{0,0,20},d=at-in.eye;float a=dot(unit(d),unit(in.look));if(len(d)<2000&&a>score&&w.sees(in.eye,at)){score=a;best=c.pos;}}return best;}
std::vector<UtilityTargetInfo> Cypher::utilityTargets()const{std::vector<UtilityTargetInfo> d;for(const auto& t:trips_)if(t.hp>0){const float reveal=t.armed&&t.left<=0?350.f:2000.f;d.push_back({t.aId,t.a.pos,18,reveal});d.push_back({t.bId,t.b.pos,18,reveal});}if(cameraPlaced_)d.push_back({cameraId_,cameraPos_+cameraNormal_*15,30,remote_?1e9f:2000});return d;}
std::optional<Vec3> Cypher::utilityTarget()const{auto d=utilityTargets();return d.empty()?std::nullopt:std::optional<Vec3>{d[0].pos};}
int Cypher::utilityId()const{auto d=utilityTargets();return d.empty()?-1:d[0].id;}
float Cypher::utilityRadius()const{auto d=utilityTargets();return d.empty()?0:d[0].radius;}
void Cypher::hurtUtility(int id,float n){if(n<=0)return;if(cameraPlaced_&&id==cameraId_){leaveCamera();events.push_back({"E.destroy",cameraId_,cameraPos_});cameraPlaced_=false;cameraCooldown_=45;cameraId_=-1;show();return;}for(auto& t:trips_)if(t.aId==id||t.bId==id){t.hp-=n;if(t.hp<=0)events.push_back({"C.destroy",t.id,t.a.pos});}std::erase_if(trips_,[](const Trip& t){return t.hp<=0;});show();}
bool Cypher::cageContains(Vec3 at)const{return std::any_of(cages_.begin(),cages_.end(),[&](const Cage& c){return c.active&&xy(at-c.pos)<cageRadius&&at.z>=c.pos.z&&at.z<c.pos.z+cageHeight;});}
void Cypher::step(const AbilityInput& in,const Player& p,const World& w,float dt){
    equip_=std::max(0.f,equip_-dt);cast_=std::max(0.f,cast_-dt);cameraCooldown_=std::max(0.f,cameraCooldown_-dt);dart_=std::max(0.f,dart_-dt);for(auto& c:corpses_)c.age+=dt;std::erase_if(corpses_,[](const Corpse& c){return c.age>145;});
    const bool fire=in.fire&&!wasFire_;
    if(remote_){if(in.clicked[AbilityE]||in.leaves){leaveCamera();}else if(fire&&dart_<=0){const auto eye=*remoteEye();const auto d=remoteAim(in.look);events.push_back({"E.dart",cameraId_,eye});pulses.push_back({PracticePulse::CameraDart,eye,d,20000,0,1,"Cypher:E"});dart_=6;}}
    else{
        if(in.leaves)cancel();
        if(in.useClicked){if(auto* c=aimedCage(in))activateCage(*c);else if(cameraPlaced_&&len(cameraPos_-in.eye)<=2700&&dot(unit(cameraPos_-in.eye),unit(in.look))>.98f){events.push_back({"E.recall"});events.push_back({"E.stop",cameraId_,cameraPos_});cameraPlaced_=false;cameraId_=-1;cameraCooldown_=20;after(AbilityE,.65f);}else for(auto& t:trips_)if(t.hp>0&&(len(t.a.pos-in.eye)<=2700&&dot(unit(t.a.pos-in.eye),unit(in.look))>.98f||len(t.b.pos-in.eye)<=2700&&dot(unit(t.b.pos-in.eye),unit(in.look))>.98f)){events.push_back({"C.recall"});events.push_back({"C.destroy",t.id,t.a.pos});t.hp=0;c_=std::min(c_+1,2);break;}}
        if(cast_<=0){for(int k=0;k<kAbilities;k++)if(in.clicked[k]){
            if(k==AbilityC)select(k);else if(k==AbilityQ){if(q_>0){cancel();Vec3 d=unit(in.look),at=in.eye+d*40;int id=nextId_++;flying_.push_back({id,at,at,d*2000});events.push_back({"Q.cast"});events.push_back({"Q.fly",id,at});if(!endless)--q_;after(k,.7f);}else if(auto* c=aimedCage(in))activateCage(*c);}
            else if(k==AbilityE){if(cameraPlaced_){cancel();remote_=true;bodyLook_=unit(in.look);viewRestore_=cameraNormal_;events.push_back({"E.possess"});events.push_back({"E.active",cameraId_,cameraPos_});}else select(k);}
            else if(!ultimate.active&&ultimate.now>=ultimate.most)if(auto to=corpseTarget(in,w)){cancel();hatFrom_=in.eye;hatTo_=*to+Vec3{0,0,30};hatId_=nextId_++;ultAge_=0;pings_=0;ultimate.active=true;if(!endless)ultimate.now=0;events.push_back({"X.cast"});events.push_back({"X.hat",hatId_,hatFrom_});after(AbilityX,.75f);}
        }
        if(selected_==AbilityC){aimTrip(in,w);const Vec3 d=unit(in.look);const auto h=w.raycast(in.eye,in.eye+d*targetRange,true);previewFrom_=in.eye+d*55+unit({-d.y,d.x,0})*30+Vec3{0,0,-18};previewTo_=in.eye+d*(targetRange*(h.found?h.t:1.f));const int next=aimA_&&aimB_?1:0;if(next!=previewState_){events.push_back({next?"C.targetValid":"C.targetInvalid"});previewState_=next;}if(fire&&equip_<=0&&aimA_){if(aimB_)placeTrip(*aimA_,*aimB_);else if(!first_)first_=aimA_;}}
        else if(selected_==AbilityE){
            const Vec3 d=unit(in.look);const auto h=w.raycast(in.eye,in.eye+d*targetRange,true);
            previewFrom_=in.eye+d*55+unit({-d.y,d.x,0})*30+Vec3{0,0,-18};
            previewTo_=in.eye+d*(targetRange*(h.found?h.t:1.f));
            cameraPreview_=targetWall(in,w);if(cameraPreview_&&std::abs(cameraPreview_->pos.z-in.eye.z)>450)cameraPreview_.reset();
            previewState_=cameraPreview_?1:0;
            if(fire&&equip_<=0&&cameraPreview_){cameraId_=nextId_++;cameraPlaced_=true;cameraPos_=cameraPreview_->pos;cameraNormal_=cameraPreview_->normal;events.push_back({"E.cast"});events.push_back({"E.land",cameraId_,cameraPos_});after(AbilityE,.7f);}}
    }}
    for(auto& f:flying_){f.before=f.pos;f.age+=dt;f.vel.z-=980*dt;Vec3 next=f.pos+f.vel*dt;auto hit=w.raycast(f.pos,next,true);if(hit.found){f.pos=f.pos+(next-f.pos)*hit.t+hit.n*4;const float n=dot(f.vel,hit.n);if(hit.n.z>.6f){cages_.push_back({f.id,f.pos});events.push_back({"Q.land",f.id,f.pos});f.age=99;}else f.vel=(f.vel-hit.n*(2*n))*.55f;}else f.pos=next;if(f.age>10&&f.age<99)f.age=99;}
    std::erase_if(flying_,[](const Flight& f){return f.age>=99;});for(auto& c:cages_){c.age+=dt;if(c.active){c.left-=dt;if(c.left<=0)events.push_back({"Q.close",c.id,c.pos});}}std::erase_if(cages_,[](const Cage& c){return c.active&&c.left<=0;});
    for(auto& t:trips_)if(t.hp>0){t.age+=dt;if(!t.armed&&t.age>=1.5f){t.armed=true;events.push_back({"C.arm",t.id,t.a.pos});}if(!t.armed)continue;if(t.rearm>0){t.rearm-=dt;if(t.rearm<=0)events.push_back({"C.rearm",t.id,t.a.pos});continue;}
        if(t.left>0){t.left-=dt;float closest=1000;for(const Vec3 e:enemies_){float d=xy(e-t.target);if(d<closest){closest=d;t.target=e;}}if(t.left<=0){events.push_back({"C.zap",t.id,t.target});pulses.push_back({PracticePulse::Concuss,t.target+Vec3{0,0,110},{},120,0,1,"Cypher:C"});t.rearm=1.f;}continue;}
        for(const Vec3 b:enemies_){bool crosses=false;for(float z:{25.f,65.f,110.f,155.f})if(segmentDistance(b+Vec3{0,0,z},t.a.pos,t.b.pos)<45){crosses=true;break;}if(crosses){t.target=b;t.left=.7f;events.push_back({"C.trigger",t.id,b});pulses.push_back({PracticePulse::WireTrap,b+Vec3{0,0,110},{},100,0,2,"Cypher:C"});break;}}
    }std::erase_if(trips_,[](const Trip& t){return t.hp<=0;});
    if(ultimate.active){const float before=ultAge_;ultAge_+=dt;if(before<.5f&&ultAge_>=.5f)events.push_back({"X.land",hatId_,hatTo_});if((pings_==0&&ultAge_>=2.f)||(pings_==1&&ultAge_>=4.f)){pings_++;events.push_back({"X.reveal"});for(auto at:enemies_)events.push_back({"X.target",nextId_++,at+Vec3{0,0,110}});pulses.push_back({PracticePulse::GlobalReveal,hatTo_,{},1e6f,0,1.0f,"Cypher:X"});}if(ultAge_>=4.5f){events.push_back({"X.end",hatId_,hatTo_});ultimate.active=false;}}
    wasFire_=in.fire;show();
}
void Cypher::show(){
    slots[AbilityC]={c_,2,c_>0,selected_==AbilityC};slots[AbilityQ]={q_,2,q_>0||std::any_of(cages_.begin(),cages_.end(),[](const Cage& c){return !c.active;}),cast_>0&&castSlot_==AbilityQ};slots[AbilityE]={cameraCooldown_>0?0:1,1,cameraCooldown_<=0,selected_==AbilityE||remote_};slots[AbilityX]={ultimate.now>=ultimate.most?1:0,1,ultimate.active||ultimate.now>=ultimate.most,ultimate.active};timer=ultimate.active?Timer{4.5f-ultAge_,4.5f}:cameraCooldown_>0?Timer{cameraCooldown_,cameraCooldown_<=20?20.f:45.f}:Timer{};
    thrown.clear();wires.clear();walls.clear();for(const auto& t:trips_)if(t.hp>0){Thrown a{t.aId,t.a.pos,t.a.pos,t.a.normal,t.age},b{t.bId,t.b.pos,t.b.pos,t.b.normal,t.age};a.slot=b.slot=AbilityC;thrown.push_back(a);thrown.push_back(b);wires.push_back({t.id,t.a.pos,t.b.pos});}
    if(selected_==AbilityC&&previewFrom_&&previewTo_)wires.push_back({previewState_==1?-2:-3,*previewFrom_,*previewTo_});
    if(selected_==AbilityE&&previewFrom_&&previewTo_)wires.push_back({previewState_==1?-4:-5,*previewFrom_,*previewTo_});if(aimA_){Thrown a{-991,aimA_->pos,aimA_->pos,aimA_->normal,0};a.slot=AbilityC;a.worldAnim="world.preview";thrown.push_back(a);}if(aimB_){Thrown b{-992,aimB_->pos,aimB_->pos,aimB_->normal,0};b.slot=AbilityC;b.worldAnim="world.preview";thrown.push_back(b);if(aimA_)wires.push_back({0,aimA_->pos,aimB_->pos});}
    for(const auto& f:flying_){Thrown t{f.id,f.pos,f.before,f.vel,f.age};t.slot=AbilityQ;thrown.push_back(t);}for(const auto& c:cages_){Thrown t{c.id,c.pos,c.pos,{1,0,0},c.age};t.slot=AbilityQ;thrown.push_back(t);if(c.active){constexpr int n=24;for(int i=0;i<n;i++){float a=float(i)*6.2831853f/n,b=float(i+1)*6.2831853f/n;Vec3 p=c.pos+Vec3{std::cos(a)*cageRadius,std::sin(a)*cageRadius,0},q=c.pos+Vec3{std::cos(b)*cageRadius,std::sin(b)*cageRadius,0};walls.push_back({p,q,cageHeight});}}}
    if(cameraPreview_){Thrown t{-993,cameraPreview_->pos,cameraPreview_->pos,cameraPreview_->normal,0};t.slot=AbilityE;t.worldAnim="world.preview";thrown.push_back(t);}if(cameraPlaced_){Thrown t{cameraId_,cameraPos_,cameraPos_,cameraNormal_,0};t.slot=AbilityE;t.worldAnim="world.idle";thrown.push_back(t);}
    if(ultimate.active){const float u=std::clamp(ultAge_/.5f,0.f,1.f);Vec3 at=hatFrom_+(hatTo_-hatFrom_)*u+Vec3{0,0,140*std::sin(u*3.14159265f)};Thrown t{hatId_,at,at,unit(hatTo_-hatFrom_),ultAge_};t.slot=AbilityX;thrown.push_back(t);}
}