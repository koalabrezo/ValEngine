#include "game/abilities/tejo.h"
#include <algorithm>
#include <cmath>
#include <utility>
#include <queue>
#include <map>
namespace {
float mag(Vec3 d){return std::sqrt(dot(d,d));}
float xy(Vec3 d){return std::hypot(d.x,d.y);}
Vec3 unit(Vec3 d){return d*(1.f/std::max(.001f,mag(d)));}
Vec3 planar(Vec3 d){d.z=0;return unit(d);}
float falloff(float dist,float inner,float outer,float top,float bottom){return top+(bottom-top)*std::clamp((dist-inner)/(outer-inner),0.f,1.f);}
constexpr float droneLife=6.f,dronePulse=1600.f,grenadeRadius=525.f,salvoRadius=450.f;
constexpr float qSpeed=4125.f,qGravity=980.f*.15f,qBounce=.6f,qTangential=.6f,droneSpeed=675.f*1.35f,droneJump=626.1f;
Vec3 bounceQ(Vec3 velocity,Vec3 normal){const float n=dot(velocity,normal);return (velocity-normal*n)*qTangential-normal*n*qBounce;}
// Virtual drone/missile movement through an offline game map. Original pawn uses navigation;
// ValEngine does not expose that NavMesh to kits, so sample its collision geometry with a bounded local route.
std::optional<Vec3> virtualFlightFloor(const World& w,Vec3 estimate,float z){
    Vec3 start{estimate.x,estimate.y,z+600.f},end{estimate.x,estimate.y,z-600.f};
    float closest=1e9f;std::optional<Vec3> best;
    for(int i=0;i<8&&start.z>end.z;i++){auto hit=w.raycast(start,end,true);if(!hit.found)break;
        Vec3 at=start+(end-start)*hit.t;if(hit.n.z>.55f&&std::fabs(at.z-z)<closest){closest=std::fabs(at.z-z);best=at+Vec3{0,0,200};}
        start.z=at.z-4.f;
    }
    return best;
}
bool clearVirtualLeg(const World& w,Vec3 a,Vec3 b){
    if(w.raycast(a,b,true).found)return false;
    const int n=std::max(1,int(std::ceil(xy(b-a)/300.f)));
    for(int i=1;i<n;i++){Vec3 p=a+(b-a)*(float(i)/n);auto floor=virtualFlightFloor(w,p,p.z-200);if(!floor||std::fabs(floor->z-p.z)>600)return false;}
    return true;
}
std::vector<Vec3> virtualSalvoRoute(const World& w,Vec3 origin,Vec3 floorTarget){
    const Vec3 target=floorTarget+Vec3{0,0,200};if(clearVirtualLeg(w,origin,target))return {origin,target};
    constexpr float cell=300.f;constexpr int maxNodes=720;
    struct Node{int x,y,parent;Vec3 at;float cost;};
    std::vector<Node> nodes{{0,0,-1,origin,0}};std::map<std::pair<int,int>,int> seen{{{0,0},0}};
    using Queue=std::pair<float,int>;std::priority_queue<Queue,std::vector<Queue>,std::greater<Queue>> open;open.push({xy(origin-target),0});
    const std::pair<int,int> moves[]={{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}};int goal=-1;
    while(!open.empty()&&int(nodes.size())<maxNodes){
        int i=open.top().second;open.pop();Node n=nodes[i];
        if(xy(n.at-target)<600&&clearVirtualLeg(w,n.at,target)){goal=i;break;}
        for(auto d:moves){int x=n.x+d.first,y=n.y+d.second;if(std::abs(x)>22||std::abs(y)>22)continue;
            Vec3 anchor{origin.x+cell*x,origin.y+cell*y,n.at.z};if(xy(anchor-target)>6200)continue;
            auto next=virtualFlightFloor(w,anchor,n.at.z-200);if(!next||!clearVirtualLeg(w,n.at,*next))continue;
            float cost=n.cost+mag(*next-n.at);auto known=seen.find({x,y});if(known!=seen.end()&&nodes[known->second].cost<=cost)continue;
            int j=int(nodes.size());nodes.push_back({x,y,i,*next,cost});seen[{x,y}]=j;open.push({cost+xy(*next-target),j});if(int(nodes.size())>=maxNodes)break;
        }
    }
    if(goal<0)return {};
    std::vector<Vec3> route{target};for(int i=goal;i>=0;i=nodes[i].parent)route.push_back(nodes[i].at);std::reverse(route.begin(),route.end());return route;
}
float routeDistance(const std::vector<Vec3>& route){float total=0;for(size_t i=1;i<route.size();++i)total+=mag(route[i]-route[i-1]);return total;}
Vec3 routePosition(const std::vector<Vec3>& route,float distance){if(route.empty())return {};for(size_t i=1;i<route.size();++i){float length=mag(route[i]-route[i-1]);if(distance<=length)return route[i-1]+(route[i]-route[i-1])*(distance/std::max(.001f,length));distance-=length;}return route.back();}

}
const char* Tejo::label(size_t k)const{static const char* n[]={"STEALTH DRONE","SPECIAL DELIVERY","GUIDED SALVO","ARMAGEDDON"};return k<4?n[k]:"";}
std::string Tejo::hint()const{
    if(remote_)return "FIRE to pulse | Jump to hop | C to exit";
    if(selected_==AbilityE)return "FIRE to mark up to two targets | ALT FIRE to confirm";
    if(selected_==AbilityX)return xOrigin_?"FIRE to confirm direction | ALT FIRE to clear origin":"FIRE to select origin";
    if(selected_==AbilityQ)return "FIRE to stick | ALT FIRE to bounce once";
    return {};
}
void Tejo::refill(){selected_=castSlot_=-1;c_=q_=1;e_=2;nextId_=1;droneId_=0;equip_=cast_=deploy_=droneLeft_=droneWind_=jumpVel_=selfDamage_=0;droneHP_=42;remote_=previousFire_=previousAlt_=droneMoving_=wasJump_=false;scanAge_=-1;scanId_=0;ultimate={9,9,false};recharge={};restored_.reset();target_.reset();xOrigin_.reset();marks_.clear();grenades_.clear();salvos_.clear();segments_.clear();thrown.clear();markers.clear();events.clear();pulses.clear();show();}
void Tejo::drop(){const bool restore=remote_;const Vec3 look=restoreLook_;refill();if(restore)restored_=look;events.push_back({"reset"});}
void Tejo::killed(bool){if(!ultimate.active)ultimate.now=std::min(ultimate.now+1,ultimate.most);show();}
float Tejo::takeSelfDamage(){return std::exchange(selfDamage_,0.f);}
std::optional<Vec3> Tejo::takeViewRestore(){return std::exchange(restored_,std::nullopt);}
void Tejo::push(Command& c,const Player&,const World&,float)const{if(remote_||deploy_>0){c.forward=0;c.side=0;c.jumpHeld=false;c.jump=false;c.top=0;}}
void Tejo::cancel(){if(selected_>=0){static const char* n[]={"C.cancel","Q.cancel","E.cancel","X.cancel"};events.push_back({n[selected_]});}selected_=-1;equip_=0;target_.reset();xOrigin_.reset();marks_.clear();}
void Tejo::after(int slot,float duration){selected_=-1;castSlot_=slot;cast_=duration;target_.reset();xOrigin_.reset();marks_.clear();}
void Tejo::choose(int k){if(k==selected_||remote_||deploy_>0||cast_>0)return;if((k==AbilityC&&!c_)||(k==AbilityQ&&!q_)||(k==AbilityE&&!e_)||(k==AbilityX&&(ultimate.active||ultimate.now<ultimate.most)))return;cancel();selected_=k;static const float t[]={.8f,.5f,.7f,.6f};equip_=t[k];static const char* n[]={"C.equip","Q.equip","E.equip","X.equip"};events.push_back({n[k]});}
void Tejo::endDrone(const char* event){if(!(remote_||deploy_>0))return;events.push_back({event,droneId_,drone_});if(remote_)restored_=restoreLook_;events.push_back({"C.outro"});remote_=false;deploy_=droneWind_=0;after(AbilityC,.5f);}
void Tejo::hurtUtility(int id,float damage){if(remote_&&id==droneId_&&damage>0){droneHP_-=damage;if(droneHP_<=0)endDrone("C.destroy");show();}}
void Tejo::hurtPlayer(){if(remote_||deploy_>0){endDrone("C.destroy");show();}}
std::vector<Vec3> Tejo::mapMarks()const{if(selected_==AbilityE)return marks_;if(selected_==AbilityX&&xOrigin_)return {*xOrigin_};return {};}
// Only the second Armageddon click is planar direction selection, not ground placement.
std::optional<Vec3> Tejo::directionMapPoint(Vec3 cursor)const{
    if(selected_!=AbilityX||!xOrigin_||!std::isfinite(cursor.x)||!std::isfinite(cursor.y))return {};
    cursor.z=xOrigin_->z;return cursor;
}
std::optional<Vec3> Tejo::strikeDirection()const{if(xOrigin_&&target_&&xy(*target_-*xOrigin_)>1)return planar(*target_-*xOrigin_);return {};}
void Tejo::moveDrone(const AbilityInput& in,const World& world,float dt,bool edge){
    droneLeft_-=dt;
    if(in.leaves||in.clicked[AbilityC]){endDrone("C.destroy");return;}
    if(droneWind_>0){
        droneWind_-=dt;
        const float phase=std::clamp((.4f-droneWind_)/.15f,0.f,1.f);
        Vec3 aim=droneWindOrigin_+Vec3{0,0,200.f*phase};auto wall=world.raycast(drone_,aim,true);if(!wall.found)drone_=aim;
        if(droneWind_<=0){scanAge_=0;scanPos_=drone_;scanId_=droneId_;endDrone("C.pulse");}return;
    }
    if(droneLeft_<=0){endDrone("C.destroy");return;}
    if(edge){droneWindOrigin_=drone_;droneWind_=.4f;events.push_back({"C.windup",droneId_,drone_});return;}
    const float yaw=in.moves.yaw;
    Vec3 delta{std::cos(yaw)*in.moves.forward-std::sin(yaw)*in.moves.side,std::sin(yaw)*in.moves.forward+std::cos(yaw)*in.moves.side,0};
    droneMoving_=mag(delta)>.01f;if(droneMoving_)droneDir_=unit(delta);
    if(mag(delta)>1)delta=unit(delta);
    // MovementBonusRun/Walk are 1.35 in Buff_Cashew_4_SpiderBot_SpeedBoost.
    // Base run 675 is the engine's knife speed; original drone capsule radius40 and half height60.
    auto next=drone_+delta*(droneSpeed*(in.moves.walk?.52f:1.f)*dt);
    const auto wall=world.raycast(drone_,next,true);
    if(!wall.found&&world.deeper(next-Vec3{0,0,25},40,120).background<=1.f)drone_=next;
    else if(wall.found)drone_=drone_+(next-drone_)*std::max(0.f,wall.t-.02f);
    auto floor=world.raycast(drone_+Vec3{0,0,60},drone_-Vec3{0,0,180},true);
    const bool grounded=floor.found&&floor.n.z>.4f&&std::fabs((60.f-240.f*floor.t)+25.f)<40;
    if(in.moves.jumpHeld&&!wasJump_&&grounded&&jumpVel_<=0){jumpVel_=droneJump;events.push_back({"C.jump",droneId_,drone_});}
    if(jumpVel_>0||!grounded){jumpVel_-=980.f*dt;Vec3 up=drone_+Vec3{0,0,jumpVel_*dt};auto vert=world.raycast(drone_,up,true);if(!vert.found)drone_=up;else {drone_=drone_+(up-drone_)*vert.t+vert.n*25.f;if(jumpVel_<0)events.push_back({"C.land",droneId_,drone_});jumpVel_=0;}}
    else if(floor.found){drone_.z+=60-240*floor.t+25;jumpVel_=0;}
    wasJump_=in.moves.jumpHeld;
}
void Tejo::step(const AbilityInput& in,const Player& p,const World& w,float dt){
    const bool edge=in.fire&&!previousFire_,alt=in.burst&&!previousAlt_;
    equip_=std::max(0.f,equip_-dt);cast_=std::max(0.f,cast_-dt);
    if(remote_)moveDrone(in,w,dt,edge);
    else if(deploy_>0){deploy_-=dt;if(deploy_<=0){deploy_=0;remote_=true;droneLeft_=droneLife;events.push_back({"C.possess",droneId_,drone_});}}
    else if(cast_<=0){
        if(in.leaves)cancel();
        for(int k=0;k<kAbilities;++k)if(in.clicked[k])choose(k);
        if(mapTargeting()){
            target_.reset();if(in.mapTarget&&(selected_==AbilityX&&xOrigin_||xy(*in.mapTarget-p.pos)<=mapRange()))target_=in.mapTarget;
            if(selected_==AbilityE){
                // Moving out of range must never relocate or silently consume a previously selected mark.
                std::erase_if(marks_,[&](Vec3 m){return xy(m-p.pos)>4500.f;});
                if(equip_<=0&&edge&&target_){auto i=std::find_if(marks_.begin(),marks_.end(),[&](Vec3 m){return xy(m-*target_)<120;});if(i!=marks_.end()){marks_.erase(i);events.push_back({"E.unmark"});}else if(int(marks_.size())<std::min(e_,2)){marks_.push_back(*target_);events.push_back({"E.mark"});}}
                if(equip_<=0&&alt&&!marks_.empty()){
                    int launched=0;for(size_t i=0;i<marks_.size();++i){const Vec3 m=marks_[i],origin=p.pos+Vec3{0,0,200};auto route=virtualSalvoRoute(w,origin,m);if(route.empty())continue;
                        int id=nextId_++;float distance=routeDistance(route),travel=std::max(.35f,distance/1500.f)+float(launched)*.15f+.15f;
                        Salvo s{id,origin,m,origin,origin,0,travel};s.route=std::move(route);s.distance=distance;s.second=launched>0;salvos_.push_back(std::move(s));++launched;events.push_back({"E.fly",id,origin});}
                    if(launched>0){if(!endless)e_-=launched;events.push_back({"E.fire"});after(AbilityE,.92f);}
                }
            }else if(equip_<=0){
                if(alt&&xOrigin_){xOrigin_.reset();events.push_back({"X.unmark"});}
                else if(edge&&target_&&!xOrigin_){xOrigin_=target_;events.push_back({"X.mark"});}
                else if(edge&&xOrigin_&&target_){if(auto dir=strikeDirection()){
                    for(int i=0;i<16;++i){Vec3 m=*xOrigin_+*dir*(200.f*i);segments_.push_back({nextId_++,m,*dir,0,3.08f+.25f*i});events.push_back({"X.warn",segments_.back().id,m});}
                    if(!endless)ultimate.now=0;ultimate.active=true;events.push_back({"X.fire"});after(AbilityX,1.f);
                }}
            }
        }else if(selected_==AbilityC&&equip_<=0&&edge){
            const Vec3 d=planar(in.look);Vec3 start=p.pos+Vec3{0,0,25};Vec3 desired=start+d*400;auto wall=w.raycast(start,desired,true);drone_=wall.found?start+(desired-start)*std::max(0.f,wall.t-.05f):desired;
            auto floor=w.raycast(drone_+Vec3{0,0,100},drone_-Vec3{0,0,300},true);if(floor.found&&floor.n.z>.4f)drone_.z+=100-400*floor.t+25;restoreLook_=in.look;droneDir_=d;droneId_=nextId_++;droneHP_=42;if(!endless)--c_;events.push_back({"C.deploy",droneId_,drone_});deploy_=.3f;
        }else if(selected_==AbilityQ&&equip_<=0&&(edge||alt)){
            auto d=unit(in.look);auto a=in.eye+d*40;int id=nextId_++;grenades_.push_back({id,a,a,d*qSpeed,0,0,alt?1:0,false});events.push_back({"Q.cast"});events.push_back({"Q.fly",id,a});if(!endless)--q_;after(AbilityQ,.4f);
        }
    }
    for(auto& g:grenades_){
        g.age+=dt;
        if(g.stuck){
            g.wind+=dt;if(g.wind>=.9f){PracticePulse concussion{PracticePulse::Concuss,g.pos,{},grenadeRadius,0,2.5f,"Tejo:Q"};pulses.push_back(concussion);PracticePulse damage{PracticePulse::Area,g.pos,{},grenadeRadius,35,0,"Tejo:Q"};damage.damageInner=125;damage.minimumDamage=20;pulses.push_back(damage);float d=mag(p.pos+Vec3{0,0,110}-g.pos);if(d<=grenadeRadius)selfDamage_+=falloff(d,125,grenadeRadius,35,20);events.push_back({"Q.burst",g.id,g.pos});g.age=99;}
        }else{
            g.before=g.pos;g.vel.z-=qGravity*dt;auto nxt=g.pos+g.vel*dt;auto hit=w.raycast(g.pos,nxt,true);
            if(hit.found){g.pos=g.pos+(nxt-g.pos)*hit.t+hit.n*3;
                if(g.bounces>0){--g.bounces;g.vel=bounceQ(g.vel,hit.n);events.push_back({"Q.bounce",g.id,g.pos});}
                else{g.stuck=true;g.vel=hit.n;events.push_back({"Q.stick",g.id,g.pos});}
            }else g.pos=nxt;
            if(g.age>=3&&!g.stuck){events.push_back({"Q.fizzle",g.id,g.pos});g.age=99;}
        }
    }
    std::erase_if(grenades_,[](const Grenade& g){return g.age>=99;});
    for(auto& s:salvos_){
        s.age+=dt;s.before=s.pos;
        if(!s.landed){const float cruise=std::max(.1f,s.travel-.15f);if(s.age<cruise)s.pos=routePosition(s.route,s.distance*std::clamp(s.age/cruise,0.f,1.f));else s.pos=s.at+Vec3{0,0,200.f*(1-std::clamp((s.age-cruise)/.15f,0.f,1.f))};if(s.age>=s.travel){s.landed=true;events.push_back({s.second?"E.land2":"E.land",s.id,s.at});}}
        while(s.landed&&s.ticks<3&&s.age>=s.travel+1.25f+.8f*s.ticks){++s.ticks;PracticePulse pulse{PracticePulse::Area,s.at+Vec3{0,0,100},{},salvoRadius,65,0,"Tejo:E"};pulse.damageInner=250;pulse.minimumDamage=50;pulses.push_back(pulse);float d=mag(p.pos+Vec3{0,0,110}-pulse.at);if(d<=salvoRadius)selfDamage_+=falloff(d,250,salvoRadius,65,50);events.push_back({"E.burst",s.id,s.at});}
        if(s.ticks==3){events.push_back({"E.close",s.id,s.at});s.ticks=4;}
    }
    std::erase_if(salvos_,[](const Salvo& s){return s.ticks>=4;});
    for(auto& s:segments_){s.age+=dt;while(s.ticks<4&&s.age>=s.next){if(!s.warned){s.warned=true;events.push_back({"X.explode",s.id,s.at});}PracticePulse hit{PracticePulse::Fire,s.at,s.dir,200.f,60.f,0,"Tejo:X"};hit.innerRange=600;hit.effectRadius=4000;pulses.push_back(hit);Vec3 d=p.pos-s.at;float along=d.x*s.dir.x+d.y*s.dir.y,side=d.x*s.dir.y-d.y*s.dir.x;if(along>=0&&along<200&&std::fabs(side)<600&&std::fabs(d.z)<4000)selfDamage_+=60;++s.ticks;s.next+=.25f;}if(s.ticks==4){events.push_back({"X.close",s.id,s.at});s.ticks=5;}}
    std::erase_if(segments_,[](const Segment& s){return s.ticks>=5;});if(segments_.empty())ultimate.active=false;
    // Original 12.00 scan sweeps 1600 units over .7s; one annular pulse per game step, not an instant full-map snapshot.
    if(scanAge_>=0){const float inner=dronePulse*scanAge_/.7f;scanAge_+=dt;const float outer=dronePulse*std::min(1.f,scanAge_/.7f);
        PracticePulse r{PracticePulse::Recon,scanPos_,{},outer,0,2.f,"Tejo:C"};r.innerRange=inner-.001f;pulses.push_back(r);
        PracticePulse d{PracticePulse::Suppression,scanPos_,{},outer,0,8.f,"Tejo:C"};d.innerRange=inner-.001f;pulses.push_back(d);
        if(scanAge_>=.7f){events.push_back({"C.scanEnd",scanId_,scanPos_});scanAge_=-1;}}
    previousFire_=in.fire;previousAlt_=in.burst;show();
}
void Tejo::show(){
    slots[AbilityC]={c_,1,c_>0||remote_,selected_==AbilityC||remote_};
    slots[AbilityQ]={q_,1,q_>0,selected_==AbilityQ};
    slots[AbilityE]={e_,2,e_>0,selected_==AbilityE};
    slots[AbilityX]={ultimate.now>=ultimate.most?1:0,1,ultimate.now>=ultimate.most||ultimate.active,selected_==AbilityX||ultimate.active};
    timer=remote_?Timer{std::max(0.f,droneLeft_),droneLife}:Timer{};thrown.clear();markers.clear();
    if(remote_||deploy_>0){Thrown t{droneId_,drone_,drone_,droneDir_,0};t.slot=AbilityC;t.worldAnim=droneWind_>0?"world.detonate":jumpVel_>0?"world.jump":droneMoving_?"world.run":"world.idle";t.age=droneLife-droneLeft_;thrown.push_back(t);}
    for(const auto& g:grenades_){Thrown t{g.id,g.pos,g.before,g.vel,g.age};t.slot=AbilityQ;thrown.push_back(t);}
    for(const auto& s:salvos_)if(!s.landed){Thrown t{s.id,s.pos,s.before,unit(s.pos-s.before),s.age};t.slot=AbilityE;thrown.push_back(t);}
}



