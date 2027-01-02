#include "game/abilities/reyna.h"
#include <algorithm>
#include <cmath>
#include <utility>
namespace{
float mag(Vec3 v){return std::sqrt(dot(v,v));}
Vec3 unit(Vec3 v){return v*(1.f/std::max(.001f,mag(v)));}
}
const char* Reyna::label(size_t k)const{static const char* names[]={"LEER","DEVOUR","DISMISS","EMPRESS"};return k<4?names[k]:"";}
void Reyna::refill(){charges_=2;leer_=2;selected_=wasFire_=automatic_=false;castSlot_=-1;equip_=cast_=phase_=ending_=channel_=heal_=extra_=overhealLeft_=channelLost_=0;ultimate={6,6,false};orbs_.clear();eyes_.clear();pulses.clear();thrown.clear();events.clear();show();}
void Reyna::drop(){refill();events.push_back({"reset"});}
void Reyna::push(Command& c,const Player&,const World&,float)const{if(phase_>0)c.top*=1.25f;}
void Reyna::killed(bool){if(!ultimate.active)ultimate.now=std::min(ultimate.most,ultimate.now+1);show();}
void Reyna::observeKill(Vec3 pos){const Orb o{nextId_++,pos+Vec3{0,0,100},3.f};orbs_.push_back(o);events.push_back({"Q.orb",o.id,o.pos});if(ultimate.active)beginHeal(o,true);}
void Reyna::beginHeal(Orb o,bool automatic){
    if(channel_>0)endHeal();automatic_=automatic;channelId_=o.id;channelAt_=o.pos;channel_=automatic?2.5f:3.f;channelLost_=0;overhealLeft_=25.f;
    if(!automatic){events.push_back({"Q.cast"});cast_=0.5f;castSlot_=AbilityQ;events.push_back({"Q.consume",o.id,o.pos});std::erase_if(orbs_,[&](const Orb& x){return x.id==o.id;});if(!endless)--charges_;}
    events.push_back({"Q.channel",o.id,o.pos});
}
void Reyna::endHeal(){events.push_back({"Q.end",channelId_,channelAt_});channel_=0;channelId_=0;}
float Reyna::takeHealing(){return std::exchange(heal_,0.f);}
float Reyna::absorbTemporary(float damage){float used=std::min(std::max(0.f,damage),extra_);extra_-=used;return damage-used;}
std::optional<Vec3> Reyna::utilityTarget()const{for(const auto& e:eyes_)if(e.health>0&&e.open)return e.pos;return {};}
int Reyna::utilityId()const{for(const auto& e:eyes_)if(e.health>0&&e.open)return e.id;return -1;}
void Reyna::hurtUtility(int id,float damage){for(auto& e:eyes_)if(e.id==id&&e.health>0&&damage>0){e.health-=damage;if(e.health<=0)events.push_back({"C.destroy",e.id,e.pos});}std::erase_if(eyes_,[](const Eye& e){return e.health<=0;});}
void Reyna::step(const AbilityInput& in,const Player& p,const World& w,float dt){
    equip_=std::max(0.f,equip_-dt);cast_=std::max(0.f,cast_-dt);ending_=std::max(0.f,ending_-dt);
    if(phase_>0){phase_=std::max(0.f,phase_-dt);if(in.clicked[AbilityE])phase_=0;if(phase_<=0){ending_=.6f;events.push_back({"E.end"});}}
    if(in.leaves&&selected_){selected_=false;events.push_back({"C.cancel"});}
    if(!blocksWeapons()){
        if(in.clicked[AbilityC]&&leer_>0&&!selected_){selected_=true;equip_=.77f;events.push_back({"C.equip"});}
        if(selected_&&in.fire&&!wasFire_&&equip_<=0){
            Vec3 d=unit(in.look);Vec3 at=in.eye+d*25.f;int id=nextId_++;
            Eye eye{id,at,d};
            // Leer travels through walls but the vulnerable eye cannot finish inside solid map geometry.
            for(const auto& span:w.through(at,at+d*1600.f)){
                const float a=span.in*1600.f,b=span.out*1600.f;
                if(eye.travel>a-60&&eye.travel<b+60)eye.travel=std::max(100.f,a-65.f);
            }
            while(eye.travel>150&&w.deeper(at+d*eye.travel-Vec3{0,0,60},60.f,120.f).background>1)eye.travel-=50;
            eyes_.push_back(eye);events.push_back({"C.cast"});events.push_back({"C.fly",id,at});selected_=false;cast_=0.5f;castSlot_=AbilityC;if(!endless)--leer_;
        }
        if(in.clicked[AbilityX]&&ultimate.now>=ultimate.most&&!ultimate.active){if(selected_)events.push_back({"C.cancel"});selected_=false;ultimate.active=true;if(!endless)ultimate.now=0;cast_=1.f;castSlot_=AbilityX;events.push_back({"X.cast"});}
        if((in.clicked[AbilityQ]||in.clicked[AbilityE])&&(charges_>0||ultimate.active)&&!orbs_.empty()){
            auto which=orbs_.end();float best=4750.f;
            for(auto i=orbs_.begin();i!=orbs_.end();++i){float d=mag(i->pos-in.eye);if(d<best&&w.sees(in.eye,i->pos)){best=d;which=i;}}
            if(which!=orbs_.end()){
                const Orb o=*which;if(selected_)events.push_back({"C.cancel"});selected_=false;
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
        if(channel_>0){float t=std::min(channel_,dt),amount=t*100.f/(automatic_?2.5f:3.f);float actual=std::min(amount,std::max(0.f,100.f-health_-heal_));heal_+=actual;extra_=std::min(std::max(0.f,50.f-armor_),extra_+amount-actual);channel_-=t;if(channel_<=0)endHeal();}
    }
    if(!ultimate.active&&overhealLeft_>0){overhealLeft_-=dt;if(overhealLeft_<=0)extra_=0;}
    for(auto& e:eyes_){e.age+=dt;
        if(!e.open){float advance=std::min(e.travel-e.distance,2250.f*dt);e.pos=e.pos+e.dir*advance;e.distance+=advance;if(e.distance>=e.travel-.1f){e.open=true;e.age=0;events.push_back({"C.open",e.id,e.pos});}}
        else{e.pulse-=dt;if(e.pulse<=0){e.pulse=.05f;pulses.push_back({PracticePulse::Leer,e.pos,{},4750.f,0,.10f,"Reyna:C"});}if(e.age>=2.f){e.health=0;events.push_back({"C.destroy",e.id,e.pos});}}
    }
    std::erase_if(eyes_,[](const Eye& e){return e.health<=0;});wasFire_=in.fire;show();
}
void Reyna::show(){slots[AbilityC]={leer_,2,leer_>0,selected_};const bool can=!orbs_.empty()&&(charges_>0||ultimate.active);slots[AbilityQ]={charges_,2,can,false};slots[AbilityE]={charges_,2,can||phase_>0,phase_>0};slots[AbilityX]={ultimate.now>=ultimate.most?1:0,1,ultimate.now>=ultimate.most||ultimate.active,ultimate.active};timer=phase_>0?Timer{phase_,1.5f}:channel_>0?Timer{channel_,automatic_?2.5f:3.f}:Timer{};thrown.clear();markers.clear();for(const auto& o:orbs_)markers.push_back({PracticeMarker::Orb,o.pos,{},{},o.left});for(const auto& e:eyes_)if(!e.open)thrown.push_back({e.id,e.pos,e.pos,e.dir*2250.f,e.age});}
