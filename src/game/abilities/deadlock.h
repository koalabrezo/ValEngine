#pragma once
#include "game/abilities/ability_kit.h"
class Deadlock final: public AbilityKit {
public:
 Deadlock(){refill();}
 const char* file()const override{return "";}bool practiceKit()const override{return true;}bool slotAssets()const override{return true;}
 int visualSlot()const override{return selected_>=0?selected_:cast_>0?castSlot_:-1;}
 bool takesHands()const override{return visualSlot()>=0;}bool blocksWeapons()const override{return cast_>0;}
 const char* label(size_t)const override;const char* timerLabel()const override{return captured_?"ANNIHILATION":"SONIC SENSOR";}
 void refill()override;void drop()override;void killed(bool)override;
 void push(Command&,const Player&,const World&,float)const override{}
 void observeBots(const std::vector<Vec3>& a)override{enemies_=a;}void observeNoisyBots(const std::vector<Vec3>& a)override{noisy_=a;}void observeCableNetted(const std::vector<PracticeMarkedBot>& a)override{netted_=a;}
 void step(const AbilityInput&,const Player&,const World&,float)override;
 std::vector<UtilityTargetInfo> utilityTargets()const override;void hurtUtility(int,float)override;
private:
 struct Flight{int id,slot;Vec3 pos,prev,vel,origin;float age=0,travel=0;int bounce=0;std::optional<Vec3> corner;};
 struct NetPatch{int id;Vec3 pos;float age=0;bool caught=false;};
 struct Sensor{int id;Vec3 pos,normal;float age=0,hp=20,warning=-1;bool fired=false;};
 struct Barrier{int id;Vec3 origin;float age=0,hp=1200;Vec3 direction{1,0,0};std::vector<World::SolidWall> sides;std::vector<float> nodeHp;};
 struct Captured{int id;Vec3 pos,origin;float age=0,hp=600;std::optional<Vec3> corner;};
 int selected_=-1,castSlot_=-1,c_=1,q_=2,e_=1,next_=1;float equip_=0,cast_=0,cRecharge_=0;bool wasFire_=false,wasAlt_=false,previewVisual_=false;
 std::vector<NetPatch> netPatches_;std::vector<PracticeMarkedBot> netted_,nettedLast_;std::vector<Flight> flying_;std::vector<Sensor> sensors_;std::vector<Barrier> barriers_;std::optional<Captured> captured_;std::optional<Vec3> preview_;Vec3 previewNormal_;
 std::vector<Vec3> enemies_,previous_,noisy_;void select(int);void cancel();void after(int,float);void show();void net(const Flight&);void barrier(const Flight&,const World&);
};