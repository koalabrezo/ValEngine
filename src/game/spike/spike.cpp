#include "game/spike/spike.h"
#include <algorithm>
#include <cmath>

bool BombSite::setHull(std::vector<Vec3> v) {
    vertices.clear();planes.clear();edges.clear();
    constexpr float eps=.04f;
    if(v.size()<4||v.size()>128)return false;
    for(auto p:v){
        if(!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z))return false;
        if(std::none_of(vertices.begin(),vertices.end(),[&](Vec3 q){return dot(p-q,p-q)<eps*eps;}))vertices.push_back(p);
    }
    if(vertices.size()<4)return false;
    from=to=vertices.front();
    for(auto p:vertices){
        from={std::min(from.x,p.x),std::min(from.y,p.y),std::min(from.z,p.z)};
        to={std::max(to.x,p.x),std::max(to.y,p.y),std::max(to.z,p.z)};
    }
    bool volume=false;
    for(size_t i=0;i<vertices.size();++i)for(size_t j=i+1;j<vertices.size();++j)for(size_t k=j+1;k<vertices.size();++k){
        Vec3 a=vertices[i],n=cross(vertices[j]-a,vertices[k]-a);
        const float length=std::sqrt(dot(n,n));if(length<eps)continue;n=n*(1.f/length);
        float low=0,high=0;for(auto p:vertices){float d=dot(n,p-a);low=std::min(low,d);high=std::max(high,d);}
        if(low<-eps&&high>eps)continue;
        if(low>=-eps&&high<=eps)continue;
        volume=true;if(high>eps)n=n*(-1.f);
        if(std::none_of(planes.begin(),planes.end(),[&](const Plane& p){return dot(p.normal,n)>.999999f&&std::abs(dot(p.normal,a-p.point))<eps*2;}))
            planes.push_back({a,n});
    }
    if(!volume||planes.size()<4){vertices.clear();planes.clear();return false;}
    for(size_t i=0;i<vertices.size();++i)for(size_t j=i+1;j<vertices.size();++j){
        int common=0;for(const auto& p:planes)common+=(std::abs(dot(p.normal,vertices[i]-p.point))<=eps*2&&std::abs(dot(p.normal,vertices[j]-p.point))<=eps*2);
        if(common>=2)edges.push_back({i,j});
    }
    return true;
}

bool BombSite::holds(const Vec3& ground) const {
    const Vec3 middle=ground+Vec3{0,0,44};
    if(vertices.empty())return middle.x>=from.x&&middle.x<=to.x&&middle.y>=from.y&&middle.y<=to.y&&middle.z>=from.z&&middle.z<=to.z;
    return std::all_of(planes.begin(),planes.end(),[&](const Plane&p){return dot(p.normal,middle-p.point)<=.04f;});
}
bool BombSite::placementTraceHolds(const Vec3& ground) const {
    // Original Wingman PlacementIsValid: +4 cm, then +50 cm, downward multi-ray against destination volume.
    const Vec3 a=ground+Vec3{0,0,54},b=ground+Vec3{0,0,4};
    if(vertices.empty())return a.x>=from.x&&a.x<=to.x&&a.y>=from.y&&a.y<=to.y&&a.z>=from.z&&b.z<=to.z;
    float enter=0,leave=1;
    for(const auto& p:planes){
        const float x=dot(p.normal,a-p.point)-.04f,y=dot(p.normal,b-p.point)-.04f;
        if(x>0&&y>0)return false;
        if(x>0)enter=std::max(enter,x/(x-y));
        else if(y>0)leave=std::min(leave,x/(x-y));
        if(enter>leave)return false;
    }
    return true;
}
Spike::Spike(const SpikeSpot& s, bool ours) : pos_(s.pos), yaw_(s.yaw), left_(std::clamp(s.seconds, 1.f, kFuse)), ours_(ours) {}

bool Spike::reaches(const Vec3& feet) const {
    constexpr float kFloor = 100;  // on another floor
    return std::hypot(feet.x - pos_.x, feet.y - pos_.y) <= kReach && std::fabs(feet.z - pos_.z) <= kFloor;
}

int Spike::pace() const { return left_ > 20 ? 0 : left_ > 10 ? 1 : left_ > 5 ? 2 : 3; }

void Spike::hold(int who) {
    if (asked_ == kNobody || who == holder_) asked_ = who;
}

void Spike::step(float dt) {
    if (state_ != Planted) {
        since_ += dt;
        return;
    }
    const int before = holder_;
    holder_ = asked_;
    asked_ = kNobody;
    if (holder_ != before) progress_ = half() ? kHalf : 0;
    if (holder_ != kNobody) progress_ += dt;
    left_ = std::max(0.f, left_ - dt);
    if (progress_ >= kDefuse) {
        progress_ = kDefuse;
        state_ = Defused;
        return;
    }
    if (left_ <= 0) {
        state_ = Exploded;
        holder_ = kNobody;
        return;
    }
    nextBeep_ -= dt;
    if (nextBeep_ <= 0 && left_ > kLongBeep) {
        beeps_++;
        nextBeep_ += kEvery[pace()];
    }
}

float Spike::blast() const {
    constexpr float kGrows = 2800, kMost = 3500, kStays = 3.75f, kShrinks = 1500;
    if (state_ != Exploded) return 0;
    return since_ <= kStays ? std::min(kMost, kGrows * since_) : std::max(0.f, kMost - kShrinks * (since_ - kStays));
}
