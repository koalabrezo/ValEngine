#pragma once
#include "game/abilities/ability_kit.h"
#include <algorithm>
class Clove final:public AbilityKit{
public:
 Clove(){refill();}bool practiceKit()const override{return true;}bool slotAssets()const override{return true;}const char* file()const override{return "";}
 int visualSlot()const override{return selected_>=0?selected_:cast_>0?castSlot_:(revive_>0||ghost_>0||embody_>0)?AbilityX:-1;}
 bool takesHands()const override{return visualSlot()>=0;}bool blocksWeapons()const override{return dead_||waiting_>0||revive_>0||ghost_>0||embody_>0||cast_>0;}
 bool mapTargeting()const override{return selected_==AbilityE;}
 float mapRange()const override{return postDeathRuse()?4250.f:6000.f;}float mapCursorRadius()const override{return 400;}float mapWidgetScale()const override{return postDeathRuse()?600.f*.7f/1024.f:.7f;}
 bool mapTargetValid()const override{return target_.has_value();}std::vector<Vec3> mapMarks()const override{return marks_;}
 const char* label(size_t)const override;
 const char* timerLabel()const override{return waiting_>0?"NOT DEAD YET":revive_>0||ghost_>0||embody_>0?"SELF-RESURRECT":fight_>0?"KILL OR ASSIST":speed_>0?"PICK-ME-UP":sustain_>0?"OVERHEAL":"RUSE";}
 void refill()override;void drop()override;void killed(bool)override;void observeKill(Vec3)override;
 void observeVitals(float h,float a)override{health_=h;armor_=a;extra_=std::min(extra_,std::max(0.f,150.f-h-a));}
 void step(const AbilityInput&,const Player&,const World&,float)override;void push(Command&,const Player&,const World&,float)const override;
 bool preventLethal()override;bool returnImmune()const override{return waiting_>0||revive_>0||ghost_>0;}
 bool postDeathRuse()const{return dead_||waiting_>0;}
 bool ghosting()const{return ghost_>0;}
 Vec3 ruseCenter(Vec3 current)const{return postDeathRuse()?deathOrigin_:current;}
 void onDeath(Vec3 at);
 float selfDecay()const;
 float temporaryHealth()const override{return extra_;}float absorbTemporary(float)override;float takeSelfDamage()override;std::optional<float> takeRestoredArmor()override;
private:
 struct Corpse{int id;Vec3 pos;float age=0;};struct Flight{int id;Vec3 pos,prev,vel;float age=0,land=-1;};struct Smoke{int id;Vec3 pos;float age=0;bool opened=false,dead=false;};
 int c_=1,q_=1,e_=2,nextId_=1,selected_=-1,castSlot_=-1;
 float equip_=0,cast_=0,recharge_=0,speed_=0,extra_=0,sustain_=0,gainLeft_=0,health_=100,armor_=50,waiting_=0,revive_=0,ghost_=0,embody_=0,fight_=0,selfDamage_=0,selfMeddle_=0;
 bool wasFire_=false,wasAlt_=false,restoreArmor_=false,failed_=false,dead_=false,available_=false;
 Vec3 deathOrigin_{},lastPos_{};
 std::vector<Corpse> corpses_;std::vector<Flight> flights_;std::vector<Smoke> smokes_;std::vector<Vec3> marks_;std::optional<Vec3> target_;
 int availableSmokes()const{return postDeathRuse()?std::min(1,e_):e_;}
 void select(int);void cancel();void after(int,float);void show();void finishRes();void updateAvailable();
};