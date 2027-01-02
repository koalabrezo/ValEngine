#include "game/abilities/viper.h"
#include <algorithm>
#include <cmath>
#include <utility>
namespace{
float length(Vec3 p){return std::sqrt(dot(p,p));}float xy(Vec3 p){return std::hypot(p.x,p.y);}Vec3 unit(Vec3 p){return p*(1.f/std::max(.001f,length(p)));}
constexpr float acidLife=6.5f,gasRadius=450.f,wallHeight=675.f;
bool nearCell(Vec3 p,Vec3 c,float radius=142.f,float height=180.f){return xy(p-c)<=radius&&std::abs(p.z-c.z)<height;}
}
const char* Viper::label(size_t k)const{static const char* names[]={"SNAKE BITE","POISON CLOUD","TOXIC SCREEN","VIPER'S PIT"};return k<4?names[k]:"";}
void Viper::refill(){selected_=castSlot_=-1;c_=1;orbId_=-1;orbPlaced_=cloudOn_=screenPlaced_=screenOn_=wasFire_=wasAlt_=false;equip_=cast_=drainAge_=qCooldown_=eCooldown_=qAge_=eAge_=screenAge_=selfDamage_=outside_=pitAge_=0;fuel_=1;ultimate={9,9,false};flying_.clear();acid_.clear();valves_.clear();pit_.clear();clouds.clear();walls.clear();events.clear();pulses.clear();show();}
void Viper::drop(){refill();events.push_back({"reset"});}
void Viper::killed(bool){if(!ultimate.active)ultimate.now=std::min(ultimate.now+1,ultimate.most);show();}
float Viper::takeSelfDamage(){return std::exchange(selfDamage_,0.f);}
void Viper::cancel(){if(selected_>=0){static const char* names[]={"C.cancel","Q.cancel","E.cancel","X.cancel"};events.push_back({names[selected_]});}selected_=-1;equip_=0;}
void Viper::after(int k,float t){selected_=-1;castSlot_=k;cast_=t;}
void Viper::select(int k){if(k==selected_||cast_>0||(k==AbilityC&&c_<=0)||(k==AbilityQ&&(orbPlaced_||std::any_of(flying_.begin(),flying_.end(),[](const Flight& f){return f.slot==AbilityQ;})))||(k==AbilityE&&screenPlaced_)||(k==AbilityX&&(ultimate.active||ultimate.now<ultimate.most)))return;cancel();selected_=k;equip_=k==AbilityC?1.0f:k==AbilityX?.9f:.65f;static const char* n[]={"C.equip","Q.equip","E.equip","X.equip"};events.push_back({n[k]});}
void Viper::setCloud(bool on){if(on==cloudOn_||!orbPlaced_)return;cloudOn_=on;qAge_=0;if(on)events.push_back({"Q.open",orbId_,orb_});else{qCooldown_=5;events.push_back({"Q.close",orbId_,orb_});}}
void Viper::setScreen(bool on){if(on==screenOn_||!screenPlaced_)return;screenOn_=on;eAge_=0;if(!on)eCooldown_=5;for(const auto& v:valves_)if(v.start<=screenAge_)events.push_back({on?"E.open":"E.close",v.id,v.pos});}
// Original patch cells are 200 uu; expand only across connected floor, including reachable height transitions.
void Viper::spread(Patch& f,const World& w,int maximum,float radius,float speed){
    f.cells.push_back({nextId_++,f.pos,0,false});
    const Vec3 dirs[]={{200,0,0},{-200,0,0},{0,200,0},{0,-200,0}};
    for(size_t i=0;i<f.cells.size()&&int(f.cells.size())<maximum;i++)for(Vec3 d:dirs){
        const Vec3 raw=f.cells[i].pos+d;if(xy(raw-f.pos)>radius)continue;
        auto floor=w.raycast(raw+Vec3{0,0,120},raw-Vec3{0,0,240},true);if(!floor.found||floor.n.z<.5f)continue;
        Vec3 cell=raw+Vec3{0,0,120-360*floor.t};if(std::abs(cell.z-f.cells[i].pos.z)>70||w.raycast(f.cells[i].pos+Vec3{0,0,65},cell+Vec3{0,0,65}).found)continue;
        if(std::any_of(f.cells.begin(),f.cells.end(),[&](const Cell& c){return xy(c.pos-cell)<15&&std::abs(c.pos.z-cell.z)<70;}))continue;
        f.cells.push_back({nextId_++,cell,f.cells[i].starts+200/speed,false});if(int(f.cells.size())>=maximum)break;
    }
}
void Viper::openPit(Vec3 at,const World& w){Patch p{at};spread(p,w,65,1000,1000);pit_=std::move(p.cells);pitAge_=outside_=0;ultimate.active=true;if(!endless)ultimate.now=0;}
void Viper::closePit(){for(const auto& c:pit_)if(c.active)events.push_back({"X.outro",c.id,c.pos});events.push_back({"X.close"});pit_.clear();ultimate.active=false;outside_=pitAge_=0;}
void Viper::step(const AbilityInput& in,const Player& p,const World& w,float dt){
    cast_=std::max(0.f,cast_-dt);equip_=std::max(0.f,equip_-dt);qCooldown_=std::max(0.f,qCooldown_-dt);eCooldown_=std::max(0.f,eCooldown_-dt);
    if(in.leaves)cancel();const bool left=in.fire&&!wasFire_,right=in.burst&&!wasAlt_;
    if(in.useClicked&&orbPlaced_&&!cloudOn_&&length(in.eye-orb_)<=440&&w.sees(in.eye,orb_+Vec3{0,0,20})){events.push_back({"Q.pickup",orbId_,orb_});orbPlaced_=false;orbId_=-1;qCooldown_=0;}
    if(cast_<=0){for(int k=0;k<kAbilities;k++)if(in.clicked[k]){
        if(k==AbilityQ&&orbPlaced_){if(cloudOn_||(qCooldown_<=0&&fuel_>=.3f))setCloud(!cloudOn_);}
        else if(k==AbilityE&&screenPlaced_){if(screenOn_||(eCooldown_<=0&&fuel_>=.3f))setScreen(!screenOn_);}
        else select(k);
    }
    if(selected_>=0&&equip_<=0&&(left||(selected_==AbilityQ&&right))){const auto d=unit(in.look);const int k=selected_,id=nextId_++;Vec3 at=in.eye+d*40;
        if(k==AbilityC){flying_.push_back({id,k,at,at,d*2900});events.push_back({"C.fire"});events.push_back({"C.fly",id,at});if(!endless)--c_;after(k,.65f);}
        else if(k==AbilityQ){Vec3 v=d*(right?650.f:1500.f);v.z+=right?180.f:100.f;orbId_=id;flying_.push_back({id,k,at,at,v});events.push_back({right?"Q.underhand":"Q.fire"});events.push_back({"Q.fly",id,at});after(k,.55f);}
        else if(k==AbilityE){screenPlaced_=true;screenAge_=0;screenDir_=unit(Vec3{d.x,d.y,0});valves_.clear();for(int i=0;i<=30;i++){
                auto raw=p.pos+screenDir_*(200.f*(i+1));auto floor=w.raycast(raw+Vec3{0,0,600},raw-Vec3{0,0,1000},true);if(!floor.found||floor.n.z<.5f)continue;
                Vec3 spot=raw+Vec3{0,0,600-1600*floor.t};valves_.push_back({nextId_++,spot,200.f*i/5000.f});}
            events.push_back({"E.fire"});after(k,.65f);}
        else{auto hit=w.raycast(in.eye,in.eye+d*650,true);Vec3 ground=p.pos;if(hit.found&&hit.n.z>.5f)ground=in.eye+d*(650*hit.t);else{auto floor=w.raycast(at+Vec3{0,0,80},at-Vec3{0,0,350},true);if(floor.found&&floor.n.z>.5f)ground=at+Vec3{0,0,80-430*floor.t};}openPit(ground,w);events.push_back({"X.fire"});after(k,1.3f);}
    }}
    for(auto& f:flying_){f.before=f.pos;f.age+=dt;f.vel.z-=980.f*(f.slot==AbilityC?.45f:1.f)*dt;const Vec3 next=f.pos+f.vel*dt;auto hit=w.raycast(f.pos,next,true);if(!hit.found)f.pos=next;else{
        f.pos=f.pos+(next-f.pos)*hit.t+hit.n*4;float n=dot(f.vel,hit.n);float bounce=f.slot==AbilityC?.35f:.48f;f.vel=(f.vel-hit.n*n)*bounce-hit.n*n*bounce;
        if(hit.n.z>.45f&&(f.slot==AbilityC||length(f.vel)<180.f||f.age>3)){
            if(f.slot==AbilityC){Patch x{f.pos};spread(x,w,36,600,1500);acid_.push_back(std::move(x));events.push_back({"C.impact",f.id,f.pos});}
            else{orb_=f.pos;orbPlaced_=true;events.push_back({"Q.land",f.id,f.pos});}f.age=99;
        }}if(f.age>10&&f.age<99){events.push_back({f.slot==AbilityC?"C.impact":"Q.pickup",f.id,f.pos});f.age=99;}}
    std::erase_if(flying_,[](const Flight& f){return f.age>=99;});
    const float prev=screenAge_;if(screenPlaced_)screenAge_+=dt;for(const auto& v:valves_)if(v.start>=prev&&v.start<screenAge_){events.push_back({"E.land",v.id,v.pos});if(screenOn_)events.push_back({"E.open",v.id,v.pos});}
    if(cloudOn_||screenOn_){drainAge_+=dt;if(!endless)fuel_=std::max(0.f,fuel_-dt*(drainAge_<2?.066667f:.083333f)*((cloudOn_&&screenOn_)?1.5f:1.f));if(fuel_<=0){setCloud(false);setScreen(false);}}
    else{drainAge_=0;fuel_=std::min(1.f,fuel_+dt*.05f);}qAge_+=dt;eAge_+=dt;
    if(cloudOn_&&qAge_>.2f){PracticePulse poison{PracticePulse::Decay,orb_,{},gasRadius,dt*10,0,"Viper:Q"};poison.effectRadius=gasRadius;pulses.push_back(poison);}
    if(screenOn_&&eAge_>.2f){PracticePulse poison{PracticePulse::Decay,valves_.empty()?p.pos:valves_.front().pos,{},160,dt*10,0,"Viper:E"};poison.effectRadius=wallHeight;for(const auto& v:valves_)if(v.start<=screenAge_)poison.coverage.push_back(v.pos);if(!poison.coverage.empty())pulses.push_back(std::move(poison));}
    for(auto& f:acid_){f.age+=dt;f.tick+=dt;for(auto& c:f.cells)if(!c.active&&f.age>=c.starts){c.active=true;events.push_back({"C.cell",c.id,c.pos});}if(f.tick>=.08f&&f.age<=acidLife){int count=int(f.tick/.08f);f.tick-=count*.08f;PracticePulse a{PracticePulse::Acid,f.pos,{},142.f,float(count),2,"Viper:C"};a.effectRadius=180;for(const auto& c:f.cells)if(c.active)a.coverage.push_back(c.pos);if(!a.coverage.empty()){if(std::any_of(a.coverage.begin(),a.coverage.end(),[&](Vec3 c){return nearCell(p.pos,c);}))selfDamage_+=count;pulses.push_back(std::move(a));}}if(f.age>=acidLife)for(auto& c:f.cells)if(c.active){events.push_back({"C.cellEnd",c.id,c.pos});c.active=false;}}
    std::erase_if(acid_,[](const Patch& p){return p.age>=acidLife;});
    if(ultimate.active){pitAge_+=dt;bool inside=false;for(auto& c:pit_)if(pitAge_>=c.starts){if(!c.active){c.active=true;bool edge=true;int n=0;for(const auto& a:pit_)if(std::abs(xy(a.pos-c.pos)-200)<1)++n;edge=n<4;if(edge)events.push_back({"X.edge",c.id,c.pos});}if(nearCell(p.pos,c.pos,160,350))inside=true;}
        outside_=inside?std::max(0.f,outside_-dt*8/25):outside_+dt;if(outside_>=8)closePit();else{PracticePulse poison{PracticePulse::Decay,pit_.front().pos,{},142,dt*15,0,"Viper:X"};poison.effectRadius=350;for(const auto& c:pit_)if(c.active)poison.coverage.push_back(c.pos);if(!poison.coverage.empty())pulses.push_back(std::move(poison));}}
    wasFire_=in.fire;wasAlt_=in.burst;show();
}
bool Viper::screenContains(Vec3 at)const{if(!screenOn_)return false;for(size_t i=1;i<valves_.size();i++){const Vec3 a=valves_[i-1].pos,b=valves_[i].pos,d=b-a;if(valves_[i].start>screenAge_||xy(d)>210)continue;const float denom=d.x*d.x+d.y*d.y;if(denom<1)continue;const float t=((at.x-a.x)*d.x+(at.y-a.y)*d.y)/denom;if(t>=0&&t<=1){Vec3 q=a+d*t;if(xy(at-q)<=75&&at.z>=q.z&&at.z<=q.z+675*std::clamp(eAge_/.75f,0.f,1.f))return true;}}return false;}
bool Viper::pitContains(Vec3 at)const{return std::any_of(pit_.begin(),pit_.end(),[&](const Cell& c){return c.active&&nearCell(at,c.pos,160,350);});}
void Viper::show(){
    slots[AbilityC]={c_,1,c_>0,selected_==AbilityC};slots[AbilityQ]={1,1,orbPlaced_?(cloudOn_||qCooldown_<=0&&fuel_>=.3f):orbId_<0,selected_==AbilityQ||cloudOn_};slots[AbilityE]={1,1,screenPlaced_?(screenOn_||eCooldown_<=0&&fuel_>=.3f):true,selected_==AbilityE||screenOn_};slots[AbilityX]={ultimate.now>=ultimate.most?1:0,1,ultimate.active||ultimate.now>=ultimate.most,selected_==AbilityX||ultimate.active};timer=ultimate.active&&outside_>0?Timer{8-outside_,8}:Timer{fuel_*100,100};
    thrown.clear();clouds.clear();walls.clear();groundPatches.clear();for(const auto& f:acid_)for(const auto& c:f.cells)if(c.active)groundPatches.push_back({c.pos,std::clamp((acidLife-f.age)*2.f,0.f,1.f)});for(const auto& f:flying_)if(f.slot==AbilityQ){Thrown t{f.id,f.pos,f.before,f.vel,f.age};t.slot=f.slot;thrown.push_back(t);}if(orbPlaced_){Thrown t{orbId_,orb_,orb_,{1,0,0},qAge_};t.slot=AbilityQ;thrown.push_back(t);}
    if(cloudOn_){SmokeCloud s{orbId_,orb_,qAge_,gasRadius,10000};s.rise=.75f;clouds.push_back(s);}
    if(screenOn_)for(size_t i=1;i<valves_.size();i++)if(valves_[i].start<=screenAge_&&xy(valves_[i].pos-valves_[i-1].pos)<210){Vec3 a=valves_[i-1].pos,b=valves_[i].pos;float scale=std::clamp(eAge_/.75f,0.f,1.f);walls.push_back({a,b,wallHeight*scale});Thrown t{valves_[i-1].id,a,a,b-a,eAge_};t.slot=AbilityE;t.worldAnim="gaswall";t.worldScale=scale;thrown.push_back(t);}
    const Vec3 dirs[]={{200,0,0},{-200,0,0},{0,200,0},{0,-200,0}};for(const auto& c:pit_)if(c.active)for(Vec3 d:dirs){Vec3 n=c.pos+d;if(std::none_of(pit_.begin(),pit_.end(),[&](const Cell& a){return a.active&&xy(a.pos-n)<15;})){Vec3 edge=c.pos+d*.5f,side{-d.y*.5f,d.x*.5f,0};walls.push_back({edge-side,edge+side,350});Thrown t{c.id,edge-side,edge-side,side*2,pitAge_};t.slot=AbilityE;t.worldAnim="pitwall";t.worldScale=(350.f/675.f)*std::clamp((pitAge_-c.starts)*2,0.f,1.f);thrown.push_back(t);}}
}