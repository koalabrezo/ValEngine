#include "game/abilities/practice_effects.h"
#include <algorithm>
#include <cmath>

PracticeResult resolvePracticePulse(Bots& bots, const World& world, const PracticePulse& pulse, float alpha) {
    PracticeResult result;
    if (pulse.kind == PracticePulse::Dart) {
        const auto wall = world.raycast(pulse.at, pulse.at + pulse.direction * pulse.range);
        const float reach = wall.found ? wall.t * pulse.range : pulse.range;
        size_t which = 0;
        if (bots.aimAt(pulse.at, pulse.direction, reach, alpha, &which).found && which < bots.list.size()) {
            bots.list[which].revealed = std::max(bots.list[which].revealed, pulse.reveal);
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
            if (distance <= pulse.range && (world.sees(pulse.at,target) ||
                world.sees(pulse.at,b.j.pos+Vec3{0,0,165}))) {
                b.revealed = std::max(b.revealed,pulse.reveal);
                result.revealed++;
            }
            continue;
        }
        float damage = 0;
        if (pulse.kind == PracticePulse::Nearsight) {
            const float along=dot(delta,pulse.direction); const Vec3 across=delta-pulse.direction*along;
            if(along>=0&&along<=pulse.range&&dot(across,across)<320.f*320.f){b.nearsight=std::max(b.nearsight,pulse.reveal);result.revealed++;}
            continue;
        }
        if ((pulse.kind == PracticePulse::Shock || pulse.kind == PracticePulse::Area || pulse.kind == PracticePulse::Seek) && distance<=pulse.range && !world.raycast(pulse.at,target).found) {
            const float inner = pulse.kind==PracticePulse::Seek?pulse.range*.5f:150.f;
            const float fall = std::clamp((distance-inner)/std::max(1.f,pulse.range-inner),0.f,1.f);
            damage = std::max(1.f,pulse.damage*(1-fall));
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

