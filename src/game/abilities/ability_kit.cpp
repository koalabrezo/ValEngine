#include "game/abilities/ability_kit.h"
#include "game/abilities/jett.h"
#include "game/abilities/sova.h"
#include "game/abilities/omen.h"
#include "game/abilities/raze.h"
#include "game/abilities/phoenix.h"
#include "game/abilities/reyna.h"
#include "game/abilities/sage.h"
#include "game/abilities/brimstone.h"
#include "game/abilities/viper.h"
#include "game/abilities/killjoy.h"
#include "game/abilities/cypher.h"
#include "game/abilities/breach.h"
#include "game/abilities/skye.h"
#include "game/abilities/kayo.h"
#include "game/abilities/fade.h"
#include "game/abilities/chamber.h"
#include "game/abilities/gekko.h"
#include "game/abilities/harbor.h"
#include "game/abilities/astra.h"
#include "game/abilities/clove.h"
#include "game/abilities/yoru.h"
#include "game/abilities/neon.h"
#include "game/abilities/iso.h"
#include "game/abilities/tejo.h"
#include "game/abilities/hush.h"
#include "game/abilities/vyse.h"
#include "game/abilities/waylay.h"
#include "game/abilities/veto.h"
#include "game/abilities/miks.h"
#include "game/abilities/deadlock.h"
#include <algorithm>

namespace {
    // Projectile_Wushu_4_SmokeZone: opens, stays and closes.
    constexpr float kRadius = 335, kLasts = 2.5f, kOpens = .6f, kCloses = .5f;
}

float curvePiece(float t, float t0, float v0, float s0, float t1, float v1, float s1) {
    const float d = t1 - t0, u = std::clamp((t - t0) / d, 0.f, 1.f), u2 = u * u, u3 = u2 * u;
    return (2 * u3 - 3 * u2 + 1) * v0 + (u3 - 2 * u2 + u) * d * s0 + (3 * u2 - 2 * u3) * v1 + (u3 - u2) * d * s1;
}

float SmokeCloud::radius() const {
    if(maxRadius>0)return maxRadius*std::clamp(age/std::max(.001f,rise),0.f,1.f)*std::clamp((duration+fall-age)/std::max(.001f,fall),0.f,1.f);
    if (age >= kLasts) {
        const float t = (age - kLasts) / kCloses;
        return kRadius * (t < .7f ? 1.f : std::clamp((.78f - t) / .08f, 0.f, 1.f));
    }
    const float t = age / kOpens;
    if (t >= 1) return kRadius;
    if (t < .17931f) return kRadius * curvePiece(t, 0, 0, 1.4857f, .17931f, .28f, 0);
    if (t < .35f) return kRadius * curvePiece(t, .17931f, .28f, 0, .35f, .2f, 0);
    return kRadius * (t < .8f ? .2f : curvePiece(t, .8f, .2f, 0, 1, 1, 0));
}

float SmokeCloud::left() const { return std::max(0.f, (duration>0?duration:kLasts) - age); }
bool SmokeCloud::gone() const { return age >= (duration>0?duration+fall:kLasts+kCloses); }

std::unique_ptr<AbilityKit> kitOf(const std::string& agent) {
    if (agent == "Wushu") return std::make_unique<Jett>();
    if (agent == "Hunter") return std::make_unique<Sova>();
    if (agent == "Wraith") return std::make_unique<Omen>();
    if (agent == "Clay") return std::make_unique<Raze>();
    if(agent=="Phoenix")return std::make_unique<Phoenix>();
    if(agent=="Vampire")return std::make_unique<Reyna>();
    if(agent=="Thorne")return std::make_unique<Sage>();
    if(agent=="Sarge")return std::make_unique<Brimstone>();
    if(agent=="Pandemic")return std::make_unique<Viper>();
    if(agent=="Killjoy")return std::make_unique<Killjoy>();
    if(agent=="Gumshoe")return std::make_unique<Cypher>();
    if(agent=="Breach")return std::make_unique<Breach>();
    if(agent=="Guide")return std::make_unique<Skye>();
    if(agent=="Grenadier")return std::make_unique<Kayo>();
    if(agent=="BountyHunter")return std::make_unique<Fade>();
    if(agent=="Deadeye")return std::make_unique<Chamber>();
    if(agent=="AggroBot")return std::make_unique<Gekko>();
    if(agent=="Mage")return std::make_unique<Harbor>();
    if(agent=="Rift")return std::make_unique<Astra>();
    if(agent=="Smonk")return std::make_unique<Clove>();
    if(agent=="Stealth")return std::make_unique<Yoru>();
    if(agent=="Sprinter")return std::make_unique<Neon>();
    if(agent=="Sequoia")return std::make_unique<Iso>();
    if(agent=="Cashew")return std::make_unique<Tejo>();
    if(agent=="Paprika")return std::make_unique<Hush>();
    if(agent=="Nox")return std::make_unique<Vyse>();
    if(agent=="Terra")return std::make_unique<Waylay>();
    if(agent=="Pine")return std::make_unique<Veto>();
    if(agent=="Iris")return std::make_unique<Miks>();
    if(agent=="Cable")return std::make_unique<Deadlock>();
    return nullptr;
}
