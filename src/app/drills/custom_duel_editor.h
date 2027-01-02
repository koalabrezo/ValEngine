#pragma once
#include "game/drills/custom_duel.h"
#include "game/abilities/map_target.h"
#include "app/game_hud/game_hud.h"
#include "engine/render/renderer.h"
#include <array>
#include <optional>
#include <string>
#include <vector>
#include <utility>

// An independent view/editor of the custom 1v1 data. Never moves the actual Player,
// owns no gameplay or settings and never writes a map/drill file.
class CustomDuelEditor {
public:
    enum class Point { Player, Bot };
    struct Input {
        float dt=0, yawDelta=0, pitchDelta=0, forward=0, side=0, up=0;
        bool fast=false, place=false, orient=false, switchPoint=false, swap=false, apply=false, circleMode=false, pointsMode=false, deletePoint=false; int radiusStep=0;
    };
    struct Keys {int place,orient,swap,switchPoint,fast,up,down,circleMode,pointsMode,deletePoint;};
    void open(const DuelConfig* previous,Vec3 cameraEye,float cameraYaw,float cameraPitch,
        Vec3 currentFeet,const World&,const std::vector<FallZone>&);
    void close(){editing_=false; release();}
    void release(){wasDown_.fill(true);velocity_={};}
    bool editing()const{return editing_;}
    const DuelConfig& config()const{return config_;}
    DuelConfig& config(){return config_;}
    bool has(Point p)const{return present_[size_t(p)];}
    bool ready()const{return present_[0]&&present_[1];}
    Point selected()const{return selected_;}
    float selectedYaw()const;void selectedYaw(float yaw);
    bool extraSelected()const{return selectedExtra_>=0&&size_t(selectedExtra_)<config_.botSpawnPoints.size();}
    int selectedExtra()const{return extraSelected()?selectedExtra_:-1;}
    bool addingPoints()const{return appendMode_;}
    void selectExtra(size_t index);void beginAddPoints();void stopAdding(){appendMode_=false;}
    void setSpawnMode(DuelBotSpawnMode mode);void cyclePoint();bool removeSelectedExtra();
    std::string extraDescription(size_t index)const;
    void select(Point p){selected_=p;selectedExtra_=-1;appendMode_=false;clearMapCandidates();}
    void clearSelected(){if(extraSelected()){removeSelectedExtra();return;}if(appendMode_){appendMode_=false;return;}present_[size_t(selected_)]=false; manualYaw_[size_t(selected_)]=false;clearMapCandidates();error_.clear();}
    void swapPoints();void faceBoth(){manualYaw_={false,false};faceEachOther();}
    std::string description(Point p)const;
    const std::string& error()const{return error_;}
    void refuse(std::string e){error_=std::move(e);}
    Vec3 eye()const{return eye_;}float yaw()const{return yaw_;}float pitch()const{return pitch_;}
    // Returns true only when the user presses Enter and a complete validated draft exists.
    bool update(const Input&,const World&,const std::vector<FallZone>&);
    // 2D selection deliberately enumerates separate vertical floors. Picking an XY does not
    // replace either spawn until the user confirms an exact floor.
    void pickMap(MapPoint uv,const MapProjection&,const World&,const std::vector<FallZone>&);
    const std::vector<Vec3>& mapCandidates()const{return mapCandidates_;}
    int mapChoice()const{return mapChoice_;}
    void mapChoice(int i){if(i>=0&&size_t(i)<mapCandidates_.size())mapChoice_=i;}
    bool applyMap(const World&,const std::vector<FallZone>&);
    std::optional<Vec3> candidate()const;
    void draw(GameHud&,const Camera&,float aspect,const Keys&,const MapProjection*)const;
    void drawMap(HudArt&,const MapProjection&,ImVec2 at,float size,bool showCandidate)const;
private:
    bool assign(Vec3,const World&,const std::vector<FallZone>&); bool assignExtra(Vec3,const World&,const std::vector<FallZone>&);
    void faceEachOther();
    void clearMapCandidates(){mapCandidates_.clear();mapChoice_=0;}
    Vec3& position(Point p){return p==Point::Player?config_.playerStart:config_.botStart;}
    Vec3 position(Point p)const{return p==Point::Player?config_.playerStart:config_.botStart;}
    float& heading(Point p){return p==Point::Player?config_.playerYaw:config_.botYaw;}
    float heading(Point p)const{return p==Point::Player?config_.playerYaw:config_.botYaw;}
    DuelConfig config_{};std::array<bool,2> present_{},manualYaw_{};
    Point selected_=Point::Player;bool editing_=false,appendMode_=false;int selectedExtra_=-1;
    Vec3 eye_{},velocity_{};float yaw_=0,pitch_=0;
    std::array<bool,5> wasDown_{};
    std::optional<Vec3> pointed_;std::string pointError_,error_;
    std::vector<Vec3> mapCandidates_;int mapChoice_=0;
};


