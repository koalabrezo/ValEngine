#include "game/abilities/practice_effects.h"
#include <algorithm>
#include <cmath>

PracticeResult resolvePracticePulse(Bots& bots, const World& world, const PracticePulse& pulse, float alpha) {
    PracticeResult result;
    if(pulse.kind==PracticePulse::DeviceShot){const auto wall=world.raycast(pulse.at,pulse.at+pulse.direction*pulse.range);const float reach=wall.found?wall.t*pulse.range:pulse.range;size_t which=0;if(bots.aimAt(pulse.at,pulse.direction,reach,alpha,&which).found&&which<bots.list.size())result.hits.push_back(bots.abilityDamage(which,pulse.damage,pulse.at));return result;}
    if (pulse.kind == PracticePulse::Dart||pulse.kind==PracticePulse::CameraDart) {
        const auto wall = world.raycast(pulse.at, pulse.at + pulse.direction * pulse.range);
        const float reach = wall.found ? wall.t * pulse.range : pulse.range;
        size_t which = 0;
        if (bots.aimAt(pulse.at, pulse.direction, reach, alpha, &which).found && which < bots.list.size()) {
            bots.list[which].revealed = std::max(bots.list[which].revealed, pulse.reveal);if(pulse.kind==PracticePulse::CameraDart){bots.list[which].cameraDart=3;bots.list[which].cameraPing=1;}
            result.revealed++;
        }
        return result;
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
        if(pulse.kind==PracticePulse::Flash){if(distance<=pulse.range&&world.sees(pulse.at,target)){const Vec3 toward=pulse.at-target;const float horizontal=std::max(.001f,std::hypot(toward.x,toward.y));const float facing=(std::cos(b.yaw)*toward.x+std::sin(b.yaw)*toward.y)/horizontal;const float duration=pulse.reveal*(.2f+.8f*std::clamp((facing+.15f)/1.15f,0.f,1.f));b.blinded=std::max(b.blinded,duration);result.revealed++;}continue;}
        if(pulse.kind==PracticePulse::Decay||pulse.kind==PracticePulse::Acid){bool inside=std::hypot(delta.x,delta.y)<=pulse.range&&std::abs(delta.z)<pulse.effectRadius;if(!pulse.coverage.empty())inside=std::any_of(pulse.coverage.begin(),pulse.coverage.end(),[&](Vec3 c){return std::hypot(target.x-c.x,target.y-c.y)<=pulse.range&&std::abs(target.z-c.z)<pulse.effectRadius;});if(inside){if(pulse.kind==PracticePulse::Decay){if(b.decayDelay<=0)b.decay=std::min(std::max(0.f,b.life-1),b.decay+30);b.decay=std::min(std::max(0.f,b.life-1),b.decay+pulse.damage);b.decayDelay=1.5f;}else{b.fragile=std::max(b.fragile,pulse.reveal);result.hits.push_back(bots.abilityDamage(i,pulse.damage,pulse.at));}}continue;}
        if(pulse.kind==PracticePulse::Vulnerable){if(distance<=pulse.range&&!world.raycast(pulse.at,target).found)b.fragile=std::max(b.fragile,pulse.reveal);continue;}
        if(pulse.kind==PracticePulse::Detain){if(distance<=pulse.range)b.detained=std::max(b.detained,pulse.reveal);continue;}
        if(pulse.kind==PracticePulse::ScoutBite){if(distance<=pulse.range&&world.sees(pulse.at,target)){b.applyConcuss(pulse.reveal*std::clamp(1.f-distance/pulse.range,.2f,1.f));if(pulse.damage>0&&distance<125){result.hits.push_back(bots.abilityDamage(i,pulse.damage,pulse.at));}}continue;}
        if(pulse.kind==PracticePulse::Seeker){if(distance<=pulse.range&&world.sees(pulse.at,target)){b.nearsight=std::max(b.nearsight,pulse.reveal);result.revealed++;}continue;}
        if(pulse.kind==PracticePulse::Suppression){if(distance<=pulse.range){b.suppressed=std::max(b.suppressed,pulse.reveal);if(pulse.source&&std::string(pulse.source)=="KAY/O:E")b.suppressionNotice=2.5f;result.revealed++;}continue;}
        if(pulse.kind==PracticePulse::AstraPull){if(std::hypot(delta.x,delta.y)<=pulse.range&&std::abs(delta.z)<350){b.astraPull=std::max(b.astraPull,pulse.reveal);b.astraPullCenter=pulse.at;}continue;}
        if(pulse.kind==PracticePulse::HarborSlow||pulse.kind==PracticePulse::HarborSplash||pulse.kind==PracticePulse::HarborWave){
            bool inside=false;
            if(pulse.kind==PracticePulse::HarborSplash)inside=distance<=pulse.range&&world.sees(pulse.at,target);
            else for(Vec3 c:pulse.coverage)if(std::hypot(target.x-c.x,target.y-c.y)<=pulse.range&&target.z-c.z>=-30&&target.z-c.z<=pulse.effectRadius){inside=true;break;}
            if(inside){b.harborSlow=std::max(b.harborSlow,2.f);if(pulse.reveal>0){b.nearsight=std::max(b.nearsight,pulse.reveal);result.revealed++;}}continue;
        }
        if(pulse.kind==PracticePulse::GekkoBlind){if(distance<=pulse.range&&world.sees(pulse.at,target)){b.blinded=std::max(b.blinded,pulse.reveal);result.revealed++;}continue;}
        if(pulse.kind==PracticePulse::FadeProwler){if(distance<=pulse.range&&world.sees(pulse.at,target)){b.nearsight=std::max(b.nearsight,pulse.reveal);b.fadeMark=0;result.revealed++;}continue;}
        if(pulse.kind==PracticePulse::FadeSeize){if(std::hypot(delta.x,delta.y)<=pulse.range&&std::abs(delta.z)<pulse.effectRadius&&world.sees(pulse.at,target)){b.seized=std::max(b.seized,pulse.reveal);b.seizeCenter=pulse.at;b.seizeRadius=pulse.range;b.deafened=std::max(b.deafened,pulse.reveal);b.decay=std::max(b.decay,std::min(std::max(0.f,b.life-1),pulse.damage));b.decayDelay=std::max(b.decayDelay,6.f);result.revealed++;}continue;}
        if(pulse.kind==PracticePulse::FadeHaunt){if(distance<=pulse.range&&(world.sees(pulse.at,target)||world.sees(pulse.at,b.j.pos+Vec3{0,0,165}))){b.revealed=std::max(b.revealed,pulse.reveal);b.fadeMark=std::max(b.fadeMark,pulse.effectRadius);result.revealed++;}continue;}
        if(pulse.kind==PracticePulse::FadeNightfall){const float along=delta.x*pulse.direction.x+delta.y*pulse.direction.y,side=delta.x*pulse.direction.y-delta.y*pulse.direction.x;if(along>=0&&along<pulse.range&&std::abs(side)<=pulse.innerRange&&std::abs(delta.z)<=pulse.effectRadius){b.fadeMark=std::max(b.fadeMark,pulse.reveal);b.deafened=std::max(b.deafened,pulse.reveal);b.decay=std::max(b.decay,std::min(std::max(0.f,b.life-1),pulse.damage));b.decayDelay=std::max(b.decayDelay,pulse.reveal);result.revealed++;}continue;}
        if(pulse.kind==PracticePulse::GlobalReveal){b.revealed=std::max(b.revealed,pulse.reveal);result.revealed++;continue;}
        if(pulse.kind==PracticePulse::WireTrap||pulse.kind==PracticePulse::Concuss){bool inside=distance<=pulse.range;if(pulse.innerRange>0){float along=delta.x*pulse.direction.x+delta.y*pulse.direction.y,side=delta.x*pulse.direction.y-delta.y*pulse.direction.x;inside=along>=0&&along<=pulse.range&&std::abs(side)<=pulse.innerRange&&std::abs(delta.z)<=pulse.effectRadius;}if(inside){if(pulse.kind==PracticePulse::WireTrap){b.trapped=std::max(b.trapped,pulse.reveal);b.revealed=std::max(b.revealed,pulse.reveal);result.revealed++;}else{b.applyConcuss(pulse.reveal);++result.concussed;if(pulse.source&&std::string(pulse.source).starts_with("Cypher")){b.revealed=std::max(b.revealed,.8f);result.revealed++;}if(pulse.damage>0){b.j.vel.z=std::max(b.j.vel.z,800.f);b.j.onGround=false;}}}continue;}
        float damage = 0;
        if(pulse.kind==PracticePulse::Fire){bool inside=std::hypot(delta.x,delta.y)<=pulse.range;if(!pulse.coverage.empty()){inside=std::any_of(pulse.coverage.begin(),pulse.coverage.end(),[&](Vec3 c){return std::hypot(target.x-c.x,target.y-c.y)<=pulse.range&&std::fabs(target.z-c.z)<pulse.effectRadius;});}if(pulse.innerRange>0){const float along=delta.x*pulse.direction.x+delta.y*pulse.direction.y,side=delta.x*pulse.direction.y-delta.y*pulse.direction.x;inside=along>=0&&along<pulse.range&&std::fabs(side)<pulse.innerRange;}if(inside&&std::fabs(delta.z)<pulse.effectRadius)damage=pulse.damage;if(damage>0)result.hits.push_back(bots.abilityDamage(i,damage,pulse.at));continue;}
        if (pulse.kind == PracticePulse::Leer) {
            const auto eye=b.j.pos+Vec3{0,0,b.j.eye};
            const auto d=pulse.at-eye;const float len=std::max(.001f,std::hypot(d.x,d.y));
            if (distance<=pulse.range && (d.x*std::cos(b.yaw)+d.y*std::sin(b.yaw))/len>-.15f && world.sees(eye,pulse.at)) {b.nearsight=std::max(b.nearsight,pulse.reveal);result.revealed++;}continue;
        }
        if (pulse.kind == PracticePulse::Nearsight) {
            const float along=dot(delta,pulse.direction); const Vec3 across=delta-pulse.direction*along;
            if(along>=0&&along<=pulse.range&&dot(across,across)<pulse.effectRadius*pulse.effectRadius){b.nearsight=std::max(b.nearsight,pulse.reveal);result.revealed++;}
            continue;
        }
        if ((pulse.kind == PracticePulse::Shock || pulse.kind == PracticePulse::Area || pulse.kind == PracticePulse::Seek) && distance<=pulse.range && !world.raycast(pulse.at,target).found) {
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

