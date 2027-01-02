#include "game/abilities/reyna.h"
#include <algorithm>
#include <cmath>
#include <utility>
namespace{
float mag(Vec3 v){return std::sqrt(dot(v,v));}
Vec3 unit(Vec3 v){return v*(1.f/std::max(.001f,mag(v)));}
}
const char* Reyna::label(size_t k)const{static const char* names[]={"LEER","DEVOUR","DISMISS","EMPRESS"};return k<4?names[k]:"";}
void Reyna::refill(){charges_=2;leer_=2;selected_=wasFire_=automatic_=pendingEmpress_=orbReady_=false;previewId_=-1;healDelay_=0;castSlot_=-1;equip_=cast_=phase_=ending_=channel_=heal_=extra_=overhealLeft_=channelLost_=0;ultimate={7,7,false};orbs_.clear();eyes_.clear();pulses.clear();thrown.clear();events.clear();show();}
void Reyna::drop(){const bool was=ultimate.active;refill();if(was)events.push_back({"X.end"});events.push_back({"reset"});}
void Reyna::push(Command& c,const Player&,const World&,float)const{if(phase_>0){const float t=std::clamp((1.5f-phase_)/1.5f,0.f,1.f);const float decay=t<.6f?1.f:1.f-(t-.6f)/.4f;c.top*=1.f+(1200.f/675.f-1.f)*decay;}}
void Reyna::killed(bool){if(!ultimate.active&&!pendingEmpress_)ultimate.now=std::min(ultimate.most,ultimate.now+1);show();}
void Reyna::observeKill(Vec3 pos){if(charges_<=0&&!ultimate.active&&!endless)return;orbReady_=true;const Orb o{nextId_++,pos+Vec3{0,0,100},3.f};orbs_.push_back(o);events.push_back({"Q.orb",o.id,o.pos});if(ultimate.active){events.push_back({"X.orb",o.id,o.pos});beginHeal(o,true);}}
void Reyna::beginHeal(Orb o,bool automatic){
    if(channel_>0)endHeal();automatic_=automatic;channelId_=o.id;channelAt_=o.pos;channel_=automatic?2.5f:3.f;channelLost_=0;overhealLeft_=10.f;healDelay_=automatic?0:.1f;
    if(!automatic){events.push_back({"Q.cast"});cast_=0.5f;castSlot_=AbilityQ;events.push_back({"Q.consume",o.id,o.pos});std::erase_if(orbs_,[&](const Orb& x){return x.id==o.id;});if(!endless)--charges_;}
    events.push_back({automatic?"Q.auto":"Q.channel",o.id,o.pos});
}
void Reyna::endHeal(){events.push_back({"Q.end",channelId_,channelAt_});channel_=0;channelId_=0;healDelay_=0;if(!automatic_&&extra_>0)overhealLeft_=10.f;}
float Reyna::takeHealing(){return std::exchange(heal_,0.f);}
float Reyna::absorbTemporary(float damage){if(damage>0&&channel_>0&&!automatic_)endHeal();float used=std::min(std::max(0.f,damage),extra_);extra_-=used;return damage-used;}
std::optional<Vec3> Reyna::utilityTarget()const{for(const auto& e:eyes_)if(e.health>0&&e.open)return e.pos;return {};}
int Reyna::utilityId()const{for(const auto& e:eyes_)if(e.health>0&&e.open)return e.id;return -1;}
std::vector<UtilityTargetInfo> Reyna::utilityTargets()const{std::vector<UtilityTargetInfo> out;for(const auto&e:eyes_)if(e.health>0&&e.open)out.push_back({e.id,e.pos,60});return out;}
void Reyna::stopPreview(){if(previewId_>=0){events.push_back({"C.untarget",previewId_,previewAt_});previewId_=-1;}}
float Reyna::leerDistance(Vec3 at,Vec3 d,const World& w)const{
    float travel=1000.f;
    for(const auto& span:w.through(at,at+d*1600.f)){const float a=span.in*1600.f,b=span.out*1600.f;if(travel>a-60&&travel<b+60)travel=std::max(100.f,a-65.f);}
    while(travel>100&&w.deeper(at+d*travel-Vec3{0,0,60},60.f,120.f).background>1)travel-=25;
    return travel;
}
void Reyna::hurtUtility(int id,float damage){for(auto& e:eyes_)if(e.id==id&&e.health>0&&damage>0){e.health-=damage;if(e.health<=0)events.push_back({"C.destroy",e.id,e.pos});}std::erase_if(eyes_,[](const Eye& e){return e.health<=0;});}
void Reyna::step(const AbilityInput& in,const Player& p,const World& w,float dt){
    equip_=std::max(0.f,equip_-dt);cast_=std::max(0.f,cast_-dt);ending_=std::max(0.f,ending_-dt);if(pendingEmpress_&&cast_<=0){pendingEmpress_=false;ultimate.active=true;events.push_back({"X.active"});}
    if(phase_>0){phase_=std::max(0.f,phase_-dt);if(in.clicked[AbilityE])phase_=0;if(phase_<=0){ending_=.6f;events.push_back({"E.end"});}}
    if(in.leaves&&selected_){stopPreview();selected_=false;events.push_back({"C.cancel"});}
    if(!blocksWeapons()){
        if(in.clicked[AbilityC]&&leer_>0&&!selected_){selected_=true;equip_=.77f;events.push_back({"C.equip"});}
        if(selected_){const Vec3 d=unit(in.look);const Vec3 at=in.eye+d*25.f;previewAt_=at+d*leerDistance(at,d,w);if(previewId_<0){previewId_=nextId_++;events.push_back({"C.target",previewId_,previewAt_});}}
        if(selected_&&in.fire&&!wasFire_&&equip_<=0){
            Vec3 d=unit(in.look);Vec3 at=in.eye+d*25.f;int id=nextId_++;
            Eye eye{id,at,d,at};eye.travel=leerDistance(at,d,w);stopPreview();
            eyes_.push_back(eye);events.push_back({"C.cast"});events.push_back({"C.fly",id,at});selected_=false;cast_=0.5f;castSlot_=AbilityC;if(!endless)--leer_;
        }
        if(in.clicked[AbilityX]&&ultimate.now>=ultimate.most&&!ultimate.active){if(selected_){stopPreview();events.push_back({"C.cancel"});}selected_=false;pendingEmpress_=true;if(!endless)ultimate.now=0;cast_=1.f;castSlot_=AbilityX;events.push_back({"X.cast"});}
        if((in.clicked[AbilityQ]||in.clicked[AbilityE])&&(charges_>0||ultimate.active)&&!orbs_.empty()){
            auto which=orbs_.end();
            for(auto i=orbs_.begin();i!=orbs_.end();++i){float d=mag(i->pos-in.eye);if(d<=6000.f&&w.sees(in.eye,i->pos)){which=i;break;}}
            if(which!=orbs_.end()){
                const Orb o=*which;if(selected_){stopPreview();events.push_back({"C.cancel"});}selected_=false;
                if(in.clicked[AbilityE]){orbs_.erase(which);if(!ultimate.active&&!endless)--charges_;events.push_back({"Q.consume",o.id,o.pos});phase_=1.5f;events.push_back({ultimate.active?"E.ult":"E.cast"});}
                else if(!ultimate.active)beginHeal(o,false);
            }
        }
    }
    for(auto& o:orbs_){o.left-=dt;if(o.left<=0)events.push_back({"Q.expire",o.id,o.pos});}
    std::erase_if(orbs_,[](const Orb& o){return o.left<=0;});
    if(channel_>0){
        if(!automatic_&&!w.sees(in.eye,channelAt_)){channelLost_+=dt;if(channelLost_>.25f)endHeal();}
        else channelLost_=0;
        if(channel_>0){const float waiting=std::min(dt,healDelay_);healDelay_-=waiting;float t=std::min(channel_,dt-waiting),amount=t*50.f/(automatic_?2.5f:3.f);float actual=std::min(amount,std::max(0.f,100.f-health_-heal_));heal_+=actual;extra_=std::min(std::max(0.f,50.f-armor_),extra_+amount-actual);channel_-=t;if(channel_<=0)endHeal();}
    }
    if(!ultimate.active&&channel_<=0&&extra_>0){const float hold=std::min(dt,std::max(0.f,overhealLeft_));overhealLeft_=std::max(0.f,overhealLeft_-hold);extra_=std::max(0.f,extra_-(dt-hold)*25.f);}
    for(auto& e:eyes_){e.before=e.pos;e.age+=dt;
        if(!e.open){const float x=std::clamp(e.age/.5f,0.f,1.f);const float rate=(2*x*x*x-3*x*x+1)+( -2*x*x*x+3*x*x)*.5f+(x*x*x-x*x)*(-2.9503632f*.5f);float advance=std::min(e.travel-e.distance,2250.f*rate*dt);e.pos=e.pos+e.dir*advance;e.distance+=advance;if(e.distance>=e.travel-.1f){e.open=true;e.age=0;events.push_back({"C.open",e.id,e.pos});}}
        else{e.pulse-=dt;if(e.age>=.4f&&e.pulse<=0){e.pulse=.025f;pulses.push_back({PracticePulse::Leer,e.pos,{},40000.f,0,.05f,"Reyna:C"});}if(e.age>=2.f){e.health=0;events.push_back({"C.destroy",e.id,e.pos});}}
    }
    std::erase_if(eyes_,[](const Eye& e){return e.health<=0;});wasFire_=in.fire;orbReady_=std::any_of(orbs_.begin(),orbs_.end(),[&](const Orb&o){return mag(o.pos-in.eye)<=6000.f&&w.sees(in.eye,o.pos);});show();
}
void Reyna::show(){slots[AbilityC]={leer_,2,leer_>0,selected_};const bool can=orbReady_&&(charges_>0||ultimate.active);slots[AbilityQ]={ultimate.active?2:charges_,2,can&&!ultimate.active,false};slots[AbilityE]={ultimate.active?2:charges_,2,can||phase_>0,phase_>0};slots[AbilityX]={ultimate.now>=ultimate.most?1:0,1,ultimate.now>=ultimate.most||ultimate.active||pendingEmpress_,ultimate.active||pendingEmpress_};timer=phase_>0?Timer{phase_,1.5f}:channel_>0?Timer{channel_,automatic_?2.5f:3.f}:Timer{};thrown.clear();markers.clear();for(const auto& o:orbs_)markers.push_back({PracticeMarker::Orb,o.pos,{},{},o.left});if(previewId_>=0)thrown.push_back({previewId_,previewAt_,previewAt_,{},0});for(const auto& e:eyes_)if(!e.open)thrown.push_back({e.id,e.pos,e.before,e.dir*2250.f,e.age});}


