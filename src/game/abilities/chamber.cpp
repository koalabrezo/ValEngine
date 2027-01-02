#include "game/abilities/chamber.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace {
    constexpr float kRad = .0174532925f;

    constexpr float kWaits = .22f;  // EquipQueueTime of the abilities
    // Ability_Deadeye_4_Trap. kEquip: the seconds of an equip that is not timed by a state are not in the files; this is the one of its
    // MultiTransitionState, which brings the card from another of his abilities.
    constexpr float kEquip = .8f, kChanges = .8f, kUnequips = .7f, kRecalls = .75f, kComesBack = 30;
    constexpr float kRange = 1200, kMostOverFloor = 400, kOffWall = 20, kSeenFrom[] = {10, 50};
    // Ability_Deadeye_E_Teleporter_Tethers and its GameObject, whose origin is kHangs over the floor. kRoom: ours, what has to be free over it
    constexpr float kAnchorRange = 850, kAnchorOverFloor = 750, kAnchorOffWall = 50, kHangs = 112, kRoom = 190;
    constexpr float kAgain = .4f, kAnchorPlaced = .6f, kAnchorTaken = .7f, kLeaving = .1f, kArriving = 1.2f, kAnchorBack = 30, kAnchorLife = 50, kUsable = .5f;
    constexpr float kTether = 1800, kTetherHigh = 2500, kTetherLow = 30;  // its reach, around a point this much below its origin
    constexpr float kAnchorLeaves = 1.1666666f - 1.0647196f, kAnchorAround = 40;  // kAnchorAround: half of its capsule, which is 30 wide
    // Gun_Deadeye_Q_Pistol and Gun_Deadeye_X_Giantslayer. They go away when the state of the last shot ends: 4 and .9 of them in a second
    constexpr int kBullets = 8, kShells = 5;
    constexpr float kPistolEnds = 1 / 4.f, kSniperEnds = 1 / .9f, kSummon = 2.3f;
    constexpr int kPoints = 8;  // the cost that the game shows; it is not in the files of the ability
    // Both states: how far the place that is aimed at may be from a floor to take it (NavmeshProjection), and how high it may be (TargetingMaxHeight)
    constexpr float kLedgeUp = 150, kLedgeIn = 50, kHighest = 800;
    constexpr float kFlat = .7f;  // ours: the least a floor looks up, about what one can walk on
    // the card leaves the hand when the clip hides it: .098 s of it, at .8 of its speed
    constexpr float kLeaves = .098f / .8f, kCardSpeed = 5000, kCardBelow = 15;  // kCardBelow: ours, from the eye to the hand
    // GameObject_Deadeye_E_Trap
    constexpr float kFinds = 1000, kAbove = 400, kBelow = 1000, kArms = 2, kLocks = .9f, kWarnsAgain = 3, kLife = 20;
    constexpr float kIdleTurn = 300 * kRad, kYawTurn = 1200 * kRad, kPitchTurn = 120 * kRad;
    constexpr float kGrowsAt = .15f, kGrowsFrom = .05f, kGrows = .75f;  // part of what is left, in each image of the game: here, in each step
    constexpr float kEye = 8.732f * 3, kAimAt = 15, kAround = 20 * 1.25f, kLooking = 6 * kRad;
    // Projectile_Deadeye_4_Trap_Dart
    constexpr float kDartSpeed = 20000, kDartRadius = 30, kDartFalls = 1000;
    constexpr float kDartLasts = 1;  // ours: with nothing in front of it
    constexpr float kBody = 42;      // the radius of a player
    // Patch_Deadeye_E_Slow_Large and its parent
    constexpr float kFieldLasts = 6, kFieldRadius = 600, kFieldSpeed = 2400, kFieldWaits = .01f, kFieldHigh = 80, kSlow = .5f;
    // what paints it: one piece in each cell, with the "Radius" of Deadeye_Inst_SlowPatch_Friendly. Following the floor by points is ours
    constexpr float kCell = 280, kPiece = 190, kSteep = 60, kOverFloor = 2;

    float length(const Vec3& v) { return std::sqrt(dot(v, v)); }
    bool isClear(const World& w, const Vec3& a, const Vec3& b) { return !w.raycast(a, b).found && !w.raycast(b, a).found; }
    float closer(float from, float to, float most) { return from + std::clamp(std::remainder(to - from, 6.2831853f), -most, most); }
}

void Chamber::refill() {
    hands_ = before_ = Weapon;
    t_ = back_ = anchorBack_ = equips_ = empty_ = 0;
    asked_ = {};
    charges_ = anchors_ = 1;
    bullets_ = kBullets;
    shells_ = 0;
    summons_ = knowsAnchor_ = instant_ = near_ = false;
    ultimate = {kPoints, kPoints};
    dart_ = 0;
    lands_.reset();
    trap_.reset();
    anchor_.reset();
    moved.reset();
    fields_.clear();
    fell_.clear();
    grounds.clear();
    thrown.clear();
    shots.clear();
    hits.clear();
    events.clear();
    say("reset");
    show({}, {}, {});
}

// Comp_GameObject_DisableOwnerDeath: the trap and the anchor stay, and do nothing else. The sniper is lost.
void Chamber::drop() {
    if (hands_ != Weapon) say("down");
    hands_ = before_ = Weapon;
    asked_ = {};
    shells_ = 0;
    summons_ = false;
    fell_.clear();
    moved.reset();
    if (trap_ && std::exchange(trap_->enabled, false)) say("trap.disabled", trap_->id, trap_->pos);
    if (anchor_ && std::exchange(anchor_->enabled, false)) say("anchor.disabled", anchor_->id, anchor_->pos);
    if (std::exchange(near_, false)) say("anchor.away");
    show({}, {}, {});
}

void Chamber::killed(bool byAbility) {
    if (!byAbility && ultimate.now < ultimate.most && ++ultimate.now == ultimate.most) say("ultimate.ready");
}

void Chamber::felled(const Vec3& feet) {
    if (hands_ == Sniper) fell_.push_back(feet);
}

AbilityKit::Draw Chamber::draw(bool wasBlocked) const {
    if (instant_) return Draw::Instant;
    if (hands_ == Sniper) return summons_ ? Draw::Normal : Draw::Quick;
    return hands_ == Weapon && wasBlocked ? Draw::Quick : Draw::Normal;
}

// Buff_Deadeye_E_PreventMovementAndUsing
void Chamber::push(Command& c, const Player&, const World&, float) const {
    if (hands_ != Leaving && hands_ != Arriving) return;
    c.forward = c.side = 0;
    c.jump = false;
}

// Where the card would go: the floor nearest to what one looks at, which is not always the one under it. Against the side of something it
// is the top of it, as long as it is near and its floor can be seen from here (bLedgePlacement): jumping, one puts it over what is higher.
// The steps are ours; the distances, those of its PlacementTargetingState.
Chamber::Spot Chamber::aim(const AbilityInput& in, const World& world, bool anchor) const {
    const Reach reach = anchor ? Reach{kAnchorRange, kAnchorOverFloor, kAnchorOffWall} : Reach{kRange, kMostOverFloor, kOffWall};
    const Vec3 end = in.eye + in.look * reach.range;
    const auto sees = [&](const Vec3& at) {
        if (anchor) return isClear(world, in.eye, at + Vec3{0, 0, kHangs}) && isClear(world, at + Vec3{0, 0, kSeenFrom[0]}, at + Vec3{0, 0, kRoom});
        return std::any_of(std::begin(kSeenFrom), std::end(kSeenFrom), [&](float up) { return isClear(world, in.eye, at + Vec3{0, 0, up}); });
    };
    const RayHit first = world.raycast(in.eye, end);
    Vec3 p = first.found ? in.eye + (end - in.eye) * first.t : end;
    const auto upward = [](const RayHit& h, const Vec3& way) { return dot(h.n, way) > 0 ? -h.n.z : h.n.z; };
    bool floor = first.found && upward(first, in.look) > kFlat;
    std::optional<Vec3> top;
    const Vec3 met = p;
    if (const float flat = std::hypot(first.n.x, first.n.y); first.found && !floor && flat > kFlat) {
        // into what was hit
        const float side = (first.n.x * in.look.x + first.n.y * in.look.y > 0 ? 1.f : -1.f) / flat;
        const Vec3 into{first.n.x * side, first.n.y * side, 0};
        for (int k = 1; k <= 3 && !top; k++) {
            const Vec3 over = p + into * (kLedgeIn * float(k) / 3) + Vec3{0, 0, kLedgeUp}, down{0, 0, -kLedgeUp};
            const RayHit ledge = world.raycast(over, over + down);
            const Vec3 at = over + down * ledge.t;
            if (ledge.found && upward(ledge, down) > kFlat && at.z - in.eye.z <= kHighest && sees(at) && isClear(world, in.eye, at + Vec3{0, 0, 1})) top = at;
        }
    }
    if (!floor) {
        if (first.found) p = p - in.look * std::min(reach.offWall, first.t * reach.range);
        const Vec3 down{0, 0, -reach.over};
        const RayHit under = world.raycast(p, p + down);
        floor = under.found && upward(under, down) > kFlat;
        if (under.found) p = p + down * under.t;
    }
    if (top && (!floor || top->z - met.z < met.z - p.z)) {
        p = *top;
        floor = true;
    }
    if (!floor) return {p, false};
    for (int k = 0; k < 8; k++) {
        const float g = float(k) * .7853982f;
        const Vec3 way{std::cos(g) * reach.offWall, std::sin(g) * reach.offWall, 0}, from = p + Vec3{0, 0, kSeenFrom[0]};
        if (const RayHit wall = world.raycast(from, from + way); wall.found) p = p - way * (1 - wall.t);
    }
    return {p, sees(p)};
}

// A trap goes away with another one in its place: it can only happen with endless abilities, and is ours.
void Chamber::leaveTrap(const char* as) {
    if (!trap_) return;
    say(as, trap_->id, trap_->pos);
    trap_.reset();
}

// The trap is there at once; the card that flies to it is only seen.
void Chamber::place(const Vec3& at, const AbilityInput& in) {
    charges_--;
    leaveTrap("trap.recalled");
    trap_ = Trap{.id = ++lastId_, .pos = at, .life = kLife, .size = kGrowsFrom, .yaw = std::atan2(in.look.y, in.look.x)};
    lands_ = at;
    take(Placing);
    say("trap.place");
    say("trap.form", trap_->id, at);
    say("trap.stands", trap_->id, at);
    say("trap.zone", trap_->id, at);
}

void Chamber::leaveAnchor(const char* as) {
    if (!anchor_) return;
    say(as, anchor_->id, anchor_->pos);
    anchor_.reset();
}

void Chamber::placeAnchor(const Vec3& at, const AbilityInput& in) {
    anchors_--;
    leaveAnchor("anchor.recalled");
    anchor_ = Anchor{.id = ++lastId_, .pos = at, .life = kAnchorLife, .yaw = std::atan2(in.look.y, in.look.x)};
    lands_ = at + Vec3{0, 0, kHangs};
    take(AnchorPlacing);
    say("anchor.place");
    for (const char* q : {"anchor.form", "anchor.stands", "anchor.zone"}) say(q, anchor_->id, at);
}

bool Chamber::inReach(const Player& player) const {
    if (!anchor_) return false;
    const Vec3 d = player.pos + Vec3{0, 0, player.height / 2} - (anchor_->pos + Vec3{0, 0, kHangs - kTetherLow});
    return std::hypot(d.x, d.y) <= kTether && std::fabs(d.z) <= kTetherHigh;
}

// It could be used right now, if its owner is on the ground: their screen says so (FXC_Deadeye_Q_TeleportCharged_WorldPostProcessWithOutlines).
bool Chamber::atHand(const Player& player) const {
    return anchor_ && anchor_->enabled && anchor_->age >= kUsable && anchorBack_ <= 0 && hands_ != Leaving && hands_ != Arriving && inReach(player);
}

// The key with the anchor already in its place.
void Chamber::askAnchor(const Player& player) {
    if (!anchor_->enabled || anchor_->age < kUsable || anchorBack_ > 0) return;
    if (!player.onGround) say("anchor.grounded");
    else if (!inReach(player)) say("anchor.far");
    else {
        keepGun();
        take(Leaving);
        say("anchor.depart");
        say("anchor.left", ++lastId_, player.pos + Vec3{0, 0, player.height / 2});
    }
}

// It finds the nearest one it can see around it, and once on it only loses it behind something (FindNearestValidTarget and its tick).
void Chamber::watch(const AbilityInput& in, const World& world, float dt) {
    if (!trap_) return;
    Trap& t = *trap_;
    t.age += dt;
    t.warned -= dt;
    if (t.age >= kGrowsAt && t.size < 1) t.size = 1 - t.size <= .05f ? 1 : t.size + std::clamp((1 - t.size) * kGrows, .05f, 1.f);
    if (!t.enabled || t.age < kArms) return;
    if (!std::exchange(t.armed, true)) {
        say("trap.enabled", t.id, t.pos);
        say("trap.idle", t.id, t.pos);
    }
    const Vec3 eye = t.pos + Vec3{0, 0, kEye};
    const auto sees = [&](const AbilityFoe& f) { return isClear(world, eye, f.feet + Vec3{0, 0, f.eye}); };
    const auto middle = [](const AbilityFoe& f) { return f.feet + Vec3{0, 0, f.height / 2}; };
    const AbilityFoe* on = nullptr;
    if (t.target) {
        for (const AbilityFoe& f : in.foes)
            if (f.who == *t.target) on = &f;
        if (!on || !sees(*on)) {
            t.target.reset();
            on = nullptr;
            say("trap.cancel", t.id, t.pos);
        }
    } else {
        float least = kFinds;
        for (const AbilityFoe& f : in.foes) {
            const Vec3 d = middle(f) - eye;
            const float away = std::hypot(d.x, d.y);
            if (away > least || d.z > kAbove || d.z < -kBelow || !sees(f)) continue;
            least = away;
            on = &f;
        }
        if (on) {
            t.target = on->who;
            t.locks = 0;
            say("trap.charge", t.id, t.pos);
            if (t.warned <= 0) {
                t.warned = kWarnsAgain;
                say("trap.detected");
            }
        }
    }
    if (!on) {
        t.yaw = std::remainder(t.yaw + kIdleTurn * dt, 6.2831853f);
        t.pitch = closer(t.pitch, 0, kIdleTurn * dt);
        return;
    }
    const Vec3 d = middle(*on) - t.pos;
    t.yaw = closer(t.yaw, std::atan2(d.y, d.x), kYawTurn * dt);
    t.pitch = closer(t.pitch, std::atan2(d.z, std::hypot(d.x, d.y)), kPitchTurn * dt);
    if ((t.locks += dt) < kLocks) return;
    const Vec3 way = on->feet + Vec3{0, 0, on->eye} - eye;
    dart_ = t.id;
    thrown.push_back({dart_, eye, eye, way * (kDartSpeed / std::max(1.f, length(way))), 0, 0, 0, "trap.fly"});
    leaveTrap("trap.fire");
}

// What is in the air: the card, which only goes to its place, and the dart, which hits who it finds.
void Chamber::fly(const AbilityInput& in, const World& world, float dt) {
    const bool anchor = hands_ == AnchorPlacing;
    if (const float leaves = anchor ? kAnchorLeaves : kLeaves; lands_ && (anchor || hands_ == Placing) && t_ >= leaves && t_ - dt < leaves) {
        const Vec3 from = in.eye - Vec3{0, 0, kCardBelow}, way = *lands_ - from;
        thrown.push_back({lastId_, from, from, way * (kCardSpeed / std::max(1.f, length(way))), 0, 0, 0, anchor ? "" : "trap.fly"});
        say(anchor ? "anchor.fly" : "trap.fly", lastId_, from);
    }
    for (Thrown& s : thrown) {
        s.before = s.pos;
        s.age += dt;
        const Vec3 way = s.vel * dt, to = s.pos + way;
        if (s.id != dart_) {
            const bool there = !lands_ || s.age * kCardSpeed >= kRange * 2 || dot(*lands_ - to, s.vel) <= 0;
            s.pos = there && lands_ ? *lands_ : to;
            if (!there) continue;
            say(s.looks.empty() ? "anchor.lands" : "trap.lands", s.id, s.pos);
            lands_.reset();
            s.id = 0;
            continue;
        }
        const RayHit wall = world.raycast(s.pos, to);
        float ends = wall.found ? wall.t : 1;
        const AbilityFoe* hit = nullptr;
        for (const AbilityFoe& f : in.foes) {
            // where it passes closest to them, going around
            const Vec3 d = f.feet - s.pos;
            const float flat = way.x * way.x + way.y * way.y;
            const float u = flat > 1e-6f ? std::clamp((d.x * way.x + d.y * way.y) / flat, 0.f, ends) : 0;
            const Vec3 at = s.pos + way * u;
            if (std::hypot(at.x - f.feet.x, at.y - f.feet.y) > kBody + kDartRadius || at.z < f.feet.z - kDartRadius || at.z > f.feet.z + f.height + kDartRadius) continue;
            ends = u;
            hit = &f;
        }
        s.pos = s.pos + way * ends;
        if (hit) {
            hits.push_back(hit->who);
            say("trap.hit");
        }
        if (hit || wall.found) open(s.id, s.pos - way * (1 / std::max(1.f, length(way))), world);
        else if (s.age < kDartLasts) continue;
        s.id = dart_ = 0;
    }
    std::erase_if(thrown, [](const Thrown& s) { return s.id == 0; });
    for (const Vec3& feet : std::exchange(fell_, {})) open(++lastId_, feet + Vec3{0, 0, kFieldHigh / 2}, world);
    for (Field& f : fields_)
        if ((f.age += dt) >= kFieldLasts) say("slow.closes", f.id, f.center);
    for (Ground& g : grounds) g.age += dt;
    std::erase_if(fields_, [](const Field& f) { return f.age >= kFieldLasts; });
    std::erase_if(grounds, [](const Ground& g) { return g.age >= kFieldLasts; });
}

void Chamber::open(int id, const Vec3& from, const World& world) {
    const Vec3 down{0, 0, -kDartFalls};
    const RayHit floor = world.raycast(from, from + down);
    if (!floor.found) return;
    fields_.push_back({id, from + down * floor.t, 0});
    say("slow.open", id, fields_.back().center);
    cover(fields_.back(), world);
}

// What is seen of it on the floor, where it slows: each cell of the field whose center is inside has one piece.
void Chamber::cover(const Field& f, const World& world) {
    constexpr int kFar = int(kFieldRadius / kCell);
    Ground& g = grounds.emplace_back(Ground{.id = f.id, .looks = "slow.open", .center = f.center, .lasts = kFieldLasts});
    const Vec3 up{0, 0, kFieldHigh / 2}, high{0, 0, kFieldHigh}, down{0, 0, -2 * kFieldHigh};
    const auto floorAt = [&](const Vec3& p, Vec3& at) {
        const RayHit h = world.raycast(p + high, p + high + down);
        at = p + high + down * h.t + Vec3{0, 0, kOverFloor};
        return h.found;
    };
    for (int i = -kFar; i <= kFar; i++)
        for (int j = -kFar; j <= kFar; j++) {
            const Vec3 away{float(i) * kCell, float(j) * kCell, 0};
            const float far = length(away);
            GroundPiece p;
            if (far > kFieldRadius || !floorAt(f.center + away, p.middle) || !isClear(world, f.center + up, p.middle + up)) continue;
            p.from = far / kFieldSpeed + kFieldWaits;
            for (int k = 0; k < GroundPiece::kSide * GroundPiece::kSide; k++) {
                const auto side = [](int n) { return (2 * float(n) / float(GroundPiece::kSide - 1) - 1) * kPiece; };
                Vec3& at = p.points[size_t(k)];
                const Vec3 flat = p.middle + Vec3{side(k % GroundPiece::kSide), side(k / GroundPiece::kSide), 0};
                p.there[size_t(k)] = floorAt(flat, at) && std::fabs(at.z - p.middle.z) <= kSteep && isClear(world, p.middle + up, at + up);
            }
            g.pieces.push_back(std::move(p));
        }
}

// Everybody inside, also its owner: ShouldHitAllies. The field follows the ground and does not go through walls.
float Chamber::slows(const Vec3& feet, const World& world) const {
    for (const Field& f : fields_) {
        const float radius = std::min(kFieldRadius, kFieldSpeed * (f.age - kFieldWaits));
        const Vec3 d = feet - f.center, up{0, 0, kFieldHigh / 2};
        if (radius > 0 && std::hypot(d.x, d.y) <= radius && std::fabs(d.z) <= kFieldHigh && isClear(world, f.center + up, feet + up)) return kSlow;
    }
    return 1;
}

// The shots of the others. Those of its owner do nothing to them (Buff_Global_NoAllyDamage).
bool Chamber::struck(const Vec3& from, const Vec3& dir, float until, float damage) {
    const auto meets = [&](const Vec3& at, float around) {
        const Vec3 d = at - from;
        const float along = dot(d, dir);
        return along >= 0 && along <= until && length(d - dir * along) <= around;
    };
    bool met = false;
    if (trap_ && meets(trap_->pos + Vec3{0, 0, kAimAt}, kAround)) {
        met = true;
        if ((trap_->life -= damage) <= 0) leaveTrap("trap.destroyed");
    }
    if (anchor_ && meets(anchor_->pos + Vec3{0, 0, kHangs}, kAnchorAround)) {
        met = true;
        // it does not come back in this round
        if ((anchor_->life -= damage) <= 0) {
            leaveAnchor("anchor.destroyed");
            say("anchor.alert");
            anchorBack_ = 0;
        }
    }
    return met;
}

// Their use key has no limit of distance and needs no line of sight, only to look at them.
bool Chamber::looksAt(const Vec3& at, float around, const AbilityInput& in) const {
    const Vec3 d = at - in.eye;
    const float away = std::max(1.f, length(d));
    return std::acos(std::clamp(dot(d, in.look) / away, -1.f, 1.f)) < kLooking + std::atan(around / away);
}

bool Chamber::canTakeTrap(const AbilityInput& in) const {
    return trap_ && trap_->enabled && !blocksWeapons() && looksAt(trap_->pos + Vec3{0, 0, kAimAt}, kAround, in);
}

bool Chamber::canTakeAnchor(const AbilityInput& in) const {
    return anchor_ && anchor_->enabled && anchor_->age >= kUsable && !blocksWeapons() && looksAt(anchor_->pos + Vec3{0, 0, kHangs}, kAnchorAround, in);
}

// What an ability that is about to take the hands will give them back.
void Chamber::keepGun() {
    if (holdsGun() || hands_ == Weapon) before_ = hands_;
}

void Chamber::take(Hands what) {
    hands_ = what;
    t_ = empty_ = 0;
    asked_ = {};
    instant_ = false;
}

// His gun, when it was out and still has bullets, or else the weapon.
void Chamber::giveBack() {
    const bool goesOn = (before_ == Pistol && bullets_ > 0) || (before_ == Sniper && shells_ > 0);
    const auto asked = asked_;  // what was asked for meanwhile still comes
    take(goesOn ? before_ : Weapon);
    asked_ = asked;
    before_ = Weapon;
    say("down");
}

// What is in the hands goes on.
void Chamber::handle(const AbilityInput& in, const World& world) {
    const bool anchor = hands_ == AnchorCard;
    switch (hands_) {
        case Card:
        case AnchorCard:
            if (in.leaves) {
                take(Weapon);
                say("down");
            } else if (in.fire && t_ >= equips_)
                if (const Spot s = aim(in, world, anchor); s.valid) anchor ? placeAnchor(s.at, in) : place(s.at, in);
            break;
        case Placing:
            if (t_ >= kUnequips) giveBack();
            break;
        case Recalling:
            if (t_ >= kRecalls) giveBack();
            break;
        case AnchorPlacing:
            if (t_ >= kAnchorPlaced) giveBack();
            break;
        case Taking:
            if (t_ >= kAnchorTaken) giveBack();
            break;
        case Leaving:
            if (t_ < kLeaving) break;
            if (!anchor_) {  // destroyed in the meantime
                giveBack();
                break;
            }
            moved = anchor_->pos;
            if (!endless) anchorBack_ = kAnchorBack;
            take(Arriving);
            say("anchor.arrive");
            say("anchor.there", ++lastId_, anchor_->pos + Vec3{0, 0, kHangs});
            break;
        case Arriving:
            if (t_ < kArriving) break;
            giveBack();
            instant_ = true;
            break;
        case Pistol:
        case Sniper:
            if (hands_ == Sniper && t_ >= kSummon) summons_ = false;
            if (in.leaves && !summons_) take(Weapon);
            break;
        default:
            break;
    }
}

// The bullets of his guns, which somebody else shoots.
void Chamber::shootGun(float dt) {
    if (!holdsGun()) return;
    int& left = hands_ == Pistol ? bullets_ : shells_;
    left = endless ? (hands_ == Pistol ? kBullets : kShells) : std::min(left, loaded);
    empty_ = left > 0 ? 0 : empty_ + dt;
    if (empty_ >= (hands_ == Pistol ? kPistolEnds : kSniperEnds)) take(Weapon);
}

// The keys. What comes too soon waits a little for the hands.
void Chamber::answer(const AbilityInput& in, const Player& player) {
    for (size_t k = 0; k < kAbilities; k++) asked_[k] = in.clicked[k] ? kWaits : asked_[k] - dt_;
    if (blocksWeapons()) return;
    if (in.use && canTakeTrap(in)) {
        leaveTrap("trap.recalled");
        say("trap.recall");
        keepGun();
        take(Recalling);
        if (!endless) back_ = kComesBack;
    } else if (in.use && canTakeAnchor(in)) {
        leaveAnchor("anchor.recalled");
        say("anchor.recall");
        keepGun();
        take(Taking);
        anchors_ = 1;
        if (!endless) anchorBack_ = kAnchorBack;
    } else if (asked_[AbilityC] > 0 && hands_ != Card && charges_ > 0) {
        const bool changes = hands_ == AnchorCard;
        keepGun();
        take(Card);
        equips_ = changes ? kChanges : kEquip;
        say(changes ? "trap.change" : "trap.equip");
    } else if (asked_[AbilityE] > 0 && anchor_) {
        asked_[AbilityE] = 0;
        askAnchor(player);
    } else if (asked_[AbilityE] > 0 && hands_ != AnchorCard && anchors_ > 0 && anchorBack_ <= 0) {
        const bool changes = hands_ == Card, again = std::exchange(knowsAnchor_, true);
        keepGun();
        take(AnchorCard);
        equips_ = changes ? kChanges : again ? kAgain : kEquip;
        say(changes ? "anchor.change" : again ? "anchor.again" : "anchor.equip");
    } else if (asked_[AbilityQ] > 0 && hands_ != Pistol && bullets_ > 0 && armed) {
        if (takesHands()) say("down");
        take(Pistol);
    } else if (asked_[AbilityX] > 0 && hands_ != Sniper && armed && (shells_ > 0 || ultimate.now >= ultimate.most)) {
        if (takesHands()) say("down");
        take(Sniper);
        if (shells_ > 0) return;
        shells_ = kShells;
        if (!endless) ultimate.now = 0;
        summons_ = true;
        say("sniper.first");
    }
}

void Chamber::step(const AbilityInput& in, const Player& player, const World& world, float dt) {
    dt_ = dt;
    t_ += dt;
    if (back_ > 0 && (back_ -= dt) <= 0) {
        back_ = 0;
        charges_ = 1;
    }
    if (anchorBack_ > 0 && (anchorBack_ -= dt) <= 0) {
        anchorBack_ = 0;
        say("anchor.ready");
    }
    if (anchor_) anchor_->age += dt;
    watch(in, world, dt);
    shootGun(dt);
    handle(in, world);
    fly(in, world, dt);
    if (endless) {
        charges_ = 1;
        bullets_ = kBullets;
        back_ = anchorBack_ = 0;
        if (!anchor_) anchors_ = 1;
        ultimate.now = ultimate.most;
    }
    answer(in, player);
    if (const bool now = atHand(player); now != std::exchange(near_, now)) say(now ? "anchor.near" : "anchor.away");
    show(in, player, world);
}

void Chamber::show(const AbilityInput& in, const Player& player, const World& world) {
    const bool blocked = blocksWeapons();
    slots = {};
    slots[AbilityC] = {charges_, 1, charges_ > 0 || hands_ == Card, hands_ == Card, back_};
    slots[AbilityQ] = {bullets_, kBullets, bullets_ > 0, hands_ == Pistol};
    const bool jumps = hands_ == Leaving || hands_ == Arriving;
    slots[AbilityE] = {anchor_ ? int(anchorBack_ <= 0) : anchorBack_ <= 0 ? anchors_ : 0, 1,
        anchorBack_ <= 0 && (anchor_ ? anchor_->enabled && inReach(player) : anchors_ > 0), hands_ == AnchorCard || jumps, anchorBack_, near_};
    slots[AbilityX] = {shells_ > 0 ? 1 : 0, 1, shells_ > 0 || ultimate.now >= ultimate.most, hands_ == Sniper};
    ultimate.active = shells_ > 0;
    gun = hands_ == Pistol ? "Headhunter" : hands_ == Sniper ? "Tour De Force" : "";
    loaded = hands_ == Pistol ? bullets_ : hands_ == Sniper ? shells_ : 0;
    rest = hands_ == Card || hands_ == Placing ? "trap" : hands_ == AnchorCard || hands_ == AnchorPlacing ? "anchor" : "";
    places = hands_ == Card || hands_ == AnchorCard;
    usable = !blocked && (canTakeTrap(in) || canTakeAnchor(in));
    const std::vector<Placed> before = std::exchange(placed, {});
    if (trap_) {
        placed.push_back({trap_->id, "trap", trap_->pos, trap_->size, trap_->yaw, trap_->pitch, trap_->yaw, trap_->pitch});
        for (const Placed& p : before)
            if (p.id == trap_->id) placed.back().yawBefore = p.yaw, placed.back().pitchBefore = p.pitch;
    }
    if (anchor_) placed.push_back({anchor_->id, "anchor", anchor_->pos, 1, anchor_->yaw, 0, anchor_->yaw, 0});
    const bool anchor = hands_ == AnchorCard;
    if ((hands_ != Card && !anchor) || t_ < equips_) return;
    const Spot s = aim(in, world, anchor);
    const float yaw = anchor ? std::atan2(in.look.y, in.look.x) : 0;
    placed.push_back({0, std::string(anchor ? "anchor" : "trap") + (s.valid ? ".aim" : ".cannot"), s.at, 1, yaw, 0, yaw, 0});
}
