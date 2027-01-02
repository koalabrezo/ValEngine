#pragma once
#include "game/abilities/ability_kit.h"
#include <unordered_set>
class Veto final : public AbilityKit{
public:
    Veto(){refill();}
    const char* file() const override{return "";}
    bool practiceKit() const override{return true;}
    bool slotAssets() const override{return true;}
    int visualSlot()const override{return selected_>=0?selected_:cast_>0?castSlot_:-1;}
    bool takesHands()const override{return visualSlot()>=0;}bool showsHeldProp()const override{return false;}
    bool blocksWeapons()const override{return cast_>0||tpWindup_>0;}
    bool interceptorInstantReequip()const{return interceptorActivationCast_&&cast_>0&&castSlot_==AbilityE;}
    const char* label(size_t) const override;
    const char* timerLabel()const override{return interceptor_&&interceptor_->active?"INTERCEPTOR ACTIVE":"INTERCEPTOR RECHARGE";}
    std::string hint()const override;
    void refill()override;void drop()override;void killed(bool)override;
    void push(Command&,const Player&,const World&,float)const override;
    void step(const AbilityInput&,const Player&,const World&,float)override;
    void observeBots(const std::vector<Vec3>& v)override{enemies_=v;}
    void observeVitals(float h,float)override{health_=h;}
    void hurtPlayer()override{if(ultimate.active)healDelay_=2;}
    float takeHealing()override;
    float fireRateFactor()const override{return ultimate.active?1.1f:1.f;}float weaponTimeFactor(bool reload,bool draw)const override{return ultimate.active?(reload||draw?1.f/.9f:1.1f):1.f;}
    struct MapMark{int slot;Vec3 pos;float radius;bool active;};std::vector<MapMark> visualMap()const;std::optional<Vec3> placementPreview(int k)const{return selected_==k?preview_:std::nullopt;}void observeBoundBots(const std::vector<PracticeBoundBot>& v)override{bound_=v;}
    std::optional<Vec3> takeTeleport()override;
    std::vector<UtilityTargetInfo> utilityTargets()const override;
    void hurtUtility(int id,float damage)override;
    void setBuyPhase(bool enabled){buyPhase_=enabled;}
    bool utilityImmune()const{return ultimate.active;}
    bool blockHostileUtilityDamage(); // caller must only invoke for non-weapon damage/debuff
    // Runtime bridge for real enemy utility, not bullets, not agents. Invisible concealed devices cannot be hit.
    struct HostileUtility{int id;Vec3 pos;float hitpoints;bool shootable,bouncesOnPlayer,visible=true,weapon=false;};
    struct Interception{int id;float damage;bool destroy;};
    void observeHostileUtility(const std::vector<HostileUtility>& u);
    std::vector<Interception> takeInterceptions();
private:
    struct Device{int id;Vec3 pos;float age=0,hp=20,windup=-1,left=0;bool armed=false,active=false;};
    struct Projectile{int id;Vec3 pos,prev,vel;float age=0;};
    struct Interceptor{int id;Vec3 start,pos,dir;float age=0,hp=20,activeAge=0;bool armed=false,active=false;};
    std::vector<Device> anchors_;std::vector<Projectile> projectiles_;std::optional<Device> trap_;
    std::optional<Interceptor> interceptor_;
    std::vector<Vec3> enemies_;std::vector<HostileUtility> hostile_;std::vector<Interception> intercepts_;std::vector<PracticeBoundBot> bound_;std::unordered_set<int> intercepted_,tetherIds_;struct Zap{int id;Vec3 from,to;float life;};std::vector<Zap> zaps_;
    int selected_=-1,castSlot_=-1,chargeC_=2,chargeQ_=1,next_=1,tpId_=-1,mainTarget_=-1;
    float equip_=0,cast_=0,tpWindup_=0,xWindup_=0,eCD_=0,healDelay_=0,healing_=0,health_=100,immuneAudio_=0,hitCD_=0,switchCD_=0,eCDTotal_=45;
    bool buyPhase_=false,wasFire_=false,wasAlt_=false,healingActive_=false,interceptorActivationCast_=false,qRecallCommit_=false;
    std::optional<Vec3> preview_,teleport_;
    void event(const char*,int=0,Vec3={});void show();void select(int);void cancel();void after(int,float);
    std::optional<Vec3> placement(const AbilityInput&,const Player&,const World&,int)const;
    void interact(const AbilityInput&,const Player&,const World&);
    void cast(const AbilityInput&,const Player&,const World&,bool);
    void updateIntercept(const World&,float);
};
