#pragma once
#include "game/abilities/ability_kit.h"
class Brimstone final:public AbilityKit{
public:
    Brimstone(){refill();}
    const char* file()const override{return "";}
    bool practiceKit()const override{return true;}
    bool slotAssets()const override{return true;}
    int visualSlot()const override{return selected_>=0?selected_:cast_>0?castSlot_:-1;}
    bool takesHands()const override{return visualSlot()>=0;}
    bool blocksWeapons()const override{return cast_>0;}
    bool mapTargeting()const override{return selected_==AbilityE||selected_==AbilityX;}
    bool mapTargetValid()const override{return mapTargeting()&&target_.has_value();}
    float mapRange()const override{return selected_==AbilityX?6000.f:5500.f;}
    float mapCursorRadius()const override{return selected_==AbilityX?1035.f:472.f;}
    float mapWidgetScale()const override{return selected_==AbilityX?.705f:.69f;}
    std::vector<Vec3> mapMarks()const override{return selected_==AbilityE?marks_:std::vector<Vec3>{};}
    const char* label(size_t k)const override;
    const char* timerLabel()const override{return "COMBAT STIM";}
    void refill()override;void drop()override;void killed(bool)override;
    void push(Command&,const Player&,const World&,float)const override;
    void step(const AbilityInput&,const Player&,const World&,float)override;
    float fireRateFactor()const override{return buff_>0?1.1f:1.f;}
    float weaponTimeFactor(bool reload,bool drawing)const override{return buff_>0?(reload||drawing?1.f/.9f:1.1f):1.f;}
    float takeSelfDamage()override;
    struct OrbitalVolume{Vec3 pos;float radius,age,alpha;};
    std::vector<OrbitalVolume> orbitalVolumes()const;
    std::optional<Vec3> utilityTarget()const override;
    int utilityId()const override;
    float utilityRadius()const override{return 40.f;}
    void hurtUtility(int,float)override;
private:
    struct Flight{int id,slot;Vec3 pos,before,vel;float age=0;};
    struct Beacon{int id;Vec3 pos;float age=0,hp=200;bool opened=false;};
    struct Cell{int id;Vec3 pos;float starts=0;bool fx=false;};
    struct Fire{int id;Vec3 pos;std::vector<Cell> cells;float age=0,tick=0;};
    struct Incoming{int id;Vec3 pos;float left=1;};
    struct Strike{int id;Vec3 pos;float age=0,tick=0;bool opened=false,closed=false,fading=false;};
    int selected_=-1,castSlot_=-1,c_=1,q_=1,e_=3,nextId_=1;
    float equip_=0,cast_=0,buff_=0,selfDamage_=0;
    bool wasFire_=false,wasAlt_=false,hadBuff_=false;
    std::optional<Vec3> target_;
    std::vector<Vec3> marks_;
    std::vector<Flight> flying_;
    std::vector<Beacon> beacons_;
    std::vector<Fire> fires_;
    std::vector<Incoming> incoming_;
    std::vector<Strike> strikes_;
    void cancel();void after(int,float);void select(int);
    void openFire(Vec3,const World&);void show();
};
