#include "game/abilities/neon.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace {
    constexpr float kRad = .0174532925f;

    constexpr float kWaits = .22f;  // EquipQueueTime of Ability_Base; the ultimate has 0
    constexpr float kWorldGravity = 2500;  // what the gravity scale of a projectile multiplies, as for Jett's smoke
    // Comp_AbilityFuelSystem of Sprinter_PC: only the source of the highest priority counts
    constexpr float kRefuel = .016667f, kSprintBurns = .0625f, kOverdriveBurns = .1f, kLeastFuel = .02f;
    // Ability_Sprinter_E: High Gear and its slide
    constexpr float kRun = 1.35f;  // Buff_Sprinter_E_Sprint_SpeedBoost, MovementBonusRun
    constexpr float kBeforeSlide = .6f;  // State_EquipDelay
    constexpr float kSlideResume = .2f, kSlideBuffer = .1f, kSlideFrom = 300, kSlideAhead = -.2f;  // IsGoingForward: 2D dot with the facing
    constexpr float kSlideCrouch = 2;  // Buff_Sprinter_CrouchSlide, MovementBonusCrouch
    constexpr float kSlideSpeed = 1200, kSlidePull = 100000, kSlideBrakes = 100000, kSlidePush = .1f;  // FM_Sprinter_SlideDash; the player's own push is x0.1
    // Ability_Sprinter_4_Wall (Fast Lane) and GameObject_Sprinter_4_Wall
    constexpr float kLaneHands = .3f + .7f;  // Cast Delay, then UnequipDelay
    constexpr float kLaneMost = 4500, kLaneEvery = 125, kLaneDrop = 20000, kLaneApart = 350 / 2.f, kLaneHigh = 675, kLanePadding = 125;
    constexpr float kLaneUp = .4f, kRaises = .75f, kRaiseFrom = -5000, kRaiseTo = 5000;  // SyncedTimer_WallActivate, VisCollisionRaiseTimeline
    constexpr float kLaneLasts = 4, kLaneTells = 1, kDissolves = 2, kLowerAfter = .05f, kLowers = .5f, kLowerTo = 4600;
    constexpr float kBurnsAfter = .25f, kBurns = 1 / .033333f, kBurnsNear = 85;  // WallDamageStartDelay; Buff_Sprinter_4_Shocked; HorizontalDistanceToWall
    constexpr float kLaneSpeed = 15000;  // Projectile_Neon_C_Tunnel: it lays the points, and the floor marks, as it passes them
    constexpr float kWallOpens = 15000;  // WallOpenSpeed of GameObject_Sprinter_4_Tunnel
    constexpr float kGone = .5f;  // after DeactivateTimeline, the Delay before K2_DestroyActor takes the floor marks with it
    // Projectile_Neon_C_Tunnel_Cosmetic: FiniteSpeedMovement, Comp_Projectile_MaximumRange; Comp_Projectile_CosmeticProjectileOffset in
    // first person starts 100 below and comes to the line in 0.5 s (our choice: at a steady pace, the component's logic is not read)
    constexpr float kDartSpeed = 6000, kDartReach = 4500, kDartBelow = 100, kDartSettles = .5f;
    // Ability_Sprinter_Q (Relay Bolt), Projectile_Sprinter_4_GroundStrike and GameObject_Sprinter_Q_ElectricSphere
    constexpr float kBoltHands = .7f, kBoltSpeed = 4125, kBoltGravity = .15f, kBoltArc = .5f * kRad, kBoltShift = 4, kBoltCharge = 1.0022f;
    constexpr float kBounce = .9f, kFriction = .1f, kBoltLasts = 5, kBoltRange = 10000, kOffWall = 100, kFindFloor = 5000;
    constexpr int kBounces = 1;
    constexpr float kSphereWaits = 1, kSphereRadius = 500, kSphereBelow = 3.66f, kSphereAbove = 586.3f, kConcuss = 2.5f;
    // FXC_Sprinter_4_Tunnel_Blind: the colors it gives AddOrUpdateSmokeOverlay, ColorMain and ColorFringe
    constexpr Vec3 kVeilMain{.05915f, .279977f, .916667f}, kVeilFringe{.023935f, .058606f, .916667f};
    // Ability_Sprinter_X and Gun_Sprinter_X_HeavyLightningGun_Production
    constexpr float kFirstDraw = 0 + 1, kDrawAgain = .3f;  // ReadyingTimes[0] and TimedState_SummonCommit; ReadyingTimes[1]
    constexpr float kBeamEvery = 1 / 20.f, kBeamRefills = 20, kRefillsAfter = .5f, kOverheat = 1;
    constexpr int kPoints = 8;

    float toward(float from, float to, float most) { return std::clamp(to - from, -most, most); }

    // The requested way, no longer than 1.
    Vec3 wanted(const Command& c) {
        const float s = std::sin(c.yaw), k = std::cos(c.yaw);
        const Vec3 d{k * c.forward - s * c.side, s * c.forward + k * c.side, 0};
        const float n = std::hypot(d.x, d.y);
        return n > 1 ? d * (1 / n) : d;
    }

    float flatDistance(const Vec3& p, const Vec3& a, const Vec3& b) {
        const float ex = b.x - a.x, ey = b.y - a.y, l = ex * ex + ey * ey;
        const float u = l > 0 ? std::clamp(((p.x - a.x) * ex + (p.y - a.y) * ey) / l, 0.f, 1.f) : 0;
        return std::hypot(p.x - a.x - ex * u, p.y - a.y - ey * u);
    }

    // DeactivateTimeline, Decal_Alpha (CurveFloat_1), played at 1 / DissolveTime: the damage stops when it is half gone.
    float decal(float since) {
        return curvePiece(since / kDissolves, .0014292598f, 1, -1.67112f, .7470693f, -.029342175f, -.50658983f);
    }
}

float Neon::laneDissolve(float since) { return curvePiece(since / kDissolves, 0, 1, -1.4978868f, 1, 0, -.37484476f); }
float Neon::laneTell(float since) { return curvePiece(since / kLaneTells, 0, .1f, -.7730636f, 1, -.4f, -.34037054f); }

void Neon::refill() {
    hands_ = back_ = Weapon;
    t_ = 0;
    draw_ = WeaponDraw::Quick;
    fuel_ = 1;  // ResetFuelOnRoundStart
    sprint_ = summoned_ = firing_ = false;
    sprinted_ = slide_ = cool_ = 9999;
    buffered_ = ready_ = wait_ = overheat_ = 0;
    concussion_.clear();
    sight = {};
    beamAmmo_ = float(kBeamMagazine);
    fill();
    asked_ = {};
    flying_.clear();
    spheres_.clear();
    walls_.clear();
    darts_.clear();
    thrown.clear();
    shots.clear();
    blasts.clear();
    screens.clear();
    walls.clear();
    events.clear();
    say("reset");
    show();
}

void Neon::fill() {
    lanes_ = bolts_ = slides_ = 1;
    ultimate = {kPoints, kPoints};
    recharge = {0, 0};
}

void Neon::drop() {
    if (hands_ != Weapon) say("down");
    if (sprint_) say("sprint.end");
    if (summoned_) say("beam.over");
    hands_ = back_ = Weapon;
    sprint_ = summoned_ = firing_ = false;
    slide_ = 9999;
    buffered_ = 0;
    asked_ = {};
    // the FXCs of the concussion and of the overlay only show on a character alive (AresActorIsAliveAndValid)
    if (concussion_.on()) say("concussed.end");
    concussion_.clear();
    sight = {};
    show();
}

void Neon::take(Hands what) {
    hands_ = what;
    t_ = 0;
}

// After Fast Lane, Relay Bolt or the slide: the sprint, when it goes on, or the gun of the ultimate, or the weapon.
void Neon::giveBack() {
    const bool slid = hands_ == Slide;
    returned_ = true;
    if (back_ == Beam && summoned_) {
        take(Beam);
        sprint_ = true;
        ready_ = kDrawAgain;  // our choice: as when it is taken again (SetAlwaysFastEquipOnNormalEquip)
        say("beam.back");
    } else if (sprint_ && !slid) {
        take(Sprint);  // it comes back to High Gear by itself, without the wait before a slide
        say("sprint.back");
    } else {
        take(Weapon);
        sprint_ = false;
        draw_ = slid ? WeaponDraw::Instant : WeaponDraw::Quick;  // PostSlideRequipSpeed; Fast after the others
        say("down");
    }
    back_ = Weapon;
}

void Neon::startSprint(bool delayed) {
    sprint_ = true;
    sprinted_ = delayed ? 0 : 9999;
    take(Sprint);
    say("sprint.start");
}

void Neon::stopSprint(WeaponDraw how) {
    sprint_ = false;
    say("sprint.end");
    if (hands_ != Sprint) return;
    take(Weapon);
    draw_ = how;
    returned_ = true;
}

void Neon::summon() {
    ultimate.now = 0;
    summoned_ = true;
    fuel_ = 1;  // AuthAddFuel(1)
    slides_ = std::max(slides_, 1);  // HandleUltCast: Replenish(1)
    beamAmmo_ = float(kBeamMagazine);
    overheat_ = wait_ = 0;
    take(Beam);
    sprint_ = true;
    sprinted_ = 9999;
    ready_ = kFirstDraw;
    say("beam.summon");
}

// The fuel is over: the gun goes away, and so does the sprint.
void Neon::unsummon() {
    summoned_ = firing_ = false;
    say("beam.over");
    if (hands_ == Beam) {
        take(Weapon);
        sprint_ = false;
        draw_ = WeaponDraw::Quick;
        returned_ = true;
    }
    if (back_ == Beam) back_ = Weapon;
}

void Neon::burn(float dt) {
    const float before = fuel_;
    fuel_ = std::clamp(fuel_ + (summoned_ ? -kOverdriveBurns : sprint_ ? -kSprintBurns : kRefuel) * dt, 0.f, 1.f);
    if (before > 0 && fuel_ <= 0) {
        say("fuel.empty");
        if (summoned_) unsummon();
        if (sprint_) stopSprint(WeaponDraw::Quick);
    }
}

// The keys. Fast Lane and Relay Bolt keep the hands to their end (PreventUnequip): a key pressed then waits a little for them.
void Neon::answer(const AbilityInput& in, const World& world) {
    for (size_t k = 0; k < kAbilities; k++) asked_[k] = in.clicked[k] ? kWaits : asked_[k] - kStep;
    asked_[AbilityX] = in.clicked[AbilityX] ? 1.f : 0.f;
    const auto asks = [&](AbilityKey k) { return asked_[k] > 0; };
    const auto done = [&] { asked_ = {}; };
    if (blocksWeapons()) return;
    if (asks(AbilityX)) {
        if (summoned_ && hands_ != Beam) {
            done();
            take(Beam);
            sprint_ = true;
            ready_ = kDrawAgain;
            say("beam.again");
            return;
        }
        if (!summoned_ && ultimate.now >= ultimate.most) {
            done();
            summon();
            return;
        }
    }
    if (asks(AbilityE) && hands_ != Beam) {
        done();
        if (hands_ == Sprint) stopSprint(WeaponDraw::Quick);  // PostSprintRequipSpeed
        else if (fuel_ >= kLeastFuel) startSprint(true);
        return;
    }
    if (asks(AbilityC) && lanes_ > 0) {
        done();
        back_ = hands_ == Beam ? Beam : Weapon;
        take(Lane);
        throwLane(in, world);
    } else if (asks(AbilityQ) && bolts_ > 0) {
        done();
        back_ = hands_ == Beam ? Beam : Weapon;
        take(Bolt);
        throwBolt(in);
    }
}

void Neon::killed(bool byAbility) {
    if (!byAbility && ultimate.now < ultimate.most && ++ultimate.now == ultimate.most) say("ultimate.ready");
    if (summoned_) {
        fuel_ = std::min(1.f, fuel_ + 1);  // On Kill Recharge Amount
        say("fuel.full");
    }
    show();
}

void Neon::push(Command& c, const Player& p, const World&, float dt) const {
    const bool slides = slide_ < kSlideLasts;
    if (slides) c.crouch = true;  // our choice: the slide is the crouched state, which is what its buff speeds up
    // our choice: the bonus is of the acceleration too; without it the friction holds the run at 3675 / 4.75 = 774 uu/s
    if (sprint_ && p.onGround && !c.crouch && !c.walk) c.top *= kRun, c.accel *= kRun;
    if (!slides) return;
    c.accel *= kSlidePush;
    if (p.onGround) c.top *= kSlideCrouch;
    const float now = p.vel.x * slideWay_.x + p.vel.y * slideWay_.y;
    c.force = c.force + slideWay_ * (toward(now, kSlideSpeed, kSlidePull * dt) / dt);
    // what goes to the side, and up or down, is taken away
    const Vec3 side = Vec3{p.vel.x, p.vel.y, 0} - slideWay_ * now;
    if (const float n = std::hypot(side.x, side.y); n > 0) c.force = c.force - side * (std::min(1.f, kSlideBrakes * dt / n) / dt);
    c.force.z -= toward(0, p.vel.z, kSlideBrakes * dt) / dt;
}

bool Neon::canSlide(const AbilityInput& in, const Player& p) const {
    if (!sprint_ || sprinted_ < kBeforeSlide || slides_ <= 0 || (hands_ != Sprint && hands_ != Beam)) return false;
    const float speed = horizontalSpeed(p);
    if (speed <= kSlideFrom) return false;
    const float yaw = in.moves.yaw;
    return (p.vel.x * std::cos(yaw) + p.vel.y * std::sin(yaw)) / speed > kSlideAhead;
}

void Neon::beginSlide(const AbilityInput& in) {
    slides_--;
    buffered_ = 0;
    back_ = hands_ == Beam ? Beam : Weapon;
    sprint_ = firing_ = false;
    take(Slide);
    slide_ = 0;
    slideWay_ = wanted(in.moves);  // DashInMoveDirection: the keys, or else ahead
    if (const float n = std::hypot(slideWay_.x, slideWay_.y); n > .01f) slideWay_ = slideWay_ * (1 / n);
    else slideWay_ = {std::cos(in.moves.yaw), std::sin(in.moves.yaw), 0};
    say(back_ == Beam ? "slide.held" : "slide", 0, {}, true);  // FP_Sprinter_S0_X_SlideIn with the gun, E_CrouchIn without it
}

// Two walls, one on each side of the line where one looks, dropped on the floor below it.
void Neon::throwLane(const AbilityInput& in, const World& world) {
    lanes_--;
    const float flat = std::hypot(in.look.x, in.look.y);
    // our choice: it goes level, at the height of the eyes, whatever the pitch
    const Vec3 way = flat > 1e-4f ? Vec3{in.look.x / flat, in.look.y / flat, 0} : Vec3{std::cos(in.moves.yaw), std::sin(in.moves.yaw), 0};
    const Vec3 across{-way.y, way.x, 0};
    const RayHit ahead = world.raycast(in.eye, in.eye + way * kLaneMost);
    const float length = ahead.found ? std::max(0.f, ahead.t * kLaneMost - kLanePadding) : kLaneMost;
    const float reach = ahead.found ? ahead.t * kLaneMost : kDartReach;
    darts_.push_back({++lastId_, in.eye, way, in.eye - Vec3{0, 0, kDartBelow}, in.eye - Vec3{0, 0, kDartBelow}, ahead.n, 0, reach, ahead.found});
    say("lane.fly", lastId_, darts_.back().pos, false, way);
    Wall w{++lastId_, 0, {}, {}, way};
    for (float d = 0;; d = std::min(length, d + kLaneEvery)) {
        w.along.push_back(d);
        for (int s = 0; s < 2; s++) {
            const Vec3 middle = in.eye + way * d, side = middle + across * (s ? -kLaneApart : kLaneApart);
            const RayHit wall = world.raycast(middle, side);  // a side closer than that keeps it inside
            const Vec3 top = wall.found ? middle + (side - middle) * std::max(0.f, wall.t - .01f) : side;
            const RayHit floor = world.raycast(top, top - Vec3{0, 0, kLaneDrop});
            w.sides[size_t(s)].push_back(floor.found ? top - Vec3{0, 0, kLaneDrop * floor.t} : Vec3{top.x, top.y, feetZ_});  // no floor: the player's
        }
        if (d >= length) break;
    }
    say("lane.throw", w.id, in.eye);
    walls_.push_back(std::move(w));
}

void Neon::throwBolt(const AbilityInput& in) {
    bolts_--;
    const float flat = std::hypot(in.look.x, in.look.y), pitch = std::atan2(in.look.z, flat), deg = pitch / kRad;
    const float rise = std::min(pitch + kBoltArc, 89.9f * kRad);
    const Vec3 way = flat > 1e-4f ? Vec3{in.look.x / flat, in.look.y / flat, 0} : Vec3{std::cos(in.moves.yaw), std::sin(in.moves.yaw), 0};
    // SpeedByPitch of Sova's bolt: the higher one aims, the slower
    const float slower = deg <= 0 ? 1 : deg <= 89.5f ? 1 - .5f * deg / 89.5f : .5f + .25f * (deg - 89.5f) / .5f;
    const Vec3 from = in.eye + Vec3{0, 0, kBoltShift};
    flying_.push_back({++lastId_, from, from, (way * std::cos(rise) + Vec3{0, 0, std::sin(rise)}) * (kBoltSpeed * slower), 0, 0, 0});
    say("bolt.throw", lastId_, from);
    say("bolt.fly", lastId_, from);
}

// Where it lands on the floor it stays; from a wall or a ceiling it goes to the floor below (FindSpawnLocation).
void Neon::placeSphere(const Vec3& hit, const Vec3& normal, const World& world) {
    Vec3 at = hit;
    if (normal.z < .7f) {
        const Vec3 off = hit + normal * kOffWall;
        const RayHit floor = world.raycast(off, off - Vec3{0, 0, kFindFloor});
        at = floor.found ? off - Vec3{0, 0, kFindFloor * floor.t} : off;
    }
    spheres_.push_back({++lastId_, at, 0});
    say("bolt.sphere", lastId_, at);
}

void Neon::flyBolts(const World& world, float dt) {
    for (Flying& b : flying_) {
        b.before = b.pos;
        b.age += dt;
        const float deg = std::atan2(b.vel.z, std::hypot(b.vel.x, b.vel.y)) / kRad;
        // BoltGravityByPitch, by the charge and by where it goes
        const float heavier = deg <= 0 ? 1 : deg <= 89.5f ? 1 + .2f * deg / 89.5f : 1.2f + .8f * (deg - 89.5f) / .5f;
        b.vel.z -= kWorldGravity * kBoltGravity * kBoltCharge * heavier * dt;
        const Vec3 to = b.pos + b.vel * dt;
        const RayHit c = world.raycast(b.pos, to);
        const Vec3 moved = c.found ? (to - b.pos) * c.t : to - b.pos;
        b.travelled += std::sqrt(dot(moved, moved));
        b.pos = b.pos + moved;
        if (!c.found) {
            if (b.age >= kBoltLasts || b.travelled >= kBoltRange) {  // our choice: it goes without a sphere
                say("bolt.last", b.id, b.pos);
                b.id = 0;
            }
            continue;
        }
        const Vec3 n = dot(c.n, b.vel) > 0 ? c.n * -1.f : c.n;
        say("bolt.hit", b.id, b.pos);
        placeSphere(b.pos, n, world);
        if (b.bounces++ >= kBounces) {
            say("bolt.last", b.id, b.pos);
            b.id = 0;
            continue;
        }
        const Vec3 normal = n * dot(b.vel, n), along = b.vel - normal;
        b.vel = along * (1 - kFriction) - normal * kBounce;
        b.pos = b.pos + n;
    }
    std::erase_if(flying_, [](const Flying& b) { return b.id == 0; });
}

void Neon::spheres(const Player& p, float dt) {
    for (Sphere& s : spheres_) {
        s.age += dt;
        if (s.age < kSphereWaits) continue;
        // everyone in it, whoever threw it too, with no need to see it
        blasts.push_back({s.center, kSphereRadius, kSphereBelow, kSphereAbove, kConcuss});
        say("bolt.blast", s.id, s.center);
        if (std::hypot(p.pos.x - s.center.x, p.pos.y - s.center.y) <= kSphereRadius && p.pos.z <= s.center.z + kSphereAbove
            && p.pos.z + p.height >= s.center.z - kSphereBelow) {
            // ApplyConcuss(Concuss Duration): the buff, and what it shows, only comes when there was none
            if (!concussion_.on()) say("concussed");
            concussion_.add(kConcuss);
        }
        s.id = 0;
    }
    std::erase_if(spheres_, [](const Sphere& s) { return s.id == 0; });
}

std::vector<std::pair<int, int>> Neon::laneDecals(int points) {
    std::vector<std::pair<int, int>> pairs;
    bool everyOther = true;  // its default
    int last = -1;
    for (int i = 0; i < points; i++) {
        everyOther = !everyOther;
        if (!everyOther) continue;
        if (last >= 0) pairs.push_back({last, i});
        last = i;
    }
    return pairs;
}

// The dart that is seen: it goes along the line and, where a wall stopped the lane, hits it (FXC_Sprinter_4_ProjectileImpact).
void Neon::flyDarts(float dt) {
    for (Dart& d : darts_) {
        d.age += dt;
        d.before = d.pos;
        const float gone = std::min(d.reach, d.age * kDartSpeed);
        d.pos = d.from + d.way * gone - Vec3{0, 0, kDartBelow * std::max(0.f, 1 - d.age / kDartSettles)};
        if (gone < d.reach) continue;
        if (d.hits) say("lane.impact", d.id, d.pos, false, d.normal);  // MakeRotFromX of the normal
        say("lane.land", d.id, d.pos);
        d.id = 0;
    }
    std::erase_if(darts_, [](const Dart& d) { return d.id == 0; });
}

void Neon::lanes(float dt) {
    screens.clear();
    walls.clear();
    const float end = kLaneUp + kLaneLasts;
    for (Wall& w : walls_) {
        const float before = w.age;
        w.age += dt;
        const auto passes = [&](float at) { return before < at && w.age >= at; };
        const Vec3 middle = (w.sides[0].front() + w.sides[1].front()) * .5f;
        // SpawnGroundVFX: halfway between the two points, turned only about the up axis, toward the later one
        const auto pairs = laneDecals(int(w.along.size()));
        for (; w.decals < pairs.size() && w.along[size_t(pairs[w.decals].second)] <= w.age * kLaneSpeed; w.decals++)
            for (const auto& side : w.sides) {
                const Vec3 a = side[size_t(pairs[w.decals].first)], b = side[size_t(pairs[w.decals].second)];
                say("lane.decal", w.id, (a + b) * .5f, false, {b.x - a.x, b.y - a.y, 0});
            }
        if (passes(kLaneUp)) say("lane.up", w.id, middle);
        if (passes(end - kLaneTells)) say("lane.ends", w.id, middle);
        if (passes(end)) say("lane.down", w.id, middle);
        if (passes(end + kLowerAfter)) say("lane.decals.off", w.id, middle);  // the same Delay 0.05, then each one Deactivate()
        if (passes(end + kDissolves + kGone)) say("lane.gone", w.id, middle);
        // the sight is stopped from the start of the wall on, as the wave goes along it, and let through again the same way
        const float raised = kRaiseFrom + (kRaiseTo - kRaiseFrom) * std::clamp((w.age - kLaneUp) / kRaises, 0.f, 1.f);
        const float lowered = w.age < end + kLowerAfter ? -1 : kLowerTo * std::clamp((w.age - end - kLowerAfter) / kLowers, 0.f, 1.f);
        if (w.age < kLaneUp) continue;
        // seen from when they are up (SetHiddenInGame(false), SpawnTime and IsOpening at once) until the actor goes: their material
        // opens them along the line by itself; the warning starts EndTelegraphDuration before the end; at the end every section takes
        // the masked material and DeactivateTimeline dissolves it
        if (w.age < end + kDissolves + kGone)
            for (int s = 0; s < 2; s++) {
                AbilityWall a{w.id, s, "lane", w.sides[size_t(s)], w.way, w.age - kLaneUp};
                a.tells = w.age >= end - kLaneTells;
                a.tell = laneTell(w.age - (end - kLaneTells));
                a.ending = w.age >= end;
                a.dissolve = a.ending ? laneDissolve(w.age - end) : 1;
                walls.push_back(std::move(a));
            }
        for (const auto& side : w.sides)
            for (size_t i = 0; i + 1 < side.size(); i++)
                if (w.along[i] <= raised && w.along[i] >= lowered) screens.push_back({side[i], side[i + 1], kLaneHigh});
    }
    std::erase_if(walls_, [&](const Wall& w) { return w.age >= end + kDissolves + kGone; });
}

float Neon::laneBlind(float d) { return curvePiece(d, 21, 1, -.08389532f, 60, 0, -.008386965f); }

// FXC_Sprinter_4_Tunnel_Blind is applied to whoever the walls' Comp_Actor_WallMeshOverlap finds (HorizontalDistanceToWall, the same
// band and the same time as the damage: it is turned on after WallDamageStartDelay and off when the damage stops), the player who
// threw it too: nothing there asks for the team. While WallActive it sets the overlay to BlindCurve(GetDistanceToWall) times
// CurrentMaxAlpha, with its own two colors. GetDistanceToWall is the smaller, of the two walls, of X + |Y| of the native
// WallMesh::DistanceToWall(the eyes, WallFormingTime, WallOpenSpeed, 0.5, (200, 0), 0), which is not decompiled. Our reading: X
// the distance across from the eyes to the part of the wall that has opened, Y how far the eyes are above or below it; the three
// last arguments are left out.
void Neon::blind(const Vec3& eye, const Vec3& feet) {
    sight.veil = 0;
    sight.veilMain = kVeilMain;
    sight.veilFringe = kVeilFringe;
    if (harm(feet) <= 0) return;
    const float end = kLaneUp + kLaneLasts;
    float nearest = 1e9f;
    for (const Wall& w : walls_) {
        if (w.age < kLaneUp + kBurnsAfter || (w.age >= end && decal(w.age - end) <= .5f)) continue;
        const float open = (w.age - kLaneUp) * kWallOpens;  // from WallFormingTime, set when the walls are up
        for (const auto& side : w.sides)
            for (size_t i = 0; i + 1 < side.size() && w.along[i] <= open; i++) {
                const float low = std::min(side[i].z, side[i + 1].z), high = std::max(side[i].z, side[i + 1].z) + kLaneHigh;
                const float above = eye.z > high ? eye.z - high : eye.z < low ? low - eye.z : 0;
                nearest = std::min(nearest, flatDistance(eye, side[i], side[i + 1]) + above);
            }
    }
    sight.veil = nearest < 1e9f ? std::clamp(laneBlind(nearest), 0.f, 1.f) : 0;
}

float Neon::harm(const Vec3& feet) const {
    const float end = kLaneUp + kLaneLasts;
    for (const Wall& w : walls_) {
        if (w.age < kLaneUp + kBurnsAfter || (w.age >= end && decal(w.age - end) <= .5f)) continue;
        for (const auto& side : w.sides)
            for (size_t i = 0; i + 1 < side.size(); i++)
                if (flatDistance(feet, side[i], side[i + 1]) <= kBurnsNear && feet.z <= std::max(side[i].z, side[i + 1].z) + kLaneHigh
                    && feet.z >= std::min(side[i].z, side[i + 1].z) - kLaneHigh)
                    return kBurns;
    }
    return 0;
}

// The damage curve is external (18 up to 2000 uu, 10 from 4500 on); the head takes three times as much, the rest all of it.
Damage Neon::shotDamage() const {
    Damage d;
    d.distance = {0, 2000, 18, 0, 0, 0, 4500, 10, 0, 0};
    d.regions = {1, 3, 1};
    return d;
}

float Neon::shotRange() const { return 100000; }  // no HitScanMovement in the gun: the reach the extractor gives every gun without one

void Neon::beam(const AbilityInput& in, float dt) {
    if (ready_ > 0) {
        ready_ -= dt;
        return;
    }
    cool_ += dt;
    wait_ -= dt;
    if (overheat_ > 0 && (overheat_ -= dt) <= 0) say("beam.cooled");
    const bool fires = in.fire && overheat_ <= 0 && beamAmmo_ >= 1;
    if (fires && wait_ <= 0) {
        shots.push_back({1, 0, in.eye, in.look, 0});
        beamAmmo_ -= 1;
        wait_ += kBeamEvery;
        cool_ = 0;
        if (!firing_) say("beam.start", 0, {}, true);
        firing_ = true;
        if (beamAmmo_ < 1) {
            overheat_ = kOverheat;
            say("beam.overheat");
        }
    }
    if (!fires) wait_ = std::max(0.f, wait_);
    if (!fires && std::exchange(firing_, false)) say("beam.stop");
    if (cool_ >= kRefillsAfter && overheat_ <= 0) beamAmmo_ = std::min(float(kBeamMagazine), beamAmmo_ + kBeamRefills * dt);
}

void Neon::step(const AbilityInput& in, const Player& p, const World& world, float dt) {
    t_ += dt;
    sprinted_ += dt;
    if (concussion_.on()) {
        const float before = concussion_.level();
        concussion_.step(dt);
        if (!concussion_.on()) say("concussed.end");
        else if (before < concussion::kFadeSound && concussion_.level() >= concussion::kFadeSound) say("concussed.fading");
    }
    if (slide_ < kSlideLasts && (slide_ += dt) >= kSlideLasts) {
        slide_ = 9999;
        say("slide.end");
    }
    burn(dt);
    flyBolts(world, dt);
    spheres(p, dt);
    sight.concuss = concussion_.on() ? concussion_.level() : -1;
    sight.concussFor = concussion_.sinceStart();
    lanes(dt);
    blind(in.eye, p.pos);
    flyDarts(dt);

    const bool fireClick = in.fire && !lastFire_, burstClick = in.burst && !lastBurst_;
    lastFire_ = in.fire;
    lastBurst_ = in.burst;
    switch (hands_) {
        case Lane:
            if (t_ >= kLaneHands) giveBack();
            break;
        case Bolt:
            if (t_ >= kBoltHands) giveBack();
            break;
        case Slide:
            if (slide_ >= kSlideLasts && t_ >= kSlideLasts + kSlideResume) giveBack();
            break;
        case Sprint:
            if (in.leaves) stopSprint(WeaponDraw::Normal);
            else if (fireClick) stopSprint(WeaponDraw::Quick);
            break;
        case Beam:
            if (in.leaves) {
                if (std::exchange(firing_, false)) say("beam.stop");
                take(Weapon);
                sprint_ = false;
                draw_ = WeaponDraw::Normal;
                say("down");
            } else beam(in, dt);
            break;
        default:
            break;
    }

    feetZ_ = p.pos.z;
    answer(in, world);
    // the slide: the second button, with High Gear or the gun of the ultimate in the hands; asked in the air, it waits for the ground
    if (burstClick && canSlide(in, p)) buffered_ = kSlideBuffer + dt;
    if (buffered_ > 0) {
        buffered_ -= dt;
        if (!canSlide(in, p)) buffered_ = 0;
        else if (p.onGround) beginSlide(in);
    }
    returned_ = false;
    thrown.clear();
    for (const Flying& b : flying_) thrown.push_back({b.id, b.pos, b.before, b.vel, b.age});
    for (const Dart& d : darts_) thrown.push_back({d.id, d.pos, d.before, d.way * kDartSpeed, d.age});
    if (endless) {
        fill();
        fuel_ = 1;  // IsInfiniteAbilitiesEnabled: AuthAddFuel(1) every tick
    }
    show();
}

void Neon::show() {
    slots[AbilityC] = {lanes_, 1, lanes_ > 0 || hands_ == Lane, hands_ == Lane};
    slots[AbilityQ] = {bolts_, 1, bolts_ > 0 || hands_ == Bolt, hands_ == Bolt};
    slots[AbilityE] = {slides_, 1, sprint_ || hands_ == Slide || fuel_ >= kLeastFuel, sprint_ || hands_ == Slide};
    slots[AbilityX] = {summoned_ ? 1 : 0, 1, summoned_ || ultimate.now >= ultimate.most, hands_ == Beam};
    timer = {};
    fuel = fuel_;
    ultimate.active = summoned_;
    ammo = hands_ == Beam ? int(beamAmmo_) : -1;
    magazine = kBeamMagazine;
}
