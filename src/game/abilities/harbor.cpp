#include "game/abilities/harbor.h"
#include <algorithm>
#include <cmath>
namespace{
float len(Vec3 p){return std::sqrt(dot(p,p));}
float xy(Vec3 p){return std::hypot(p.x,p.y);}
Vec3 norm(Vec3 p){float n=len(p);return n>.001f?p*(1/n):Vec3{1,0,0};}
Vec3 flat(Vec3 p){return norm({p.x,p.y,0});}
float tick(float t,float dt){return std::max(0.f,t-dt);}
float distanceTo(Vec3 p,Vec3 a,Vec3 b){Vec3 d=b-a;float t=std::clamp(((p.x-a.x)*d.x+(p.y-a.y)*d.y)/std::max(1.f,d.x*d.x+d.y*d.y),0.f,1.f);return xy(p-a-d*t);}
bool withinSegment(Vec3 p,Vec3 a,Vec3 b,float width,float height){float low=std::min(a.z,b.z);return distanceTo(p,a,b)<width&&p.z>=low-30&&p.z<=std::max(a.z,b.z)+height;}
constexpr float coveLife=19.25f,coveRadius=460.f,shieldRadius=475.f,tideLife=15.f,tideHeight=800.f;
}
const char* Harbor::label(size_t k)const{static const char* n[]={"STORM SURGE","HIGH TIDE","COVE","RECKONING"};return k<4?n[k]:"";}
std::string Harbor::hint()const{if(selected_==AbilityE)return "E TO CAST | FIRE / ALT FIRE TO ADJUST | RELOAD TO TOGGLE VIEW";if(tide_.going)return "HOLD FIRE TO STEER | ALT FIRE TO STOP";if(wave_.going)return "X TO STOP WAVE";if(std::any_of(coves_.begin(),coves_.end(),[](const Cove& c){return !c.reactivated&&c.age<coveLife;}))return "E TO FORM SHIELD";return {};}
void Harbor::refill(){c_=q_=e_=1;selected_=castSlot_=targetId_=-1;equip_=cast_=cooldown_=selfNear_=selfSlow_=0;distance_=1200;deep_=true;wasFire_=wasAlt_=false;aim_.reset();tide_={};wave_={};flights_.clear();coves_.clear();splashes_.clear();xPreview_=false;ultimate={7,7,false};events.clear();pulses.clear();show();}
void Harbor::drop(){refill();events.push_back({"reset"});}
void Harbor::killed(bool){if(!ultimate.active)ultimate.now=std::min(ultimate.most,ultimate.now+1);show();}
void Harbor::push(Command& c,const Player&,const World&,float)const{if(selfSlow_>0)c.top*=.7f;}
void Harbor::cancel(bool event){if(targetId_>=0){events.push_back({"E.untarget",targetId_});targetId_=-1;}if(selected_==AbilityE&&deep_)events.push_back({"E.viewExit"});if(selected_>=0&&event){static const char* n[]={"C.cancel","Q.cancel","E.cancel","X.cancel"};events.push_back({n[selected_]});}selected_=-1;equip_=0;aim_.reset();}
void Harbor::after(int k,float t){cancel(false);castSlot_=k;cast_=t;}
void Harbor::select(int k){if(k==selected_||cast_>0||(k==AbilityC&&c_<=0)||(k==AbilityQ&&q_<=0)||(k==AbilityE&&e_<=0)||(k==AbilityX&&(ultimate.active||ultimate.now<ultimate.most)))return;cancel();selected_=k;equip_=k==AbilityC?.8f:k==AbilityX?.8f:k==AbilityE?.5f:.6f;static const char* n[]={"C.equip","Q.equip","E.equip","X.equip"};events.push_back({n[k]});if(k==AbilityE){distance_=1200;deep_=true;events.push_back({"E.viewEnter"});}}
std::optional<Vec3> Harbor::floor(const World& w,Vec3 p,float up,float down){auto h=w.raycast(p+Vec3{0,0,up},p-Vec3{0,0,down},true);if(!h.found||h.n.z<.4f)return {};return p+Vec3{0,0,up-(up+down)*h.t};}
std::optional<Vec3> Harbor::shadowPosition()const{if(!shadowTargeting())return {};float back=std::min(distance_,1500.f);return *aim_-aimDir_*back+Vec3{0,0,std::clamp((distance_-800)*.1f,0.f,400.f)};}
void Harbor::splash(Vec3 at,const Player& p,const World& w){(void)w;PracticePulse a{PracticePulse::HarborSplash,at+Vec3{0,0,15},{},500,0,2,"Harbor:C"};pulses.push_back(a);if(std::any_of(enemies_.begin(),enemies_.end(),[&](Vec3 b){return len(b+Vec3{0,0,110}-a.at)<=500;}))events.push_back({"C.hitConfirm",0,at});if(len(p.pos+Vec3{0,0,110}-a.at)<=500){selfNear_=std::max(selfNear_,2.f);selfSlow_=std::max(selfSlow_,2.f);events.push_back({"C.self"});}}
void Harbor::queueSplash(int id,Vec3 at){splashes_.push_back({id,at,.6f});events.push_back({"C.windup",id,at});}
void Harbor::startTide(const AbilityInput& in,const Player& p,const World& w){tide_={};tide_.active=tide_.going=true;tide_.id=nextId_++;tide_.dir=flat(in.look);tide_.pos=tide_.before=p.pos+tide_.dir*100.f;tide_.ground=floor(w,tide_.pos).value_or(tide_.pos);tide_.nodes.push_back({nextId_++,tide_.ground,0});events.push_back({"Q.cast"});events.push_back({"Q.travel",tide_.id,tide_.pos});events.push_back({"Q.segment",tide_.nodes.back().id,tide_.ground});if(!endless)--q_;after(AbilityQ,.6f);}
void Harbor::stopTide(){if(!tide_.going)return;tide_.going=false;events.push_back({"Q.release"});events.push_back({"Q.stop",tide_.id,tide_.pos});}
bool Harbor::insideTide(Vec3 at)const{if(!tide_.active||tide_.going)return false;for(size_t i=1;i<tide_.nodes.size();++i){const auto& a=tide_.nodes[i-1];const auto& b=tide_.nodes[i];if(float(i)*200.f<=tide_.openDistance&&xy(b.pos-a.pos)<=300&&withinSegment(at,a.pos,b.pos,100,tideHeight))return true;}return false;}
bool Harbor::insideTideView(Vec3 eye)const{
    // Mage_C_Wall_02 native mesh bounds: X[-10.772985,21.499168], Y[-100,100], Z[0,800].
    // The 100cm radius in insideTide is a gameplay slow radius, not the thickness of the visible water wall.
    if(!tide_.active||tide_.going)return false;
    for(size_t i=1;i<tide_.nodes.size();++i){const auto& a=tide_.nodes[i-1];const auto& b=tide_.nodes[i];Vec3 delta=b.pos-a.pos;float span=xy(delta);if(float(i)*200.f>tide_.openDistance||span<.01f||span>300)continue;
        Vec3 along{delta.x/span,delta.y/span,0},normal{-along.y,along.x,0};Vec3 local=eye-a.pos;float u=dot(local,along);if(u<0||u>span)continue;
        float side=dot(local,normal),z=eye.z-(a.pos.z+delta.z*(u/span));if(side>=-10.772985f&&side<=21.499168f&&z>=0&&z<=tideHeight)return true;
    }return false;
}
void Harbor::stepTide(const AbilityInput& in,const Player& p,const World& w,float dt){if(!tide_.active)return;tide_.age+=dt;
    if(tide_.going){if(wasFire_&&!in.fire)events.push_back({"Q.release"});if(!wasFire_&&in.fire)events.push_back({"Q.bend"});if(in.burst&&!wasAlt_)stopTide();else{if(in.fire){Vec3 desired=flat(in.look);const float angle=std::atan2(tide_.dir.x*desired.y-tide_.dir.y*desired.x,dot(tide_.dir,desired));float a=std::clamp(angle,-3.14159265f*dt,3.14159265f*dt);const float x=tide_.dir.x,y=tide_.dir.y;tide_.dir={x*std::cos(a)-y*std::sin(a),x*std::sin(a)+y*std::cos(a),0};}
        tide_.before=tide_.pos;const float lastDistance=tide_.distance;float movement=std::min((in.fire?2500.f:3000.f)*dt,6000.f-tide_.distance);tide_.pos=tide_.pos+tide_.dir*movement;tide_.distance+=movement;
        while(tide_.distance>=tide_.next){const Vec3 at=tide_.before+(tide_.pos-tide_.before)*std::clamp((tide_.next-lastDistance)/std::max(.001f,movement),0.f,1.f);if(auto f=floor(w,at)){tide_.ground=*f;tide_.nodes.push_back({nextId_++,*f,tide_.age});}tide_.next+=200.f;}if(tide_.distance>=6000.f)stopTide();}}
    if(!tide_.going){if(tide_.formAge==0&&(!tide_.nodes.empty()&&xy(tide_.pos-tide_.nodes.back().pos)>25)){if(auto f=floor(w,tide_.pos))tide_.nodes.push_back({nextId_++,*f,tide_.age});}tide_.formAge+=dt;const float oldOpen=tide_.openDistance;tide_.openDistance=std::min(6000.f,tide_.openDistance+12000.f*dt);for(size_t i=1;i<tide_.nodes.size();++i)if(float(i)*200.f>oldOpen&&float(i)*200.f<=tide_.openDistance)events.push_back({"Q.segment",tide_.nodes[i-1].id,tide_.nodes[i-1].pos});}
    if(insideTide(p.pos+Vec3{0,0,110}))selfSlow_=std::max(selfSlow_,2.f);
    tide_.tick+=dt;if(!tide_.going&&tide_.tick>=.06f){tide_.tick=0;PracticePulse a{PracticePulse::HarborSlow,tide_.pos,{},125,0,0,"Harbor:Q"};a.effectRadius=800;for(size_t i=0;i<tide_.nodes.size()&&float(i)*200.f<=tide_.openDistance;++i)a.coverage.push_back(tide_.nodes[i].pos);if(!a.coverage.empty())pulses.push_back(std::move(a));}
    if(!tide_.going&&tide_.formAge>=tideLife){for(const auto& n:tide_.nodes)events.push_back({"Q.segmentEnd",n.id,n.pos});events.push_back({"Q.close",tide_.id,tide_.pos});tide_={};}}
void Harbor::startWave(const AbilityInput& in,const Player& p){wave_={};wave_.active=wave_.going=true;wave_.id=nextId_++;wave_.pos=wave_.before=p.pos+flat(in.look)*150.f;wave_.dir=flat(in.look);events.push_back({"X.cast"});if(!endless)ultimate.now=0;ultimate.active=true;after(AbilityX,.8f);}
void Harbor::stopWave(bool early){if(!wave_.going)return;wave_.going=false;wave_.linger=early?7.f:2.f;events.push_back({early?"X.stop":"X.autoStop",wave_.id,wave_.pos});}
bool Harbor::insideWave(Vec3 at)const{if(!wave_.active)return false;Vec3 side{-wave_.dir.y,wave_.dir.x,0};for(const Vec3& c:wave_.cells)if(withinSegment(at,c-side*280,c+side*280,150,400))return true;return false;}
void Harbor::stepWave(const Player& p,const World& w,float dt){if(!wave_.active)return;const float prev=wave_.age;wave_.age+=dt;if(wave_.age<.4f)return;
    if(prev<.4f)events.push_back({"X.travel",wave_.id,wave_.pos});wave_.before=wave_.pos;
    if(wave_.going){float m=std::min(800.f*dt,4000.f-wave_.moved);wave_.pos=wave_.pos+wave_.dir*m;wave_.moved+=m;if(wave_.moved>=4000)stopWave(false);}else wave_.linger=tick(wave_.linger,dt);
    Vec3 axis{-wave_.dir.y,wave_.dir.x,0};const bool first=wave_.cells.empty();if(first)wave_.cells.resize(5,wave_.pos);for(int i=-2;i<=2;i++){Vec3 raw=wave_.pos+axis*(400.f*i);auto& c=wave_.cells[size_t(i+2)];raw.z=first?wave_.pos.z:c.z;auto f=floor(w,raw,110,800.f);if(f){const float dz=f->z-raw.z;raw.z+=std::clamp(dz,-800.f*dt,1100.f*dt);}c=raw;}
    if(!wave_.hitSound&&std::any_of(enemies_.begin(),enemies_.end(),[&](Vec3 b){return insideWave(b+Vec3{0,0,110});})){wave_.hitSound=true;events.push_back({"X.hitConfirm",wave_.id,wave_.pos});}if(insideWave(p.pos+Vec3{0,0,110})){selfSlow_=std::max(selfSlow_,2.f);selfNear_=std::max(selfNear_,3.f);}
    wave_.tick+=dt;if(wave_.tick>=.06f){wave_.tick=0;PracticePulse a{PracticePulse::HarborWave,wave_.pos,wave_.dir,150,0,3,"Harbor:X"};a.effectRadius=400;for(Vec3 c:wave_.cells){for(int j=-2;j<=2;j++)a.coverage.push_back(c+axis*(j*112.f));}if(!a.coverage.empty())pulses.push_back(std::move(a));}
    if(!wave_.going&&wave_.linger<=0){events.push_back({"X.close",wave_.id,wave_.pos});wave_={};ultimate.active=false;}}
void Harbor::placeCove(int id,Vec3 at){Cove c{id,at};coves_.push_back(c);events.push_back({"E.open",id,at});}
void Harbor::closeCove(Cove& c){if(c.shield)events.push_back({"E.shieldExpire",c.id,c.center});events.push_back({"E.close",c.id,c.center});c.shield=false;}
void Harbor::hurtUtility(int id,float damage){if(damage<=0)return;for(auto& c:coves_)if(c.id==id&&c.shield){c.hp-=damage;if(c.hp<=0){c.shield=false;c.age=std::max(c.age,coveLife-1.5f);events.push_back({"E.shieldDestroy",c.id,c.center});}}show();}
std::vector<UtilityTargetInfo> Harbor::utilityTargets()const{std::vector<UtilityTargetInfo> a;for(auto& c:coves_)if(c.shield)a.push_back({c.id,c.center,shieldRadius});return a;}
void Harbor::step(const AbilityInput& in,const Player& p,const World& w,float dt){
    equip_=tick(equip_,dt);cast_=tick(cast_,dt);selfNear_=tick(selfNear_,dt);selfSlow_=tick(selfSlow_,dt);
    if(cooldown_>0){cooldown_=tick(cooldown_,dt);if(cooldown_<=0)e_=1;}
    if(in.leaves)cancel();
    if(in.clicked[AbilityX]&&wave_.going&&wave_.age>=.92f)stopWave(true);
    if(cast_<=0){for(int k=0;k<4;k++)if(in.clicked[k]){
        if(k==AbilityX&&wave_.active)continue;
        if(k==AbilityE&&selected_==AbilityE&&equip_<=0&&aim_){int id=nextId_++;Vec3 at=in.eye,way=*aim_;events.push_back({"E.cast"});events.push_back({"E.travel",id,at});flights_.push_back({id,k,at,at,norm(way-at)*6400.f,way});if(!endless){--e_;cooldown_=30.f;}after(k,.6f);}
        else if(k==AbilityE){auto c=std::find_if(coves_.rbegin(),coves_.rend(),[](const Cove& q){return !q.reactivated&&q.age<coveLife;});if(c!=coves_.rend()){c->reactivated=true;c->shieldDelay=.8f;events.push_back({"E.shieldCast"});events.push_back({"E.shieldWarm",c->id,c->center});castSlot_=AbilityE;cast_=.5f;}else select(k);}
        else select(k);
    }
    if(selected_==AbilityE){if(in.reloadClicked){if(targetId_>=0){events.push_back({"E.untarget",targetId_});targetId_=-1;}deep_=!deep_;events.push_back({deep_?"E.viewEnter":"E.viewExit"});}distance_=std::clamp(distance_+(float(in.fire)-float(in.burst))*1700.f*dt,120.f,8000.f);aimDir_=norm(in.look);Vec3 pt=in.eye+aimDir_*distance_;if(auto f=floor(w,pt,20.f,460.f))pt.z=std::max(pt.z,f->z+50.f);aim_=pt;if(targetId_<0){targetId_=nextId_++;events.push_back({deep_?"E.targetDeep":"E.targetNormal",targetId_,pt});}}
    const bool fire=in.fire&&!wasFire_;if(selected_>=0&&equip_<=0&&fire&&selected_!=AbilityE){int k=selected_;if(k==AbilityC){Vec3 d=norm(in.look),at=in.eye+d*35.f;int id=nextId_++;flights_.push_back({id,k,at,at,d*2900.f,{}});events.push_back({"C.cast"});events.push_back({"C.fly",id,at});if(!endless)--c_;after(k,.65f);}else if(k==AbilityQ)startTide(in,p,w);else if(k==AbilityX)startWave(in,p);}
    }
    for(auto& f:flights_){f.age+=dt;f.before=f.pos;if(f.slot==AbilityE){Vec3 d=f.target-f.pos;float n=len(d);if(n<=6400.f*dt){f.pos=f.target;if(f.age>=1.f){placeCove(f.id,f.target);f.age=99;}}else f.pos=f.pos+d*(6400.f*dt/n);continue;}
        f.vel.z-=980.f*.45f*dt;Vec3 to=f.pos+f.vel*dt;auto hit=w.raycast(f.pos,to,true);if(hit.found){f.pos=f.pos+(to-f.pos)*hit.t+hit.n*5.f;if(hit.n.z>.45f||f.age>3){queueSplash(f.id,f.pos);f.age=99;}else{f.vel=(f.vel-hit.n*(2*dot(hit.n,f.vel)))*.55f;events.push_back({"C.bounce",f.id,f.pos});}}else f.pos=to;if(f.age>5&&f.age<99){queueSplash(f.id,f.pos);f.age=99;}}
    std::erase_if(flights_,[](const Flight& f){return f.age>=99;});
    for(auto& s:splashes_){s.left-=dt;if(s.left<=0){events.push_back({"C.burst",s.id,s.pos});splash(s.pos,p,w);}}std::erase_if(splashes_,[](const Splash& s){return s.left<=0;});
    for(auto& c:coves_){c.age+=dt;if(c.shieldDelay>=0){c.shieldDelay-=dt;if(c.shieldDelay<=0&&!c.shield){c.shield=true;c.shieldDelay=-1;events.push_back({"E.shield",c.id,c.center});}}if(c.age>=coveLife-1.5f&&!c.warned){c.warned=true;events.push_back({"E.warn",c.id,c.center});}if(c.age>=coveLife)closeCove(c);}
    std::erase_if(coves_,[](const Cove& c){return c.age>=coveLife;});stepTide(in,p,w,dt);stepWave(p,w,dt);
    const bool xNow=selected_==AbilityX;if(xNow){xDir_=flat(in.look);xAt_=p.pos+xDir_*780.f;if(!xPreview_)events.push_back({"X.preview",90001,xAt_});}else if(xPreview_)events.push_back({"X.preview.close",90001,xAt_});xPreview_=xNow;
    wasFire_=in.fire;wasAlt_=in.burst;show();}
void Harbor::show(){
    slots[AbilityC]={c_,1,c_>0,selected_==AbilityC};slots[AbilityQ]={q_,1,q_>0||tide_.going,selected_==AbilityQ||tide_.going};const bool shieldReady=std::any_of(coves_.begin(),coves_.end(),[](const Cove& c){return !c.reactivated&&c.age<coveLife;});slots[AbilityE]={e_,1,e_>0||shieldReady,selected_==AbilityE};slots[AbilityX]={ultimate.now>=ultimate.most?1:0,1,ultimate.active||ultimate.now>=ultimate.most,selected_==AbilityX||wave_.active};
    timer=selected_==AbilityE?Timer{distance_,8000}:wave_.active&&!wave_.going?Timer{wave_.linger,7.f}:!coves_.empty()?Timer{coveLife-coves_.back().age,coveLife}:Timer{};
    clouds.clear();walls.clear();bulletShields.clear();thrown.clear();if(xPreview_)thrown.push_back({90001,xAt_,xAt_,xDir_,0});
    for(const auto& f:flights_)thrown.push_back({f.id,f.pos,f.before,f.vel,f.age});
    if(aim_&&targetId_>=0)thrown.push_back({targetId_,*aim_,*aim_,flat(aimDir_),0});
    for(const auto& c:coves_){SmokeCloud s{c.id,c.center,c.age,coveRadius,coveLife};s.rise=.5f;clouds.push_back(s);if(c.shield)bulletShields.push_back({c.id,c.center,shieldRadius});}
    if(tide_.active){if(tide_.going)thrown.push_back({tide_.id,tide_.pos,tide_.before,tide_.dir,tide_.age});
        for(size_t i=1;i<tide_.nodes.size();i++){const auto& a=tide_.nodes[i-1];const auto& b=tide_.nodes[i];if(tide_.going||float(i)*200.f>tide_.openDistance||xy(b.pos-a.pos)>300)continue;walls.push_back({a.pos,b.pos,tideHeight});Thrown t{a.id,(a.pos+b.pos)*.5f,(a.pos+b.pos)*.5f,b.pos-a.pos,tide_.formAge};t.slot=AbilityQ;t.worldAnim="tide";t.vel=flat({-(b.pos-a.pos).y,(b.pos-a.pos).x,0});t.worldStretch={1,xy(b.pos-a.pos)/200.f,1};thrown.push_back(t);}}
    if(wave_.active){if(wave_.going)thrown.push_back({wave_.id,wave_.pos,wave_.before,wave_.dir,wave_.age});Vec3 axis{-wave_.dir.y,wave_.dir.x,0};int i=0;for(Vec3 c:wave_.cells){walls.push_back({c-axis*280,c+axis*280,825});Thrown t{wave_.id*10+(++i),c,c,wave_.dir,wave_.age};t.slot=AbilityX;t.worldAnim="wave";t.worldStretch={1,3.2f,1};t.pos=t.before=c-wave_.dir*162.f;thrown.push_back(t);}}
}


