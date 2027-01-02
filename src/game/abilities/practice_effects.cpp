#include "game/abilities/practice_effects.h"
#include <algorithm>
#include <cmath>

PracticeResult resolvePracticePulse(Bots& bots, const World& world, const PracticePulse& pulse, float alpha) {
    PracticeResult result;
    if(pulse.kind==PracticePulse::DeviceShot){const auto wall=world.raycast(pulse.at,pulse.at+pulse.direction*pulse.range);const float reach=wall.found?wall.t*pulse.range:pulse.range;size_t which=0;if(bots.aimAt(pulse.at,pulse.direction,reach,alpha,&which).found&&which<bots.list.size()){if(pulse.source&&std::string(pulse.source)=="Killjoy:E")bots.list[which].j.tag(Tag::Turret);result.hits.push_back(bots.abilityDamage(which,pulse.damage,pulse.at));}return result;}
    if (pulse.kind == PracticePulse::Dart||pulse.kind==PracticePulse::CameraDart) {
        const auto wall = world.raycast(pulse.at, pulse.at + pulse.direction * pulse.range);
        const float reach = wall.found ? wall.t * pulse.range : pulse.range;
        size_t which = 0;
        if (bots.aimAt(pulse.at, pulse.direction, reach, alpha, &which).found && which < bots.list.size()) {
            if(pulse.source&&std::string(pulse.source)=="Sova:DroneDart"){bots.list[which].sovaDartPings=2;bots.list[which].sovaDartDelay=1.6f;}else bots.list[which].revealed = std::max(bots.list[which].revealed, pulse.reveal);if(pulse.kind==PracticePulse::CameraDart){bots.list[which].cameraDart=3;bots.list[which].cameraPing=1;}
            result.revealed++;
        }
        return result;
    }
    size_t cableTarget=bots.list.size();
    if(pulse.kind==PracticePulse::CableCapture&&pulse.range>=0){float nearest=pulse.range;
        for(size_t i=0;i<bots.list.size();++i){const Bot& b=bots.list[i];if(!b.alive||b.practiceFriendly)continue;const Vec3 at=b.j.pos+Vec3{0,0,110},d=at-pulse.at;const float len=std::sqrt(dot(d,d));if(len<=nearest&&world.sees(pulse.at,at)){nearest=len;cableTarget=i;}}
    }
    for (size_t i=0; i<bots.list.size(); ++i) {
        Bot& b = bots.list[i];
        if (!b.alive) continue;
        const Vec3 target = b.j.pos + Vec3{0,0,110}, delta = target - pulse.at;
        const float distance = std::sqrt(dot(delta,delta));
        if (pulse.kind == PracticePulse::Recon) {
            const float scaled=std::sqrt(delta.x*delta.x+delta.y*delta.y+delta.z*delta.z/std::max(.001f,pulse.verticalScale*pulse.verticalScale));
            if (scaled <= pulse.range && scaled>pulse.innerRange && (world.sees(pulse.at,target) ||
                world.sees(pulse.at,b.j.pos+Vec3{0,0,165}))) {
                b.revealed = std::max(b.revealed,pulse.reveal);
                result.revealed++;
            }
            continue;
        }
        if(pulse.kind==PracticePulse::Flash){if(pulse.source&&std::string(pulse.source)=="Yoru:C"&&distance>0&&dot(delta*(1.f/distance),pulse.direction)<.8660254f)continue;if(distance<=pulse.range&&world.sees(pulse.at,target)){const Vec3 toward=pulse.at-target;const float horizontal=std::max(.001f,std::hypot(toward.x,toward.y));const float facing=(std::cos(b.yaw)*toward.x+std::sin(b.yaw)*toward.y)/horizontal;const float duration=pulse.reveal*(.2f+.8f*std::clamp((facing+.15f)/1.15f,0.f,1.f));b.blinded=std::max(b.blinded,duration);result.revealed++;}continue;}
        if(pulse.kind==PracticePulse::Decay||pulse.kind==PracticePulse::Acid){bool inside=std::hypot(delta.x,delta.y)<=pulse.range&&std::abs(delta.z)<pulse.effectRadius;if(!pulse.coverage.empty())inside=std::any_of(pulse.coverage.begin(),pulse.coverage.end(),[&](Vec3 c){return std::hypot(target.x-c.x,target.y-c.y)<=pulse.range&&std::abs(target.z-c.z)<pulse.effectRadius;});if(pulse.source&&std::string(pulse.source)=="Viper:Q")inside=distance<=pulse.range;else if(pulse.source&&std::string(pulse.source)=="Viper:E"){inside=false;for(size_t j=1;j<pulse.coverage.size();++j){Vec3 aa=pulse.coverage[j-1],bb=pulse.coverage[j],dd=bb-aa;float sq=dd.x*dd.x+dd.y*dd.y;if(sq<1||sq>210.f*210.f)continue;float t=std::clamp(((target.x-aa.x)*dd.x+(target.y-aa.y)*dd.y)/sq,0.f,1.f);Vec3 q=aa+dd*t;if(std::hypot(target.x-q.x,target.y-q.y)<=pulse.range&&target.z>=q.z&&target.z<=q.z+pulse.effectRadius){inside=true;break;}}}if(inside){if(pulse.kind==PracticePulse::Decay){bool viper=pulse.source&&std::string(pulse.source).starts_with("Viper:");if(b.decayDelay<=0)b.decay=std::min(std::max(0.f,b.life-1),b.decay+(viper?10.f:30.f));if(!viper||b.decayDelay<1.5f)b.decay=std::min(std::max(0.f,b.life-1),b.decay+pulse.damage);b.decayDelay=1.5f;}else{b.fragile=std::max(b.fragile,pulse.reveal);result.hits.push_back(bots.abilityDamage(i,pulse.damage,pulse.at));}}continue;}
        if(pulse.kind==PracticePulse::Vulnerable){if(distance<=pulse.range&&!world.raycast(pulse.at,target).found)b.fragile=std::max(b.fragile,pulse.reveal);continue;}
        if(pulse.source&&std::string(pulse.source)=="Miks:Heal"){if(distance<=pulse.range&&world.sees(pulse.at+Vec3{0,0,25},target))b.life+=std::min(pulse.reveal,std::max(0.f,100.f-b.life));continue;}
        if(pulse.source&&std::string(pulse.source)=="Miks:X"){const float length=std::hypot(delta.x,delta.y),along=delta.x*pulse.direction.x+delta.y*pulse.direction.y;if(length<=pulse.range&&std::abs(delta.z)<=pulse.effectRadius&&along>=length*.8660254f){b.miksSlow=std::max(b.miksSlow,pulse.reveal);b.deafened=std::max(b.deafened,pulse.reveal);b.miksKnock=.6f;b.miksDir=length>1?Vec3{delta.x/length,delta.y/length,0}:pulse.direction;}continue;}
        if(pulse.kind==PracticePulse::VyseVines){bool inside=std::any_of(pulse.coverage.begin(),pulse.coverage.end(),[&](Vec3 c){return std::hypot(b.j.pos.x-c.x,b.j.pos.y-c.y)<=pulse.range&&std::fabs(b.j.pos.z-c.z)<pulse.effectRadius;});
            if(inside){b.vyseSlow=.08f;if(b.vyseInside)b.vyseTravel+=std::hypot(b.j.pos.x-b.vysePrev.x,b.j.pos.y-b.vysePrev.y);while(b.vyseTravel>=125&&b.alive){b.vyseTravel-=125;result.hits.push_back(bots.abilityDamage(i,pulse.damage,pulse.at));}}else b.vyseTravel=0;
            b.vyseInside=inside;b.vysePrev=b.j.pos;continue;}
        if(pulse.kind==PracticePulse::VyseJam){if(!b.practiceFriendly&&std::hypot(delta.x,delta.y)<=pulse.range){b.vyseJam=std::max(b.vyseJam,pulse.reveal);if(int(b.gun)>int(BotGun::Sheriff)&&!b.jamGun){b.jamGun=b.gun;b.jamLoaded=b.loaded;b.jamMagazine=b.magazine;b.jamReload=b.tReload;b.jamWait=b.wait;b.gun=BotGun::Classic;b.loaded.reset();b.magazine=12;b.tReload=99;b.wait=.75f;b.shooting=false;}}continue;}
        if(pulse.source&&std::string(pulse.source)=="Hush:E"){if(distance<=pulse.range&&world.sees(pulse.at,target)){if(b.hushPull<=0)b.hushCollided=false;b.hushPull=.06f;b.hushCenter=pulse.at;}continue;}
        if(pulse.source&&std::string(pulse.source)=="Hush:X"){if(distance<=pulse.range&&world.sees(pulse.at,target)){b.hushLift=pulse.reveal;b.hushLiftZ=b.j.pos.z+200;b.j.onGround=false;}continue;}
        if(pulse.kind==PracticePulse::CableNet){if(!b.practiceFriendly&&std::hypot(delta.x,delta.y)<=pulse.range&&std::abs(b.j.pos.z-pulse.at.z)<=180.f&&world.sees(pulse.at+Vec3{0,0,20},target)){b.cableNet=1.f;b.cableNetRemove=0;}continue;}
        if(pulse.kind==PracticePulse::CableCapture){if(pulse.range<0){if(b.cableCaptured>0)b.cableAnchor=pulse.direction;continue;}if(i==cableTarget){b.cableCaptured=pulse.reveal;b.cableAnchor=pulse.direction;}continue;}
        if(pulse.kind==PracticePulse::CableRelease){if(b.cableCaptured>0)b.cableCaptured=0;continue;}
        if(pulse.kind==PracticePulse::CableExecute){if(b.cableCaptured>0){b.cableCaptured=0;result.hits.push_back(bots.abilityDamage(i,pulse.damage,pulse.at));}continue;}
        if(pulse.kind==PracticePulse::Meddle){if(distance<=pulse.range&&!world.raycast(pulse.at,target).found){b.meddleMax=pulse.damage;b.meddleLeft=pulse.reveal;b.decayDelay=std::max(b.decayDelay,pulse.reveal);++result.revealed;}continue;}
        if(pulse.kind==PracticePulse::Detain){if(distance<=pulse.range)b.detained=std::max(b.detained,pulse.reveal);continue;}
        if(pulse.kind==PracticePulse::ScoutBite){if(distance<=pulse.range&&world.sees(pulse.at,target)){const float t=std::clamp((distance/pulse.range-.33333f)/.66667f,0.f,1.f);b.applyConcuss(pulse.reveal*(1.f-.33334f*t));if(pulse.damage>0&&std::any_of(pulse.coverage.begin(),pulse.coverage.end(),[&](Vec3 p){return dot(p-target,p-target)<=3600.f||dot(p-b.j.pos,p-b.j.pos)<=3600.f;}))result.hits.push_back(bots.abilityDamage(i,pulse.damage,pulse.at));}continue;}
        if(pulse.kind==PracticePulse::Seeker){const bool skye=pulse.source&&std::string(pulse.source)=="Skye:X";if(skye&&(b.practiceFriendly||!std::any_of(pulse.coverage.begin(),pulse.coverage.end(),[&](Vec3 p){return dot(p-target,p-target)<=6400.f||dot(p-b.j.pos,p-b.j.pos)<=6400.f;})))continue;if(distance<=pulse.range&&world.sees(pulse.at,target)){b.nearsight=std::max(b.nearsight,pulse.reveal);if(skye){b.nearsightRadius=750.f;b.skyeSeekerSlow=std::max(b.skyeSeekerSlow,pulse.effectRadius);}result.revealed++;}continue;}
        if(pulse.kind==PracticePulse::Suppression){if(distance<=pulse.range&&(!(pulse.source&&std::string(pulse.source)=="Tejo:C")||world.sees(pulse.at,target))){b.suppressed=std::max(b.suppressed,pulse.reveal);if(pulse.source&&std::string(pulse.source)=="KAY/O:E")b.suppressionNotice=2.5f;result.revealed++;}continue;}
        if(pulse.kind==PracticePulse::AstraPull){if(std::hypot(delta.x,delta.y)<=pulse.range&&std::abs(delta.z)<350){b.astraPull=std::max(b.astraPull,pulse.reveal);b.astraPullCenter=pulse.at;}continue;}
        if(pulse.kind==PracticePulse::HarborSlow||pulse.kind==PracticePulse::HarborSplash||pulse.kind==PracticePulse::HarborWave){
            bool inside=false;
            if(pulse.kind==PracticePulse::HarborSplash)inside=distance<=pulse.range;
            else for(Vec3 c:pulse.coverage)if(std::hypot(target.x-c.x,target.y-c.y)<=pulse.range&&target.z-c.z>=-30&&target.z-c.z<=pulse.effectRadius){inside=true;break;}
            if(inside){b.harborSlow=std::max(b.harborSlow,2.f);if(pulse.reveal>0){b.nearsight=std::max(b.nearsight,pulse.reveal);result.revealed++;}}continue;
        }
        if(pulse.kind==PracticePulse::GekkoBlind){if(distance<=pulse.range&&world.sees(pulse.at,target)){b.blinded=std::max(b.blinded,pulse.reveal);result.revealed++;}continue;}
        if(pulse.kind==PracticePulse::FadeProwler){if(distance<=pulse.range&&world.sees(pulse.at,target)){b.nearsight=std::max(b.nearsight,pulse.reveal);b.fadeMark=0;result.revealed++;}continue;}
        if(pulse.kind==PracticePulse::FadeSeize){if(std::hypot(delta.x,delta.y)<=pulse.range&&std::abs(delta.z)<pulse.effectRadius&&world.sees(pulse.at,target)){b.seized=std::max(b.seized,pulse.reveal);b.seizeCenter=pulse.at;b.seizeRadius=pulse.range;b.deafened=std::max(b.deafened,pulse.reveal);b.decay=std::max(b.decay,std::min(std::max(0.f,b.life-1),pulse.damage));if(pulse.source&&std::string(pulse.source)=="Veto:Q"){b.vetoDecay=4.5f;b.decayDelay=0;}else b.decayDelay=std::max(b.decayDelay,6.f);result.revealed++;}continue;}
        if(pulse.kind==PracticePulse::FadeHaunt){if(distance<=pulse.range&&(world.sees(pulse.at,target)||world.sees(pulse.at,b.j.pos+Vec3{0,0,165}))){b.revealed=std::max(b.revealed,pulse.reveal);b.fadeMark=std::max(b.fadeMark,pulse.effectRadius);result.revealed++;}continue;}
        if(pulse.kind==PracticePulse::FadeNightfall){const float along=delta.x*pulse.direction.x+delta.y*pulse.direction.y,side=delta.x*pulse.direction.y-delta.y*pulse.direction.x;if(along>=0&&along<pulse.range&&std::abs(side)<=pulse.innerRange&&std::abs(delta.z)<=pulse.effectRadius){b.fadeMark=std::max(b.fadeMark,pulse.reveal);b.deafened=std::max(b.deafened,pulse.reveal);b.decay=std::max(b.decay,std::min(std::max(0.f,b.life-1),pulse.damage));b.decayDelay=std::max(b.decayDelay,pulse.reveal);result.revealed++;}continue;}
        if(pulse.kind==PracticePulse::GlobalReveal){b.revealed=std::max(b.revealed,pulse.reveal);result.revealed++;continue;}
        if(pulse.kind==PracticePulse::Concuss&&pulse.source&&std::string(pulse.source)=="Gekko:Q"){const float horizontal=std::hypot(delta.x,delta.y);if(horizontal<=pulse.range&&std::abs(delta.z)<250&&(horizontal<1||dot(Vec3{delta.x,delta.y,0},pulse.direction)>=horizontal*.70710678f)&&world.sees(pulse.at,target)){b.applyConcuss(pulse.reveal);++result.concussed;}continue;}
        if(pulse.kind==PracticePulse::WireTrap||pulse.kind==PracticePulse::Concuss){bool inside=distance<=pulse.range;if(pulse.innerRange>0){float along=delta.x*pulse.direction.x+delta.y*pulse.direction.y,side=delta.x*pulse.direction.y-delta.y*pulse.direction.x;inside=along>=0&&along<=pulse.range&&std::abs(side)<=pulse.innerRange&&std::abs(delta.z)<=pulse.effectRadius;}if(inside){if(pulse.kind==PracticePulse::WireTrap){b.trapped=std::max(b.trapped,pulse.reveal);b.revealed=std::max(b.revealed,pulse.reveal);result.revealed++;}else{b.applyConcuss(pulse.reveal);++result.concussed;if(pulse.source&&std::string(pulse.source).starts_with("Cypher")){b.revealed=std::max(b.revealed,.8f);result.revealed++;}if(pulse.damage>0){b.j.vel.z=std::max(b.j.vel.z,800.f);b.j.onGround=false;}}}continue;}
        float damage = 0;
        if(pulse.kind==PracticePulse::Fire){bool inside=std::hypot(delta.x,delta.y)<=pulse.range;if(!pulse.coverage.empty()){inside=std::any_of(pulse.coverage.begin(),pulse.coverage.end(),[&](Vec3 c){return std::hypot(target.x-c.x,target.y-c.y)<=pulse.range&&std::fabs(target.z-c.z)<pulse.effectRadius;});}if(pulse.innerRange>0){const float along=delta.x*pulse.direction.x+delta.y*pulse.direction.y,side=delta.x*pulse.direction.y-delta.y*pulse.direction.x;inside=along>=0&&along<pulse.range&&std::fabs(side)<pulse.innerRange;}if(inside&&(!pulse.coverage.empty()||std::fabs(delta.z)<pulse.effectRadius))damage=pulse.damage;if(damage>0)result.hits.push_back(bots.abilityDamage(i,damage,pulse.at));continue;}
        if (pulse.kind == PracticePulse::Leer) {
            const auto eye=b.j.pos+Vec3{0,0,b.j.eye};
            const auto d=pulse.at-eye;const float len=std::max(.001f,std::hypot(d.x,d.y));
            if (distance<=pulse.range && (d.x*std::cos(b.yaw)+d.y*std::sin(b.yaw))/len>-.15f && world.sees(eye,pulse.at)) {b.nearsight=std::max(b.nearsight,pulse.reveal);if(pulse.source&&std::string(pulse.source)=="Reyna:C"){b.nearsightRadius=600.01f;b.deafened=std::max(b.deafened,pulse.reveal);}result.revealed++;}continue;
        }
        if (pulse.kind == PracticePulse::Nearsight) {
            const float along=dot(delta,pulse.direction); if(pulse.source&&std::string(pulse.source)=="Omen:Q"){const Vec3 swept=delta-pulse.direction*std::clamp(along,0.f,pulse.range);if(dot(swept,swept)<=pulse.effectRadius*pulse.effectRadius){b.nearsight=std::max(b.nearsight,pulse.reveal);b.deafened=std::max(b.deafened,pulse.reveal);result.revealed++;}continue;} const Vec3 across=delta-pulse.direction*along;
            if(along>=0&&along<=pulse.range&&dot(across,across)<pulse.effectRadius*pulse.effectRadius){b.nearsight=std::max(b.nearsight,pulse.reveal);result.revealed++;}
            continue;
        }
        if ((pulse.kind == PracticePulse::Shock || pulse.kind == PracticePulse::Area || pulse.kind == PracticePulse::Seek) && distance<=pulse.range && ((pulse.source&&(std::string(pulse.source)=="Tejo:Q"||std::string(pulse.source)=="Tejo:E"||std::string(pulse.source)=="KAY/O:C"))||!world.raycast(pulse.at,target).found)) {
            const float inner = pulse.damageInner>=0?pulse.damageInner:pulse.kind==PracticePulse::Seek?pulse.range*.5f:150.f;
            const float fall = std::clamp((distance-inner)/std::max(1.f,pulse.range-inner),0.f,1.f);
            damage = std::max(pulse.minimumDamage,pulse.damage*(1-fall)+pulse.minimumDamage*fall);
        } else if (pulse.kind == PracticePulse::Fury) {
            const float along = dot(delta,pulse.direction);
            const Vec3 across = delta-pulse.direction*along;
            if (along>0 && along<=pulse.range && dot(across,across)<=176.f*176.f) {
                damage=pulse.damage;
                b.revealed=std::max(b.revealed,pulse.reveal);
                result.revealed++;
            }
        }
        if (damage>0) result.hits.push_back(bots.abilityDamage(i,damage,pulse.at));
    }
    return result;
}

