#include "game/abilities/viper.h"
#include <algorithm>
#include <cmath>
#include <utility>
namespace{
float length(Vec3 p){return std::sqrt(dot(p,p));}float xy(Vec3 p){return std::hypot(p.x,p.y);}Vec3 unit(Vec3 p){return p*(1.f/std::max(.001f,length(p)));}
constexpr float acidLife=6.5f,gasRadius=450.f,wallHeight=675.f;
// Cooked Ability_Pandemic_4/E: Activate -> delay .5 -> InitialDrainFuel 2s -> ConstantDrainFuel (first deactivation input).
constexpr float fuelDelay=.5f,minActive=2.5f,cloudDelay=.6f,wallDelay=1.f;
bool nearCell(Vec3 p,Vec3 c,float radius=142.f,float height=180.f){return xy(p-c)<=radius&&std::abs(p.z-c.z)<height;}
}
const char* Viper::label(size_t k)const{static const char* names[]={"SNAKE BITE","POISON CLOUD","TOXIC SCREEN","VIPER'S PIT"};return k<4?names[k]:"";}
void Viper::refill(){selected_=castSlot_=-1;c_=1;orbId_=-1;orbPlaced_=cloudOn_=screenPlaced_=screenOn_=wasFire_=wasAlt_=false;equip_=cast_=drainAge_=qCooldown_=eCooldown_=qAge_=eAge_=screenAge_=selfDamage_=outside_=pitAge_=0;fuel_=1;pitHold_=qClose_=eClose_=0;screenFlightId_=previewSlot_=-1;previewLine_.clear();previewPit_.reset();previewEnd_.reset();ultimate={9,9,false};flying_.clear();acid_.clear();valves_.clear();pit_.clear();clouds.clear();walls.clear();events.clear();pulses.clear();show();}
void Viper::drop(){refill();events.push_back({"reset"});}
void Viper::killed(bool){if(!ultimate.active)ultimate.now=std::min(ultimate.now+1,ultimate.most);show();}
float Viper::takeSelfDamage(){return std::exchange(selfDamage_,0.f);}
void Viper::cancel(){if(selected_>=0){static const char* names[]={"C.cancel","Q.cancel","E.cancel","X.cancel"};events.push_back({names[selected_]});}selected_=-1;equip_=0;}
void Viper::after(int k,float t){selected_=-1;castSlot_=k;cast_=t;}
void Viper::select(int k){if(k==selected_||cast_>0||(k==AbilityC&&c_<=0)||(k==AbilityQ&&(orbPlaced_||std::any_of(flying_.begin(),flying_.end(),[](const Flight& f){return f.slot==AbilityQ;})))||(k==AbilityE&&screenPlaced_)||(k==AbilityX&&(ultimate.active||ultimate.now<ultimate.most)))return;cancel();selected_=k;equip_=k==AbilityC?.8f:k==AbilityX?.5f:.65f;static const char* n[]={"C.equip","Q.equip","E.equip","X.equip"};events.push_back({n[k]});}
void Viper::setCloud(bool on){if(on==cloudOn_||!orbPlaced_)return;cloudOn_=on;qAge_=0;if(on)qClose_=0;else qClose_=1.2f;if(on)events.push_back({"Q.open",orbId_,orb_});else{qCooldown_=5.5f;events.push_back({"Q.close",orbId_,orb_});}}
void Viper::setScreen(bool on){if(on==screenOn_||!screenPlaced_)return;screenOn_=on;eAge_=0;if(on){eClose_=0;events.push_back({"E.activate"});}else{eCooldown_=5;eClose_=1.8f;events.push_back({"E.deactivate"});}for(auto& v:valves_)if(!on&&v.opened){events.push_back({"E.close",v.id,v.pos});v.opened=false;}}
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
void Viper::openPit(Vec3 at,const World& w,Vec3 feet){Patch p{at};spread(p,w,65,900,225);float far=1;for(const auto& c:p.cells)far=std::max(far,xy(c.pos-feet));for(auto& c:p.cells)c.starts=1.f+5.f*xy(c.pos-feet)/far;pit_=std::move(p.cells);pitAge_=outside_=pitHold_=0;ultimate.active=true;if(!endless)ultimate.now=0;}
void Viper::closePit(){for(const auto& c:pit_)if(c.active)events.push_back({"X.outro",c.id,c.pos});events.push_back({"X.close"});pit_.clear();ultimate.active=false;outside_=pitAge_=0;}
std::vector<Vec3> Viper::valvePath(const Player& p,Vec3 look,const World& w)const{
    std::vector<Vec3> out;Vec3 dir=unit({look.x,look.y,0});if(xy(dir)<.01f)return out;
    // Native projectile samples every 200 uu on a 6000 uu horizontal run, through walls.
    for(int i=0;i<30;i++){Vec3 raw=p.pos+dir*(200.f*(i+1));float travel=200.f*(i+1);float aimZ=travel*look.z/std::max(.1f,xy(look));Vec3 scan=raw;scan.z=p.pos.z+std::clamp(aimZ,-800.f,1800.f);auto floor=w.raycast(scan+Vec3{0,0,600},scan-Vec3{0,0,1000},true);if(!floor.found||floor.n.z<.5f)continue;Vec3 spot=scan+Vec3{0,0,600-1600*floor.t};out.push_back(spot);}
    return out;
}
std::optional<Vec3> Viper::pitTarget(const AbilityInput& in,const Player& p,const World& w)const{
    Vec3 d=unit(in.look);Vec3 raw=p.pos+unit(Vec3{d.x,d.y,0})*725;auto ray=w.raycast(in.eye,in.eye+d*725,true);if(ray.found&&ray.n.z>.5f)raw=in.eye+d*(725*ray.t);else if(ray.found){Vec3 hit=in.eye+d*(725*ray.t);raw=hit+ray.n*75;raw.z=p.pos.z;}
    auto floor=w.raycast(raw+Vec3{0,0,110},raw-Vec3{0,0,250},true);if(!floor.found||floor.n.z<.5f)return std::nullopt;raw.z+=110-360*floor.t;if(xy(raw-p.pos)>725.1f||std::abs(raw.z-p.pos.z)>150||w.raycast(p.pos+Vec3{0,0,80},raw+Vec3{0,0,80},true).found)return std::nullopt;return raw;
}
void Viper::updatePreview(const AbilityInput& in,const Player& p,const World& w){
    const int old=previewSlot_;previewLine_.clear();previewPit_.reset();previewEnd_.reset();previewSlot_=-1;
    if(selected_==AbilityE){previewLine_=valvePath(p,in.look,w);if(!previewLine_.empty())previewSlot_=AbilityE;
        // UpdateMinimap native brush: Max2D_Distance 6000 x 175, hidden when |camera pitch| >=86 degrees.
        const Vec3 aim=unit(in.look);if(std::abs(aim.z)<.99756405f)previewEnd_=p.pos+unit({aim.x,aim.y,0})*6000.f;
    }
    if(selected_==AbilityX){previewPit_=pitTarget(in,p,w);if(previewPit_)previewSlot_=AbilityX;}
    if(old!=previewSlot_){if(old>=0)events.push_back({old==AbilityE?"E.previewEnd":"X.previewEnd",900000});if(previewSlot_>=0)events.push_back({previewSlot_==AbilityE?"E.preview":"X.preview",900000,previewSlot_==AbilityE?previewLine_.back():*previewPit_});}
}
float Viper::wallScale(size_t i)const{if(screenOn_)return std::clamp((eAge_-wallDelay-(valves_[i].start*5.f/6.f))/.45f,0.f,1.f);return std::clamp(eClose_,0.f,1.f);}
void Viper::step(const AbilityInput& in,const Player& p,const World& w,float dt){
    qClose_=std::max(0.f,qClose_-dt);eClose_=std::max(0.f,eClose_-dt);if(ultimate.active&&in.down[AbilityX]){pitHold_+=dt;if(pitHold_>=1.f)closePit();}else pitHold_=0;
    cast_=std::max(0.f,cast_-dt);equip_=std::max(0.f,equip_-dt);qCooldown_=std::max(0.f,qCooldown_-dt);eCooldown_=std::max(0.f,eCooldown_-dt);
    if(in.leaves)cancel();const bool left=in.fire&&!wasFire_,right=in.burst&&!wasAlt_;
    if(in.useClicked&&orbPlaced_&&!cloudOn_&&length(in.eye-orb_)<=440&&w.sees(in.eye,orb_+Vec3{0,0,20})){events.push_back({"Q.pickup",orbId_,orb_});orbPlaced_=false;orbId_=-1;qCooldown_=0;}
    if(cast_<=0){for(int k=0;k<kAbilities;k++)if(in.clicked[k]){
        if(k==AbilityQ&&orbPlaced_){if((cloudOn_&&qAge_>=minActive)||(!cloudOn_&&qCooldown_<=0&&fuel_>=.3f))setCloud(!cloudOn_);}
        else if(k==AbilityE&&screenPlaced_){if((screenOn_&&eAge_>=minActive)||(!screenOn_&&eCooldown_<=0&&fuel_>=.3f))setScreen(!screenOn_);}
        else select(k);
    }
    if(selected_>=0&&equip_<=0&&(left||(selected_==AbilityQ&&right))){const auto d=unit(in.look);const int k=selected_,id=nextId_++;Vec3 at=in.eye+d*40;
        if(k==AbilityC){flying_.push_back({id,k,at,at,d*2900});events.push_back({"C.fire"});events.push_back({"C.fly",id,at});if(!endless)--c_;after(k,.65f);}
        else if(k==AbilityQ){Vec3 v=d*(right?650.f:1500.f);v.z+=right?180.f:100.f;orbId_=id;flying_.push_back({id,k,at,at,v});events.push_back({right?"Q.underhand":"Q.fire"});events.push_back({"Q.fly",id,at});after(k,.55f);}
        else if(k==AbilityE){auto path=valvePath(p,d,w);if(path.empty()){wasFire_=in.fire;wasAlt_=in.burst;return;}screenPlaced_=true;screenAge_=0;screenDir_=unit(Vec3{d.x,d.y,0});screenStart_=p.pos+Vec3{0,0,35};screenFlightId_=id;valves_.clear();for(Vec3 spot:path){float starts=xy(spot-p.pos)/5000.f;valves_.push_back({nextId_++,spot,starts});}
            events.push_back({"E.fire"});events.push_back({"E.fly",id,screenStart_});after(k,.65f);}
        else if(auto ground=pitTarget(in,p,w)){openPit(*ground,w,p.pos);events.push_back({"X.fire"});after(k,1.35f);}
    }}
    for(auto& f:flying_){f.before=f.pos;f.age+=dt;f.vel.z-=980.f*(f.slot==AbilityC?.45f:1.f)*dt;const Vec3 next=f.pos+f.vel*dt;auto hit=w.raycast(f.pos,next,true);if(!hit.found)f.pos=next;else{
        f.pos=f.pos+(next-f.pos)*hit.t+hit.n*4;float n=dot(f.vel,hit.n);float bounce=f.slot==AbilityC?.35f:.48f;f.vel=(f.vel-hit.n*n)*bounce-hit.n*n*bounce;
        if(hit.n.z>.45f&&(f.slot==AbilityC||length(f.vel)<180.f||f.age>3)){
            if(f.slot==AbilityC){Patch x{f.pos};spread(x,w,36,600,1500);acid_.push_back(std::move(x));events.push_back({"C.impact",f.id,f.pos});}
            else{orb_=f.pos;orbPlaced_=true;events.push_back({"Q.land",f.id,f.pos});}f.age=99;
        }}if(f.age>10&&f.age<99){events.push_back({f.slot==AbilityC?"C.impact":"Q.pickup",f.id,f.pos});f.age=99;}}
    std::erase_if(flying_,[](const Flight& f){return f.age>=99;});
    const float prev=screenAge_;if(screenPlaced_)screenAge_+=dt;if(screenFlightId_>=0&&!valves_.empty()&&screenAge_>valves_.back().start){events.push_back({"E.flyEnd",screenFlightId_,valves_.back().pos});screenFlightId_=-1;}for(const auto& v:valves_)if(v.start>=prev&&v.start<screenAge_){events.push_back({"E.land",v.id,v.pos});}
    if(cloudOn_||screenOn_){drainAge_+=dt;const bool qDrain=cloudOn_&&qAge_>=fuelDelay,eDrain=screenOn_&&eAge_>=fuelDelay;
        if(!endless&&(qDrain||eDrain))fuel_=std::max(0.f,fuel_-dt*((qDrain&&eDrain)?1.f/8.5f:1.f/12.f));
        if(fuel_<=0){setCloud(false);setScreen(false);}}
    else{drainAge_=0;fuel_=std::min(1.f,fuel_+dt/30.f);}qAge_+=dt;eAge_+=dt;
    if(screenOn_)for(auto& v:valves_)if(!v.opened&&v.start<=screenAge_&&eAge_>=wallDelay+v.start*5.f/6.f){v.opened=true;events.push_back({"E.open",v.id,v.pos});}
    if((cloudOn_&&qAge_>cloudDelay)||qClose_>0){PracticePulse poison{PracticePulse::Decay,orb_,{},gasRadius,dt*10,0,"Viper:Q"};poison.effectRadius=gasRadius;poison.range=gasRadius*(cloudOn_?std::clamp((qAge_-cloudDelay)/1.3f,0.f,1.f):std::clamp(qClose_/1.2f,0.f,1.f));poison.effectRadius=poison.range;pulses.push_back(poison);}
    if((screenOn_&&eAge_>wallDelay)||eClose_>0){PracticePulse poison{PracticePulse::Decay,valves_.empty()?p.pos:valves_.front().pos,{},75,dt*10,0,"Viper:E"};poison.effectRadius=wallHeight;for(size_t i=0;i<valves_.size();++i)if(valves_[i].start<=screenAge_&&wallScale(i)*wallHeight>=110)poison.coverage.push_back(valves_[i].pos);if(!poison.coverage.empty())pulses.push_back(std::move(poison));}
    for(auto& f:acid_){f.age+=dt;f.tick+=dt;for(auto& c:f.cells)if(!c.active&&f.age>=c.starts){c.active=true;events.push_back({"C.cell",c.id,c.pos});}if(f.tick>=.08f&&f.age<=acidLife){int count=int(f.tick/.08f);f.tick-=count*.08f;PracticePulse a{PracticePulse::Acid,f.pos,{},142.f,float(count),2,"Viper:C"};a.effectRadius=180;for(const auto& c:f.cells)if(c.active)a.coverage.push_back(c.pos);if(!a.coverage.empty()){if(std::any_of(a.coverage.begin(),a.coverage.end(),[&](Vec3 c){return nearCell(p.pos,c);}))selfDamage_+=count;pulses.push_back(std::move(a));}}if(f.age>=acidLife&&!f.ended){f.ended=true;for(auto& c:f.cells)if(c.active)events.push_back({"C.cellEnd",c.id,c.pos});}}
    std::erase_if(acid_,[](const Patch& p){return p.age>=acidLife+1.f;});
    if(ultimate.active){pitAge_+=dt;bool inside=false;for(auto& c:pit_)if(pitAge_>=c.starts){if(!c.active){c.active=true;bool edge=true;int n=0;for(const auto& a:pit_)if(std::abs(xy(a.pos-c.pos)-200)<1)++n;edge=n<4;if(edge)events.push_back({"X.edge",c.id,c.pos});}if(nearCell(p.pos,c.pos,160,350))inside=true;}
        outside_=inside?std::max(0.f,outside_-dt*8/25):pitAge_>=6.f?outside_+dt:outside_;if(outside_>=8)closePit();else{PracticePulse poison{PracticePulse::Decay,pit_.front().pos,{},142,dt*10,0,"Viper:X"};poison.effectRadius=350;for(const auto& c:pit_)if(c.active)poison.coverage.push_back(c.pos);if(!poison.coverage.empty())pulses.push_back(std::move(poison));}}
    updatePreview(in,p,w);wasFire_=in.fire;wasAlt_=in.burst;show();
}
bool Viper::screenContains(Vec3 at)const{if(!screenOn_&&eClose_<=0)return false;for(size_t i=1;i<valves_.size();i++){const Vec3 a=valves_[i-1].pos,b=valves_[i].pos,d=b-a;if(valves_[i].start>screenAge_||xy(d)>210)continue;const float denom=d.x*d.x+d.y*d.y;if(denom<1)continue;const float t=((at.x-a.x)*d.x+(at.y-a.y)*d.y)/denom;if(t>=0&&t<=1){Vec3 q=a+d*t;if(xy(at-q)<=75&&at.z>=q.z&&at.z<=q.z+675*wallScale(i-1))return true;}}return false;}
bool Viper::pitContains(Vec3 at)const{return std::any_of(pit_.begin(),pit_.end(),[&](const Cell& c){return c.active&&nearCell(at,c.pos,160,350*std::clamp(pitAge_-c.starts,0.f,1.f));});}
void Viper::show(){
    slots[AbilityC]={c_,1,c_>0,selected_==AbilityC};slots[AbilityQ]={1,1,orbPlaced_?(cloudOn_?qAge_>=minActive:qCooldown_<=0&&fuel_>=.3f):orbId_<0,selected_==AbilityQ||cloudOn_};slots[AbilityE]={1,1,screenPlaced_?(screenOn_?eAge_>=minActive:eCooldown_<=0&&fuel_>=.3f):true,selected_==AbilityE||screenOn_};slots[AbilityX]={ultimate.now>=ultimate.most?1:0,1,ultimate.active||ultimate.now>=ultimate.most,selected_==AbilityX||ultimate.active};timer=ultimate.active&&outside_>0?Timer{8-outside_,8}:Timer{fuel_*100,100};
    thrown.clear();clouds.clear();walls.clear();groundPatches.clear();for(const auto& f:acid_)for(const auto& c:f.cells)if(c.active)groundPatches.push_back({c.pos,std::clamp(acidLife+1.f-f.age,0.f,1.f)});for(const auto& f:flying_){Thrown t{f.id,f.pos,f.before,f.vel,f.age};t.slot=f.slot;thrown.push_back(t);}if(previewSlot_>=0){Vec3 pt=previewSlot_==AbilityE?previewLine_.back():*previewPit_;Thrown t{900000,pt,pt,{1,0,0},0};t.slot=-1;thrown.push_back(t);}if(screenFlightId_>=0){Vec3 pt=screenStart_+screenDir_*std::min(screenAge_*5000.f,6000.f);Thrown t{screenFlightId_,pt,pt,screenDir_,screenAge_};t.slot=-1;thrown.push_back(t);}if(orbPlaced_){Thrown t{orbId_,orb_,orb_,{1,0,0},qAge_};t.slot=AbilityQ;thrown.push_back(t);}
    if(cloudOn_&&qAge_>cloudDelay){SmokeCloud s{orbId_,orb_,qAge_-cloudDelay,gasRadius,10000};s.rise=1.3f;clouds.push_back(s);}else if(qClose_>0){SmokeCloud s{orbId_,orb_,.8f-qClose_*.5f,gasRadius*std::clamp(qClose_/1.2f,0.f,1.f),10000};s.rise=.01f;clouds.push_back(s);}
    if(screenOn_||eClose_>0)for(size_t i=1;i<valves_.size();i++)if(valves_[i].start<=screenAge_&&xy(valves_[i].pos-valves_[i-1].pos)<210){Vec3 a=valves_[i-1].pos,b=valves_[i].pos;float scale=wallScale(i-1);if(scale<=0)continue;walls.push_back({a,b,wallHeight*scale});Thrown t{valves_[i-1].id,a,a,b-a,eAge_};t.slot=AbilityE;t.worldAnim="gaswall";t.worldScale=scale;thrown.push_back(t);}
    const Vec3 dirs[]={{200,0,0},{-200,0,0},{0,200,0},{0,-200,0}};for(const auto& c:pit_)if(c.active)for(Vec3 d:dirs){Vec3 n=c.pos+d;if(std::none_of(pit_.begin(),pit_.end(),[&](const Cell& a){return a.active&&xy(a.pos-n)<15;})){Vec3 edge=c.pos+d*.5f,side{-d.y*.5f,d.x*.5f,0};const float rise=std::clamp(pitAge_-c.starts,0.f,1.f);if(rise<=0)continue;walls.push_back({edge-side,edge+side,350*rise});Thrown t{c.id,edge-side,edge-side,side*2,pitAge_};t.slot=AbilityE;t.worldAnim="pitwall";t.worldScale=(350.f/675.f)*std::clamp((pitAge_-c.starts),0.f,1.f);thrown.push_back(t);}}
}