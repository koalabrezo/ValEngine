#include "app/drills/custom_duel_editor.h"
#include "game/ui/language.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>
namespace {
constexpr float pi=3.14159265359f;
Vec3 direction(float yaw,float pitch=0){return {std::cos(yaw)*std::cos(pitch),std::sin(yaw)*std::cos(pitch),std::sin(pitch)};}
float yawTowards(Vec3 from,Vec3 to){return std::atan2(to.y-from.y,to.x-from.x);}
// raycast normals face the ray; when scanning from above an underside can look like a floor. Preserve raw face orientation for visible geometry, while still allowing invisible collision floors.
bool standingFace(const World& world,Vec3 at){const auto raw=world.stepUnder(at+Vec3{0,0,2},at-Vec3{0,0,2},World::kUntyped);// Native collision triangles use inward/clockwise normals: a top face is -Z.
    return !raw.found||raw.n.z<=-.55f;}
}
void CustomDuelEditor::open(const DuelConfig* previous,Vec3 cameraEye,float cameraYaw,float cameraPitch,Vec3 currentFeet,const World& world,const std::vector<FallZone>& zones){
    editing_=true;selectedExtra_=-1;appendMode_=false; eye_=cameraEye; yaw_=cameraYaw; pitch_=cameraPitch; release(); pointError_.clear();error_.clear();pointed_.reset();clearMapCandidates();manualYaw_={false,false};present_={false,false};config_={};selected_=Point::Player;
    if(previous){config_=*previous;present_[0]=validateDuelSpawn(config_.playerStart,world,zones).empty();present_[1]=validateDuelSpawn(config_.botStart,world,zones).empty();manualYaw_={true,true};if(!present_[0]||!present_[1])error_=tr("A saved position is no longer valid. Choose it again.");}
    else if(validateDuelSpawn(currentFeet,world,zones).empty()){config_.playerStart=currentFeet;config_.playerYaw=cameraYaw;present_[0]=true;}
    selected_=!present_[0]?Point::Player:(!present_[1]?Point::Bot:Point::Player);
}
namespace { bool duplicatePoint(Vec3 a,Vec3 b){return std::hypot(a.x-b.x,a.y-b.y)<100.f&&std::abs(a.z-b.z)<196.f;} }
float CustomDuelEditor::selectedYaw()const{return extraSelected()?config_.botSpawnPoints[size_t(selectedExtra_)].yaw:heading(selected_);}
void CustomDuelEditor::selectedYaw(float yaw){if(!std::isfinite(yaw))return;if(extraSelected())config_.botSpawnPoints[size_t(selectedExtra_)].yaw=yaw;else if(has(selected_)&&!appendMode_){heading(selected_)=yaw;manualYaw_[size_t(selected_)]=true;}}
void CustomDuelEditor::selectExtra(size_t index){if(index<config_.botSpawnPoints.size()){selected_=Point::Bot;selectedExtra_=int(index);appendMode_=false;clearMapCandidates();}}
void CustomDuelEditor::setSpawnMode(DuelBotSpawnMode mode){config_.botSpawnMode=mode;appendMode_=false;selectedExtra_=-1;if(mode==DuelBotSpawnMode::Circle&&config_.botSpawnRadius<=0)config_.botSpawnRadius=500.f;if(mode!=DuelBotSpawnMode::Fixed)selected_=Point::Bot;clearMapCandidates();}
void CustomDuelEditor::beginAddPoints(){if(!ready()){error_=tr("Choose the player and primary bot spawn first.");return;}config_.botSpawnMode=DuelBotSpawnMode::Points;selected_=Point::Bot;selectedExtra_=-1;appendMode_=true;clearMapCandidates();error_.clear();}
void CustomDuelEditor::cyclePoint(){if(effectiveBotSpawnMode(config_)==DuelBotSpawnMode::Points&&!config_.botSpawnPoints.empty()&&selected_==Point::Bot){if(appendMode_){select(Point::Player);return;}if(!extraSelected()){selectExtra(0);return;}size_t next=size_t(selectedExtra_)+1;if(next<config_.botSpawnPoints.size()){selectExtra(next);return;}}select(selected_==Point::Player?Point::Bot:Point::Player);}
bool CustomDuelEditor::removeSelectedExtra(){if(!extraSelected()){error_=tr("Select an alternate bot point to remove it.");return false;}const auto index=size_t(selectedExtra_);config_.botSpawnPoints.erase(config_.botSpawnPoints.begin()+index);selectedExtra_=appendMode_?(config_.botSpawnPoints.empty()?-1:int(config_.botSpawnPoints.size()-1)):-1;clearMapCandidates();error_.clear();return true;}
std::string CustomDuelEditor::extraDescription(size_t index)const{if(index>=config_.botSpawnPoints.size())return tr("Not selected");const auto& point=config_.botSpawnPoints[index];const auto p=point.pos;char b[112];std::snprintf(b,sizeof b,"B%zu | X %.1f Y %.1f Z %.1f m | %.0f\xc2\xb0",index+2,p.x/100.f,p.y/100.f,p.z/100.f,point.yaw*180/pi);return b;}
bool CustomDuelEditor::assignExtra(Vec3 p,const World& world,const std::vector<FallZone>& zones){
    if(!ready()){error_=tr("Choose the player and primary bot spawn first.");return false;}
    const bool replace=!appendMode_&&extraSelected();const float yaw=replace?selectedYaw():yawTowards(p,config_.playerStart);DuelBotSpawn candidate{p,yaw};
    if(auto error=validateDuelBotSpawn(config_,candidate,world,zones);!error.empty()){error_=std::move(error);return false;}
    if(duplicatePoint(p,config_.botStart)){error_=tr("This bot spawn duplicates an existing point.");return false;}
    for(size_t i=0;i<config_.botSpawnPoints.size();++i)if((!replace||i!=size_t(selectedExtra_))&&duplicatePoint(p,config_.botSpawnPoints[i].pos)){error_=tr("This bot spawn duplicates an existing point.");return false;}
    if(replace)config_.botSpawnPoints[size_t(selectedExtra_)]=candidate;else{config_.botSpawnPoints.push_back(candidate);selectedExtra_=int(config_.botSpawnPoints.size()-1);}
    error_.clear();return true;
}
void CustomDuelEditor::faceEachOther(){if(!ready())return;if(!manualYaw_[0])config_.playerYaw=yawTowards(config_.playerStart,config_.botStart);if(!manualYaw_[1])config_.botYaw=yawTowards(config_.botStart,config_.playerStart);}
void CustomDuelEditor::swapPoints(){if(!ready()){error_=tr("Choose both positions before swapping.");return;}std::swap(config_.playerStart,config_.botStart);std::swap(config_.playerYaw,config_.botYaw);std::swap(manualYaw_[0],manualYaw_[1]);error_.clear();clearMapCandidates();}
std::string CustomDuelEditor::description(Point point)const{if(!has(point))return tr("Not selected");const auto p=position(point);char b[100];std::snprintf(b,sizeof b,"X %.1f   Y %.1f   Z %.1f m   |   %.0f\xc2\xb0",p.x/100.f,p.y/100.f,p.z/100.f,heading(point)*180/pi);return b;}
bool CustomDuelEditor::assign(Vec3 p,const World& world,const std::vector<FallZone>& zones){
    if(selected_==Point::Bot&&(appendMode_||extraSelected()))return assignExtra(p,world,zones);
    if(auto error=validateDuelSpawn(p,world,zones);!error.empty()){error_=std::move(error);return false;}
    DuelConfig candidate=config_;auto present=present_;auto manual=manualYaw_;const auto i=size_t(selected_);present[i]=true;
    (selected_==Point::Player?candidate.playerStart:candidate.botStart)=p;
    if(present[0]&&present[1]){if(!manual[0])candidate.playerYaw=yawTowards(candidate.playerStart,candidate.botStart);if(!manual[1])candidate.botYaw=yawTowards(candidate.botStart,candidate.playerStart);if(auto error=validateDuelConfig(candidate,world,zones);!error.empty()){error_=std::move(error);return false;}}
    if(present[0]&&present[1]&&effectiveBotSpawnMode(candidate)==DuelBotSpawnMode::Points){for(const auto& point:candidate.botSpawnPoints){if(duplicatePoint(candidate.botStart,point.pos)){error_=tr("This bot spawn duplicates an existing point.");return false;}if(auto error=validateDuelBotSpawn(candidate,point,world,zones);!error.empty()){error_=std::move(error);return false;}}}
    config_=candidate;present_=present;manualYaw_=manual;error_.clear();return true;
}
bool CustomDuelEditor::update(const Input& in,const World& world,const std::vector<FallZone>& zones){
    if(!editing_)return false;
    if(in.circleMode)setSpawnMode(effectiveBotSpawnMode(config_)==DuelBotSpawnMode::Circle?DuelBotSpawnMode::Fixed:DuelBotSpawnMode::Circle);
    if(in.pointsMode){if(appendMode_)stopAdding();else beginAddPoints();}
    if(in.deletePoint)removeSelectedExtra();
    if(in.radiusStep&&effectiveBotSpawnMode(config_)==DuelBotSpawnMode::Circle)config_.botSpawnRadius=std::clamp(config_.botSpawnRadius+100.f*in.radiusStep,100.f,kMaxDuelSpawnRadius);
    const float dt=std::clamp(in.dt,0.f,.1f);
    yaw_=std::remainder(yaw_+in.yawDelta,2*pi);pitch_=std::clamp(pitch_+in.pitchDelta,-1.553f,1.553f);
    const Vec3 look=direction(yaw_,pitch_),side=direction(yaw_+pi*.5f);Vec3 wanted=look*in.forward+side*in.side+Vec3{0,0,in.up};const float length=std::sqrt(dot(wanted,wanted));if(length>1)wanted=wanted*(1/length);
    velocity_=velocity_+(wanted*(in.fast?2600.f:1000.f)-velocity_)*(1-std::exp(-dt*12));eye_=eye_+velocity_*dt;
    pointed_.reset();pointError_.clear();const Vec3 end=eye_+look*20000.f;const auto hit=world.raycast(eye_,end,true);
    if(hit.found){const Vec3 n=dot(hit.n,look)>0?hit.n*-1.f:hit.n;const Vec3 surface=eye_+(end-eye_)*hit.t;if(n.z>=.65f&&standingFace(world,surface)){const Vec3 p=surface+Vec3{0,0,3};pointed_=p;pointError_=validateDuelSpawn(p,world,zones);}else pointError_=tr("Aim at the top of a floor or platform, not a wall.");}else pointError_=tr("No surface under the crosshair.");
    const std::array<bool,5> down{in.place,in.orient,in.switchPoint,in.swap,in.apply};const auto edge=[&](size_t i){return down[i]&&!wasDown_[i];};
    if(edge(2))cyclePoint();
    if(edge(3))swapPoints();
    if(edge(0)){if(pointed_&&pointError_.empty()){const auto old=selected_;if(assign(*pointed_,world,zones)){clearMapCandidates();if(old==Point::Player&&!has(Point::Bot))selected_=Point::Bot;else if(old==Point::Bot&&!has(Point::Player))selected_=Point::Player;}}else error_=pointError_;}
    if(edge(1)){if(extraSelected()||(has(selected_)&&!appendMode_)){selectedYaw(yaw_);error_.clear();}else error_=tr("Choose this position before setting its facing direction.");}
    const bool start=edge(4);wasDown_=down;if(!start)return false;if(!ready()){error_=tr("Choose both positions first.");return false;}if(auto error=validateDuelConfig(config_,world,zones);!error.empty()){error_=std::move(error);return false;}return true;
}
void CustomDuelEditor::pickMap(MapPoint uv,const MapProjection& projection,const World& world,const std::vector<FallZone>& zones){
    clearMapCandidates();if(uv.u<0||uv.u>1||uv.v<0||uv.v>1)return;
    constexpr float top=30000,bottom=-30000;const Vec3 xy=projection.unproject(uv);Vec3 from{xy.x,xy.y,top};const Vec3 to{xy.x,xy.y,bottom};
    for(int i=0;i<64&&from.z>bottom;++i){const auto h=world.raycast(from,to,true);if(!h.found)break;const float z=from.z+(to.z-from.z)*h.t;const Vec3 p{xy.x,xy.y,z+3};if(h.n.z>=.65f&&standingFace(world,{xy.x,xy.y,z})&&validateDuelSpawn(p,world,zones).empty()&&std::none_of(mapCandidates_.begin(),mapCandidates_.end(),[&](Vec3 q){return std::fabs(q.z-p.z)<8;}))mapCandidates_.push_back(p);from.z=z-8;}
    if(mapCandidates_.empty())error_=tr("No valid standing floor at this map point. Try another point.");else{std::sort(mapCandidates_.begin(),mapCandidates_.end(),[](Vec3 a,Vec3 b){return a.z>b.z;});const float preferred=extraSelected()?config_.botSpawnPoints[size_t(selectedExtra_)].pos.z:has(selected_)?position(selected_).z:eye_.z-170;for(size_t i=1;i<mapCandidates_.size();++i)if(std::fabs(mapCandidates_[i].z-preferred)<std::fabs(mapCandidates_[size_t(mapChoice_)].z-preferred))mapChoice_=int(i);error_.clear();}
}
std::optional<Vec3> CustomDuelEditor::candidate()const{if(mapChoice_>=0&&size_t(mapChoice_)<mapCandidates_.size())return mapCandidates_[size_t(mapChoice_)];return {};}
bool CustomDuelEditor::applyMap(const World& world,const std::vector<FallZone>& zones){
    if(const auto p=candidate())if(assign(*p,world,zones)){
        // Keep the stored spawn/yaw intact; only choose a readable editor viewpoint outside its capsule.
        const Vec3 target=*p+Vec3{0,0,86};const float face=selectedYaw();bool focused=false;
        for(float distance:{320.f,240.f,160.f}){if(focused)break;
            for(float height:{310.f,260.f,210.f}){if(focused)break;
                for(float offset:{pi,pi*1.5f,pi*.5f,pi*.75f,pi*1.25f,0.f}){
                    const Vec3 view=*p+direction(face+offset)*distance+Vec3{0,0,height};
                    const auto hit=world.raycast(target,view,true);if(hit.found&&hit.t<.99f)continue;
                    eye_=view;focused=true;break;
                }
            }
        }
        // A cramped spawn may lack a safe orbit. Keep the user's previous camera instead of clipping into concrete.
        if(focused){const Vec3 look=target-eye_;yaw_=std::atan2(look.y,look.x);pitch_=std::atan2(look.z,std::hypot(look.x,look.y));}
        velocity_={};pointed_.reset();pointError_.clear();clearMapCandidates();return true;
    }
    return false;
}




