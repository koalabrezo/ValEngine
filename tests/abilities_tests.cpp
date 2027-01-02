#include "game/abilities/chamber.h"
#include "game/abilities/jett.h"
#include <cmath>
#include <cstdio>
#include <functional>
#include <utility>

static int failures = 0;

static void verifies(const char* name, float value, float lo, float hi) {
    const bool ok = value >= lo && value <= hi;
    std::printf("%s %-44s %.3f (expected %.3f to %.3f)\n", ok ? "ok   " : "FAIL", name, value, lo, hi);
    failures += !ok;
}

// A player with a kit in a place, moved as the application does.
template <class Kit> struct MatchOf {
    World world;
    MovementSettings a;
    Player p;
    Kit kit;
    AbilityInput in;
    float t = 0;

    explicit MatchOf(std::initializer_list<Box> boxes) {
        for (const Box& b : boxes) world.add(b);
        world.prepare();
        p.pos.z = 1;
        run(.5f);
    }

    void step() {
        Command c = in.moves;
        kit.push(c, p, world, kStep);
        stepMovement(p, c, a, world);
        in.eye = p.pos + Vec3{0, 0, p.eye};
        world.veils.clear();
        kit.step(in, p, world, kStep);
        for (const SmokeCloud& s : kit.clouds) world.veils.push_back({s.center, s.radius()});
        in.clicked = {};
        in.moves.jump = false;
        t += kStep;
    }

    void run(float seconds, const std::function<void()>& each = {}) {
        for (int k = int(std::lround(seconds / kStep)); k > 0; k--) {
            step();
            if (each) each();
        }
    }

    void press(AbilityKey k) { in.clicked[size_t(k)] = true; }
    bool heard(const std::string& name) const {
        for (const AbilityEvent& e : kit.events)
            if (e.name == name) return true;
        return false;
    }
};

using Match = MatchOf<Jett>;

static const Box kFloor{{-9000, -9000, -50}, {9000, 9000, 0}};

static void updraft() {
    Match m{{kFloor}};
    float top = 0;
    const auto higher = [&] { top = std::fmax(top, m.p.pos.z); };
    m.press(AbilityQ);
    m.run(.09f, higher);
    verifies("updraft waits 0.1 s", top, -1, 1);
    m.run(2, higher);
    verifies("updraft height from the ground (uu)", top, 380, 480);
    verifies("no charge left", float(m.kit.slots[AbilityQ].charges), 0, 0);
    verifies("the weapon came back", float(m.kit.takesHands()), 0, 0);
    Match j{{kFloor}};
    top = 0;
    const auto higher2 = [&] { top = std::fmax(top, j.p.pos.z); };
    j.in.moves.jump = true;
    j.run(.3f, higher2);
    j.press(AbilityQ);
    j.run(2, higher2);
    verifies("jump and updraft (uu)", top, 350, 520);
    // the key held: it falls slowly
    Match g{{kFloor}};
    g.press(AbilityQ);
    g.in.moves.jumpHeld = true;
    float fastest = 0;
    int n = 0;
    g.step();
    while ((!g.p.onGround || g.t < 1) && ++n < 9999) {
        g.step();
        fastest = std::fmin(fastest, g.p.vel.z);
    }
    verifies("glide falls at 210, a bit more by the floor (uu/s)", -fastest, 200, 235);
    verifies("updraft with glide in the air (s)", n * kStep, 2, 4.5f);
    // from a jump on the ground: with the key held the fall has 0.06 of the gravity, and without it, or with the wheel, all of it
    const auto jumpFor = [](bool held) {
        Match m{{kFloor}};
        m.in.moves.jump = true;
        m.in.moves.jumpHeld = held;
        m.step();
        const float from = m.t;
        while (!m.p.onGround && m.t < 9) m.step();
        return m.t - from;
    };
    verifies("jump without holding (s)", jumpFor(false), .65f, .69f);
    verifies("jump held from the ground (s)", jumpFor(true), 1.55f, 1.75f);
}

static float dashFrom(float forward, float side, Vec3* end = nullptr, bool air = false) {
    Match m{{kFloor}};
    m.press(AbilityE);
    m.run(.9f);
    m.press(AbilityE);
    m.run(.05f);
    verifies("not before it is ready", horizontalSpeed(m.p), 0, 1);
    m.run(.1f);
    if (air) {
        m.in.moves.jump = true;
        m.run(.2f);
    }
    m.in.moves.forward = forward;
    m.in.moves.side = side;
    const Vec3 from = m.p.pos;
    m.press(AbilityE);
    m.step();
    m.in.moves.forward = m.in.moves.side = 0;
    m.run(.45f);
    const Vec3 d = m.p.pos - from;
    if (end) *end = d;
    return std::hypot(d.x, d.y);
}

static void dash() {
    Vec3 d;
    verifies("dash distance (uu)", dashFrom(1, 0), 1040, 1055);
    verifies("dash to the right (uu)", dashFrom(0, 1, &d), 1040, 1200);
    verifies("and only to the right", std::fabs(d.x), 0, 1);
    verifies("without keys it goes ahead", dashFrom(0, 0, &d), 1040, 1200);
    verifies("ahead", d.x, 1040, 1200);
    verifies("in the air (uu)", dashFrom(1, 0, nullptr, true), 1115, 1130);
    Match m{{kFloor}};
    m.press(AbilityE);
    m.run(8.4f);
    verifies("still ready after 7.4 s", m.kit.timer.left, .05f, .15f);
    m.run(.4f);
    m.press(AbilityE);
    m.run(.2f);
    verifies("lost when not used", horizontalSpeed(m.p) + float(m.kit.slots[AbilityE].ready), 0, 0);
    m.kit.killed(false);
    verifies("one kill is not enough", float(m.kit.slots[AbilityE].charges), 0, 0);
    m.kit.killed(false);
    verifies("two kills bring it back", float(m.kit.slots[AbilityE].charges), 1, 1);
    Match w{{kFloor, {{300, -900, 0}, {400, 900, 400}}}};
    w.press(AbilityE);
    w.run(1.1f);
    w.press(AbilityE);
    w.run(.3f);
    verifies("a wall stops it", w.p.pos.x, 257, 258.1f);
    verifies("and gives the weapon back sooner", float(w.kit.takesHands()), 0, 0);
}

static void smoke() {
    Match m{{kFloor, {{1500, -3000, 0}, {1600, 3000, 900}}}};
    m.in.down[AbilityC] = true;
    m.press(AbilityC);
    m.run(1);
    verifies("one cloud", float(m.kit.clouds.size()), 1, 1);
    verifies("off the wall", m.kit.clouds[0].center.x, 1430, 1440);
    m.run(.3f);
    verifies("full size (uu)", m.kit.clouds[0].radius(), 335, 335);
    const Vec3 c = m.kit.clouds[0].center;
    verifies("hides what is behind it", float(m.world.sees(c + Vec3{0, -900, 0}, c + Vec3{0, 900, 0})), 0, 0);
    verifies("and not what is beside it", float(m.world.sees(c + Vec3{-500, -900, 0}, c + Vec3{-500, 900, 0})), 1, 1);
    verifies("inside, only close", float(m.world.sees(c, c + Vec3{-200, 0, 0})) - float(m.world.sees(c, c + Vec3{-600, 0, 0})), 1, 1);
    verifies("bullets go through", float(m.world.raycast(c + Vec3{0, -900, 0}, c + Vec3{0, 900, 0}).found), 0, 0);
    m.run(2.4f);
    verifies("it is gone 3 s after it opened", float(m.kit.clouds.size()), 0, 0);
    Match b{{kFloor}};
    b.in.down[AbilityC] = true;
    b.press(AbilityC);
    b.run(.05f);
    b.in.look = {0, 1, 0};
    b.run(.35f);
    verifies("the key held bends it", std::atan2(b.kit.thrown[0].vel.y, b.kit.thrown[0].vel.x) * 57.3f, 88, 92);
    b.in.down[AbilityC] = false;
    b.in.look = {1, 0, 0};
    b.run(.1f);
    verifies("and falls, 1125 uu/s2", b.kit.thrown[0].vel.z, -115, -100);
    verifies("released, it goes on", std::atan2(b.kit.thrown[0].vel.y, b.kit.thrown[0].vel.x) * 57.3f, 88, 92);
}

static void bladeStorm() {
    Match m{{kFloor}};
    m.press(AbilityX);
    m.in.fire = true;
    m.run(1);
    verifies("nothing before it is out", float(m.kit.shots.size()), 0, 0);
    m.run(.05f);
    verifies("the first one", float(m.kit.shots.size()), 1, 1);
    verifies("without any error", m.kit.shots[0].spread, 0, 0);
    m.run(.334f);
    verifies("three in 0.334 s", float(m.kit.shots.size()), 3, 3);
    m.kit.killed(true);
    verifies("a kill brings all back", float(m.kit.ammo), 5, 5);
    m.in.fire = false;
    m.run(.2f);
    m.in.burst = true;
    m.run(.1f);
    m.in.burst = false;
    verifies("and sounds like five", float(m.heard("knives.burst5")), 1, 1);
    verifies("the burst throws what is left", float(m.kit.shots.back().count), 5, 5);
    m.kit.killed(true);
    verifies("and brings nothing back", float(m.kit.ammo), 0, 0);
    m.run(.5f);
    verifies("the weapon comes back", float(m.kit.takesHands()), 0, 0);
    m.press(AbilityX);
    m.run(.1f);
    verifies("no second one without points", float(m.kit.takesHands()), 0, 0);
    for (int n = 0; n < 7; n++) m.kit.killed(false);
    verifies("seven kills are not enough", float(m.heard("ultimate.ready")), 0, 0);
    for (int n = 0; n < 2; n++) m.kit.killed(false);
    verifies("the eighth is", float(m.heard("ultimate.ready")), 1, 1);
    // put away and taken again
    Match k{{kFloor}};
    k.press(AbilityX);
    k.run(1.1f);
    k.in.fire = true;
    k.step();
    k.in.fire = false;
    k.in.leaves = true;
    k.step();
    k.in.leaves = false;
    verifies("another weapon puts it away", float(k.kit.takesHands()), 0, 0);
    k.press(AbilityX);
    k.run(.1f);
    verifies("and it still has the other four", float(k.kit.ammo), 4, 4);
    // all thrown and another weapon at once: it is over, and the next one starts from the beginning
    Match n{{kFloor}};
    n.kit.endless = true;
    n.press(AbilityX);
    n.run(1.1f);
    n.in.fire = true;
    while (n.kit.ammo > 0) n.step();
    n.in.fire = false;
    n.in.leaves = true;
    n.step();
    n.in.leaves = false;
    n.kit.events.clear();
    n.press(AbilityX);
    n.run(.1f);
    verifies("after the last knife it is taken out as new", float(n.heard("knives.first")), 1, 1);
    verifies("with five", float(n.kit.ammo), 5, 5);
    // flying, falling or running, they go where the player looks
    Match f{{kFloor}};
    f.press(AbilityX);
    f.run(1.1f);
    f.press(AbilityQ);
    f.in.moves.forward = f.in.moves.side = 1;
    f.in.fire = true;
    f.in.look = {.6f, 0, .8f};
    f.run(1.2f);
    verifies("knives thrown in the air", float(f.kit.shots.size()), 3, 5);
    for (const AbilityShot& s : f.kit.shots) verifies("without any error", s.spread + std::fabs(s.dir.x - .6f) + std::fabs(s.dir.z - .8f), 0, 0);
    // the updraft gives the knives back, not the weapon
    k.press(AbilityQ);
    k.run(.8f);
    verifies("back to the knives after the updraft", float(k.kit.ammo), 4, 4);
    verifies("with the quick draw", float(k.heard("knives.back")), 1, 1);
    // a throw and a dash right after it
    const auto dashes = [](bool burst, float drawn, bool endless = false) {
        Match d{{kFloor}};
        d.kit.endless = endless;
        d.press(AbilityE);
        d.run(1.1f);
        d.press(AbilityX);
        d.run(drawn);
        (burst ? d.in.burst : d.in.fire) = drawn > 1;
        d.run(.05f);
        d.in.burst = d.in.fire = false;
        d.kit.events.clear();
        d.press(AbilityE);
        d.run(.59f);
        return d;
    };
    Match one = dashes(false, 1.1f);
    verifies("the dash holds the hands to its end", float(one.kit.blocksWeapons()), 1, 1);
    one.run(.03f);
    verifies("and gives back the four that are left", float(one.kit.ammo), 4, 4);
    verifies("at once", float(one.heard("knives.back")), 1, 1);
    one.in.fire = true;
    one.run(.16f);
    verifies("ready in 0.15 s", float(one.kit.shots.size()), 2, 2);
    Match none = dashes(true, 1.1f);
    none.run(.03f);
    verifies("with none left it is the weapon that comes back", float(none.kit.takesHands()), 0, 0);
    verifies("and the ultimate is over", float(none.kit.ultimate.active), 0, 0);
    for (const bool burst : {false, true}) {
        Match same = dashes(burst, 1.1f, true);
        same.run(.03f);
        verifies("the same with endless abilities", float(same.kit.ammo), burst ? -1.f : 4.f, burst ? -1.f : 4.f);
    }
    Match soon = dashes(false, .3f);
    soon.run(.03f);
    verifies("taken out for too short, they start over", float(soon.heard("knives.first")), 1, 1);
    Match late = dashes(false, .6f);
    late.run(.03f);
    verifies("and not after 0.55 s", float(late.heard("knives.back")), 1, 1);
}

// What the sounds are told: how strong they are and how much the player turns.
static void glideSounds() {
    Match m{{kFloor}};
    std::vector<AbilityEvent> all;
    const auto keep = [&] {
        for (AbilityEvent& e : m.kit.events) all.push_back(std::move(e));
        m.kit.events.clear();
    };
    const auto strength = [&](const std::string& name, int which = 0) {
        for (const AbilityEvent& e : all)
            if (e.name == name && which-- == 0) return e.strength;
        return -1.f;
    };
    keep();
    all.clear();
    m.press(AbilityQ);
    m.in.moves.jumpHeld = true;
    m.run(1.5f, keep);
    verifies("the first glide is loud", strength("glide.jump"), 1, 1);
    verifies("straight ahead", m.kit.turning, 0, .01f);
    m.run(.5f, [&] {
        m.in.moves.yaw += 90 * kStep / 57.3f;
        keep();
    });
    verifies("turning", m.kit.turning, .8f, 1);
    m.in.moves.jumpHeld = false;
    m.run(.1f, keep);
    m.in.moves.jumpHeld = true;
    m.run(.1f, keep);
    verifies("the second, 1.2 s later, too", strength("glide.jump", 1), 1, 1);
    m.in.moves.jumpHeld = false;
    m.run(.1f, keep);
    m.in.moves.jumpHeld = true;
    m.run(.1f, keep);
    verifies("and the third, right after it, is not", strength("glide.jump", 2), .2f, .35f);
    verifies("not on the ground yet", strength("glide.land"), -1, -1);
    m.run(4, keep);
    verifies("the landing is heard", strength("glide.land"), 1, 1);
    verifies("once", strength("glide.land", 1), -1, -1);
}

static void charges() {
    Match m{{kFloor}};
    m.press(AbilityQ);
    m.run(30);
    verifies("what is spent does not come back by itself", float(m.kit.slots[AbilityQ].charges), 0, 0);
    m.kit.endless = true;
    for (int k = 0; k < 3; k++) {
        m.press(AbilityQ);
        m.run(1);
        m.press(AbilityC);
        m.run(1);
        m.press(AbilityE);
        m.run(1.1f);
        m.press(AbilityE);
        m.run(1);
    }
    verifies("endless: three of each", float(m.kit.slots[AbilityQ].charges + m.kit.slots[AbilityC].charges + m.kit.slots[AbilityE].charges), 4, 4);
    const auto count = [&](const std::string& name) {
        int n = 0;
        for (const AbilityEvent& e : m.kit.events) n += e.name == name;
        return float(n);
    };
    verifies("all of them happened", count("updraft") + count("smoke.throw") + count("dash.forward"), 10, 10);
    m.kit.endless = false;
    m.press(AbilityQ);
    m.run(1);
    verifies("and off again, they are spent", float(m.kit.slots[AbilityQ].charges), 0, 0);
}

// One ability right after the other, as they are used to enter a site.
static void combos() {
    float alone = 0, both = 0;
    for (float* top : {&alone, &both}) {
        Match m{{kFloor}};
        m.press(AbilityE);
        m.run(1.1f);
        const float from = m.p.pos.x;
        const auto higher = [&] { *top = std::fmax(*top, m.p.pos.z); };
        m.press(AbilityQ);
        m.run(.15f, higher);
        if (top == &both) m.press(AbilityE);
        m.run(.5f, higher);
        if (top == &both) verifies("dash in the middle of the updraft (uu)", m.p.pos.x - from, 1000, 1300);
        m.run(1, higher);
    }
    verifies("and it goes up as much as without it", both / alone, .97f, 1.03f);

    // the other way around it comes out at once, at any moment of the dash, and the dash still ends where it would
    for (const float at : {.05f, .2f, .35f, .5f}) {
        Match d{{kFloor}};
        d.press(AbilityE);
        d.run(1.1f);
        const float from = d.p.pos.x;
        float top = 0;
        d.press(AbilityE);
        d.run(at);
        d.press(AbilityQ);
        d.step();
        verifies("updraft during the dash", float(d.heard("updraft")), 1, 1);
        verifies("without the weapon in between", float(d.heard("down")), 0, 0);
        d.run(.6f - at, [&] { top = std::fmax(top, d.p.pos.z); });
        verifies("the dash goes its whole way (uu)", d.p.pos.x - from, 1040, 1250);
        d.run(1, [&] { top = std::fmax(top, d.p.pos.z); });
        verifies("and the updraft its whole height (uu)", top, 470, 480);
    }

    // a smoke, a jump and a dash into it, with the dash asked while the smoke is still in the hand
    Match s{{kFloor}};
    s.press(AbilityC);
    s.run(.1f);
    s.press(AbilityE);
    s.run(.3f);
    verifies("the dash gets ready with the smoke in the hand", float(s.heard("dash.prime")), 1, 1);
    s.run(.85f);
    s.in.moves.jump = true;
    s.run(.1f);
    s.press(AbilityE);
    s.run(.45f);
    verifies("and goes from the jump", float(s.heard("dash.forward")) * s.p.pos.x, 1000, 1200);
}

// The camera steps the time that is left with the same rules: where it ends has to agree with the whole steps.
static void lookAhead() {
    Match m{{kFloor}};
    m.press(AbilityE);
    m.run(1.1f);
    m.press(AbilityE);
    m.run(.2f);
    Player half = m.p;
    for (int k = 0; k < 2; k++) {
        Command c = m.in.moves;
        m.kit.push(c, half, m.world, kStep / 2);
        stepMovement(half, c, m.a, m.world, kStep / 2);
    }
    m.step();
    verifies("two halves of a step are a step", std::fabs(half.pos.x - m.p.pos.x), 0, .5f);
}

// Equip Last Used Weapon, as the application asks for it: from the knives to the weapon and back to them.
static void lastUsed() {
    Match m{{kFloor}};
    HeldBefore h;
    const auto note = [&](int hand) { h.holds(m.kit.takesHands() ? HeldBefore::kUltimate : hand); };
    const auto putAway = [&] {
        m.in.leaves = true;
        m.step();
        m.in.leaves = false;
    };
    verifies("an ultimate that was not used is not taken out", float(h.wasUltimate(m.kit)), 0, 0);
    m.press(AbilityX);
    m.run(1.1f);
    note(0);
    verifies("with the knives out it goes to the weapon", float(h.wasUltimate(m.kit)), 0, 0);
    for (int n = 0; n < 2; n++) {
        putAway();
        note(0);
        verifies("from the weapon, back to the knives", float(h.wasUltimate(m.kit)), 1, 1);
        m.press(AbilityX);
        m.run(1.1f);
        note(0);
        verifies("and they are in the hands", float(m.kit.takesHands()), 1, 1);
    }
    putAway();
    note(1);
    verifies("also after asking for another weapon", float(h.wasUltimate(m.kit)), 1, 1);
    note(0);
    verifies("another weapon after them comes first", float(h.wasUltimate(m.kit)), 0, 0);
    verifies("and it is the one before", float(h.before), 1, 1);
    // thrown to the last one: it is over, and the next one is asked for with its own key
    m.press(AbilityX);
    m.run(1.1f);
    note(0);
    m.in.fire = true;
    while (m.kit.ammo > 0) m.step();
    m.in.fire = false;
    putAway();
    note(0);
    m.kit.refill();
    verifies("a spent one is not taken out again", float(h.wasUltimate(m.kit)), 0, 0);
}

using Trademark = MatchOf<Chamber>;

static void lookAt(Trademark& m, const Vec3& to) {
    const Vec3 d = to - (m.p.pos + Vec3{0, 0, m.p.eye});
    m.in.look = d * (1 / std::sqrt(dot(d, d)));
}

// Places the trap where one looks, and waits for the weapon.
static void placeTrap(Trademark& m, const Vec3& to) {
    lookAt(m, to);
    m.press(AbilityC);
    m.run(.9f);
    m.in.fire = true;
    m.step();
    m.in.fire = false;
}

static const Placed* trapOf(const Trademark& m) {
    for (const Placed& p : m.kit.placed)
        if (p.looks == "trap") return &p;
    return nullptr;
}

static float timeUntil(Trademark& m, const std::string& event, float most) {
    const float from = m.t;
    m.kit.events.clear();
    while (!m.heard(event) && m.t - from < most) m.step();
    return m.t - from;
}

static void trapPlacing() {
    Trademark m{{kFloor}};
    lookAt(m, {600, 0, 0});
    m.press(AbilityC);
    m.in.fire = true;
    m.run(.7f);
    verifies("the card takes the hands", float(m.kit.takesHands()), 1, 1);
    verifies("nothing placed before it is out", float(trapOf(m) != nullptr), 0, 0);
    m.run(.15f);
    const Placed* p = trapOf(m);
    verifies("then the trap is there", float(p != nullptr), 1, 1);
    if (!p) return;
    verifies("where one looks (uu)", p->pos.x, 599, 601);
    verifies("on the floor", p->pos.z, -.5f, .5f);
    verifies("the weapon cannot be asked for", float(m.kit.blocksWeapons()), 1, 1);
    m.in.fire = false;
    m.run(.6f);
    verifies("still busy before 0.7 s", float(m.kit.takesHands()), 1, 1);
    m.run(.15f);
    verifies("the weapon came back", float(m.kit.takesHands()), 0, 0);
    verifies("its zone shows, once", float(m.heard("trap.zone")), 1, 1);
    verifies("the card flew and got there", float(m.heard("trap.fly")) + float(m.heard("trap.lands")), 2, 2);
    verifies("no card left", float(m.kit.slots[AbilityC].charges), 0, 0);
    m.press(AbilityC);
    m.run(.3f);
    verifies("and no other can be taken", float(m.kit.takesHands()), 0, 0);
    // too far, into the sky, and behind a wall
    Trademark far{{kFloor}};
    placeTrap(far, {3000, 0, 0});
    verifies("too far: on the floor below the end of the reach (uu)", trapOf(far) ? trapOf(far)->pos.x : 0, 1100, 1200);
    Trademark sky{{kFloor}};
    placeTrap(sky, {100, 0, 3000});
    verifies("not in the sky", float(trapOf(sky) != nullptr), 0, 0);
    verifies("and the card stays in the hand", float(sky.kit.takesHands()), 1, 1);
    verifies("with the other color", float(!sky.kit.placed.empty() && sky.kit.placed.back().looks == "trap.cannot"), 1, 1);
    Trademark wall{{kFloor, {{500, -900, 0}, {600, 900, 400}}}};
    placeTrap(wall, {500, 0, 100});
    verifies("at the foot of a wall, 20 from it (uu)", trapOf(wall) ? trapOf(wall)->pos.x : 0, 479, 481);
    // what is higher than the eyes: not from the ground, and yes from high enough to see over it
    Trademark low{{kFloor, {{500, -900, 0}, {900, 900, 260}}}};
    placeTrap(low, {500, 0, 200});
    verifies("from the ground, not over what is higher", trapOf(low) ? trapOf(low)->pos.z : -1, -1, 1);
    Trademark jumps{{kFloor, {{500, -900, 0}, {900, 900, 260}}, {{-50, -50, 0}, {50, 50, 120}}}};
    jumps.p.pos = {0, 0, 121};
    jumps.run(.2f);
    placeTrap(jumps, {500, 0, 200});
    verifies("seeing its top, over it (uu)", trapOf(jumps) ? trapOf(jumps)->pos.z : -1, 259, 261);
    verifies("and not inside its edge (uu)", trapOf(jumps) ? trapOf(jumps)->pos.x : 0, 505, 551);
    Trademark foot{{kFloor, {{500, -900, 0}, {900, 900, 260}}, {{-50, -50, 0}, {50, 50, 120}}}};
    foot.p.pos = {0, 0, 121};
    foot.run(.2f);
    placeTrap(foot, {500, 0, 40});
    verifies("aiming at its foot, on the ground", trapOf(foot) ? trapOf(foot)->pos.z : -1, -1, 1);
    // put away
    Trademark away{{kFloor}};
    lookAt(away, {600, 0, 0});
    away.press(AbilityC);
    away.run(.5f);
    away.in.leaves = true;
    away.step();
    away.in.leaves = false;
    verifies("a weapon puts the card away", float(away.kit.takesHands()), 0, 0);
    verifies("and it is not spent", float(away.kit.slots[AbilityC].charges), 1, 1);
}

static void trapFires() {
    Trademark m{{kFloor}};
    placeTrap(m, {600, 0, 0});
    m.in.foes = {{3, {1400, 0, 0}}};
    verifies("it takes 2 s to arm, and 0.9 s to fire", timeUntil(m, "trap.fire", 9), 2.85f, 2.95f);
    verifies("its owner is told", float(m.heard("trap.detected")), 1, 1);
    m.run(.1f);
    verifies("it hits who it saw", m.kit.hits.size() == 1 ? float(m.kit.hits[0]) : -1, 3, 3);
    verifies("the trap is gone", float(trapOf(m) != nullptr), 0, 0);
    verifies("the field opens under them", m.kit.slows({1400, 0, 0}, m.world), .5f, .5f);
    m.run(.3f);
    verifies("600 to each side (uu)", m.kit.slows({1400, 595, 0}, m.world) + m.kit.slows({1400, 640, 0}, m.world), 1.5f, 1.5f);
    verifies("not on who is high above it", m.kit.slows({1400, 0, 200}, m.world), 1, 1);
    verifies("the field lasts (s)", timeUntil(m, "slow.closes", 9) + .4f, 5.9f, 6.1f);
    verifies("and slows nobody after", m.kit.slows({1400, 0, 0}, m.world), 1, 1);
    verifies("it does not come back", float(m.kit.slots[AbilityC].charges), 0, 0);
    // who it does not find
    const auto finds = [](const Vec3& feet, std::initializer_list<Box> boxes) {
        Trademark t{boxes};
        placeTrap(t, {600, 0, 0});
        t.in.foes = {{0, feet}};
        return timeUntil(t, "trap.fire", 5) < 4.9f ? 1.f : 0.f;
    };
    verifies("found at 9.9 m", finds({1590, 0, 0}, {kFloor}), 1, 1);
    verifies("not at 10.1 m", finds({1610, 0, 0}, {kFloor}), 0, 0);
    verifies("not behind a wall", finds({1200, 0, 0}, {kFloor, {{900, -900, 0}, {950, 900, 400}}}), 0, 0);
    // going behind something in time
    Trademark h{{kFloor, {{900, 200, 0}, {950, 900, 400}}}};
    placeTrap(h, {600, 0, 0});
    h.in.foes = {{0, {1200, 0, 0}}};
    timeUntil(h, "trap.charge", 5);
    h.run(.7f);
    h.in.foes[0].feet = {1200, 400, 0};
    h.run(.1f);
    verifies("it loses who hides before 0.9 s", float(h.heard("trap.cancel")), 1, 1);
    h.in.foes[0].feet = {1200, 0, 0};
    verifies("and starts from the beginning", timeUntil(h, "trap.fire", 5), .85f, .95f);
    // the nearest of two
    Trademark two{{kFloor}};
    placeTrap(two, {600, 0, 0});
    two.in.foes = {{7, {1500, 0, 0}}, {8, {600, 500, 0}}};
    timeUntil(two, "trap.fire", 5);
    two.run(.1f);
    verifies("it chooses the nearest", two.kit.hits.empty() ? -1 : float(two.kit.hits[0]), 8, 8);
}

static void trapEnds() {
    Trademark m{{kFloor}};
    placeTrap(m, {600, 0, 0});
    m.run(1);
    m.in.look = {0, 1, 0};
    m.in.use = true;
    m.step();
    verifies("not taken back without looking at it", float(trapOf(m) != nullptr), 1, 1);
    m.in.use = false;
    lookAt(m, {600, 0, 15});
    m.step();
    verifies("looking, the key shows", float(m.kit.usable), 1, 1);
    m.in.use = true;
    m.step();
    m.in.use = false;
    verifies("taken back", float(trapOf(m) != nullptr), 0, 0);
    m.run(.8f);
    verifies("the weapon is back 0.75 s later", float(m.kit.takesHands()), 0, 0);
    verifies("the card, not yet", float(m.kit.slots[AbilityC].charges), 0, 0);
    m.run(29.3f);
    verifies("after 30 s it is", float(m.kit.slots[AbilityC].charges), 1, 1);
    // shot by somebody
    Trademark s{{kFloor}};
    placeTrap(s, {600, 0, 0});
    const float n = std::sqrt(400 * 400 + 85 * 85.f);
    const Vec3 from{1000, 0, 100}, dir{-400 / n, 0, -85 / n};
    s.kit.struck(from, {0, 0, -1}, 9999, 50);
    verifies("a shot beside it does nothing", float(s.heard("trap.destroyed")), 0, 0);
    s.kit.struck(from, dir, 200, 50);
    verifies("nor one that stops before", float(s.heard("trap.destroyed")), 0, 0);
    s.kit.struck(from, dir, 9999, 12);
    verifies("it has 20 of life", float(s.heard("trap.destroyed")), 0, 0);
    s.kit.struck(from, dir, 9999, 12);
    verifies("and not more", float(s.heard("trap.destroyed")), 1, 1);
    s.run(40);
    verifies("destroyed, it does not come back", float(s.kit.slots[AbilityC].charges), 0, 0);
    s.kit.refill();
    verifies("until the next round", float(s.kit.slots[AbilityC].charges), 1, 1);
    // its owner dies
    Trademark d{{kFloor}};
    placeTrap(d, {600, 0, 0});
    d.run(2.5f);
    d.kit.drop();
    d.in.foes = {{0, {900, 0, 0}}};
    verifies("with its owner dead it does nothing", timeUntil(d, "trap.fire", 3), 2.9f, 3.1f);
    verifies("but it is still there", float(trapOf(d) != nullptr), 1, 1);
    // endless: one at a time
    Trademark e{{kFloor}};
    e.kit.endless = true;
    placeTrap(e, {600, 0, 0});
    e.run(1);
    placeTrap(e, {300, 300, 0});
    int traps = 0;
    for (const Placed& p : e.kit.placed) traps += p.looks == "trap";
    verifies("endless: the new one takes the place of the other", float(traps), 1, 1);
}

static const Placed* anchorOf(const Trademark& m) {
    for (const Placed& p : m.kit.placed)
        if (p.looks == "anchor") return &p;
    return nullptr;
}

static void placeAnchor(Trademark& m, const Vec3& to) {
    lookAt(m, to);
    m.press(AbilityE);
    m.run(.9f);
    m.in.fire = true;
    m.step();
    m.in.fire = false;
    m.run(.7f);
}

// Somebody else moves the player and shoots its bullets, as the app does.
static void moves(Trademark& m, float seconds) {
    m.run(seconds, [&] {
        if (const auto to = std::exchange(m.kit.moved, {})) m.p.pos = *to, m.p.vel = {};
    });
}

static void rendezvous() {
    Trademark m{{kFloor}};
    placeAnchor(m, {600, 0, 0});
    verifies("the anchor is where one looked (uu)", anchorOf(m) ? anchorOf(m)->pos.x : 0, 590, 610);
    verifies("the weapon is back", float(m.kit.takesHands()), 0, 0);
    verifies("its zone shows", float(m.heard("anchor.zone")), 1, 1);
    verifies("and that it can be used", float(m.heard("anchor.near")) + float(m.kit.slots[AbilityE].offers), 2, 2);
    m.press(AbilityE);
    m.in.moves.forward = 1;
    moves(m, .05f);
    verifies("nobody leaves at once (uu)", m.p.pos.x, -5, 5);
    moves(m, .1f);
    verifies("there in 0.1 s (uu)", m.p.pos.x, 590, 610);
    verifies("no weapon yet", float(m.kit.blocksWeapons()), 1, 1);
    moves(m, .9f);
    verifies("and does not walk (uu)", m.p.pos.x, 590, 610);
    moves(m, .3f);
    verifies("the weapon is back 1.2 s later", float(m.kit.takesHands()), 0, 0);
    verifies("at once", float(m.kit.draw(true) == AbilityKit::Draw::Instant), 1, 1);
    m.in.moves.forward = 0;
    verifies("the anchor stays", float(anchorOf(m) != nullptr), 1, 1);
    m.press(AbilityE);
    moves(m, .2f);
    verifies("not again before 30 s", float(m.kit.takesHands()), 0, 0);
    verifies("nor is it offered", float(m.heard("anchor.away")) + float(m.kit.slots[AbilityE].offers), 1, 1);
    moves(m, 29);
    verifies("ready after them", float(m.kit.slots[AbilityE].ready), 1, 1);
    // where it does not work
    m.p.pos = {600 + 1900, 0, 1};
    m.kit.events.clear();
    m.press(AbilityE);
    moves(m, .2f);
    verifies("too far", float(m.heard("anchor.far")) + float(m.kit.takesHands()), 1, 1);
    m.p.pos = {600 + 1700, 0, 300};
    m.press(AbilityE);
    moves(m, .05f);
    verifies("not in the air", float(m.heard("anchor.grounded")) + float(m.kit.takesHands()), 1, 1);
    // taken back
    m.p.pos = {600 + 1700, 0, 1};
    moves(m, .5f);
    lookAt(m, {600, 0, 112});
    m.in.use = true;
    m.step();
    m.in.use = false;
    verifies("taken back from far", float(anchorOf(m) != nullptr), 0, 0);
    verifies("and not ready", float(m.kit.slots[AbilityE].ready), 0, 0);
    moves(m, 31);
    verifies("until 30 s later", float(m.kit.slots[AbilityE].ready), 1, 1);
    // shot
    placeAnchor(m, m.p.pos + Vec3{-500, 0, 0});
    const Vec3 at = anchorOf(m) ? anchorOf(m)->pos + Vec3{0, 0, 112} : Vec3{};
    m.kit.struck(at + Vec3{0, 500, 0}, {0, -1, 0}, 9999, 49);
    verifies("it has 50 of life", float(m.heard("anchor.destroyed")), 0, 0);
    m.kit.struck(at + Vec3{0, 500, 0}, {0, -1, 0}, 9999, 2);
    verifies("and not more", float(m.heard("anchor.destroyed")), 1, 1);
    moves(m, 40);
    verifies("destroyed, it does not come back", float(m.kit.slots[AbilityE].ready), 0, 0);
    // high places, and where nobody fits
    Trademark high{{kFloor, {{400, -300, 0}, {900, 300, 500}}}};
    high.p.pos = {415, 0, 501};
    high.run(.2f);
    high.in.look = {-1, 0, 0};
    high.press(AbilityE);
    high.run(.9f);
    high.in.fire = true;
    high.step();
    verifies("it falls to the floor below (uu)", anchorOf(high) ? anchorOf(high)->pos.z : -1, 0, 1);
    Trademark low{{kFloor, {{300, -300, 120}, {900, 300, 400}}}};
    placeAnchor(low, {600, 0, 0});
    verifies("not where one does not fit", float(anchorOf(low) != nullptr), 0, 0);
}

static void shoots(Trademark& m, float every) {
    m.kit.loaded--;
    m.run(every);
}

static void headhunter() {
    Trademark m{{kFloor}};
    m.press(AbilityQ);
    m.step();
    verifies("the pistol is in the hands", float(m.kit.gun == "Headhunter"), 1, 1);
    verifies("with 8 bullets", float(m.kit.loaded), 8, 8);
    verifies("the hands are not of an ability", float(m.kit.takesHands()), 0, 0);
    for (int k = 0; k < 3; k++) shoots(m, .25f);
    verifies("the bullets are its charges", float(m.kit.slots[AbilityQ].charges), 5, 5);
    m.in.leaves = true;
    m.step();
    m.in.leaves = false;
    verifies("put away", float(m.kit.gun.empty()), 1, 1);
    m.press(AbilityQ);
    m.step();
    verifies("and back with what was left", float(m.kit.loaded), 5, 5);
    // an ability takes it from the hands and gives it back
    placeTrap(m, {600, 0, 0});
    m.run(1);
    verifies("the trap gives it back", float(m.kit.gun == "Headhunter"), 1, 1);
    lookAt(m, {600, 0, 15});
    m.in.use = true;
    m.step();
    m.in.use = false;
    verifies("taking the trap back puts it away", float(m.kit.gun.empty()), 1, 1);
    m.run(.8f);
    verifies("and gives it back", float(m.kit.gun == "Headhunter"), 1, 1);
    for (int k = 0; k < 5; k++) shoots(m, .2f);
    verifies("after the last bullet it still stays a moment", float(m.kit.gun == "Headhunter"), 1, 1);
    m.run(.1f);
    verifies("and goes away", float(m.kit.gun.empty()), 1, 1);
    m.press(AbilityQ);
    m.step();
    verifies("with no bullets, nothing", float(m.kit.gun.empty()), 1, 1);
    m.kit.refill();
    m.kit.armed = false;
    m.press(AbilityQ);
    m.step();
    verifies("nor while its file is being read", float(m.kit.gun.empty()), 1, 1);
}

static void tourDeForce() {
    Trademark m{{kFloor}};
    m.press(AbilityX);
    m.step();
    verifies("the sniper is in the hands", float(m.kit.gun == "Tour De Force"), 1, 1);
    verifies("its points are spent", float(m.kit.ultimate.now), 0, 0);
    m.in.leaves = true;
    m.run(2.2f);
    verifies("it cannot be put away while it comes", float(m.kit.gun.empty()), 0, 0);
    m.run(.2f);
    m.in.leaves = false;
    verifies("then it can", float(m.kit.gun.empty()), 1, 1);
    m.press(AbilityX);
    m.step();
    verifies("and it comes back faster", float(m.kit.draw(false) == AbilityKit::Draw::Quick && !m.kit.blocksWeapons()), 1, 1);
    // who it kills leaves a field
    m.kit.felled({1000, 0, 0});
    m.step();
    verifies("a field under who it kills", float(m.kit.grounds.size()), 1, 1);
    verifies("of 13 pieces", m.kit.grounds.empty() ? 0 : float(m.kit.grounds[0].pieces.size()), 13, 13);
    m.run(.5f);
    verifies("slow inside", m.kit.slows({1100, 0, 0}, m.world), .49f, .51f);
    verifies("not outside", m.kit.slows({1700, 0, 0}, m.world), 1, 1);
    m.run(5.6f);
    verifies("6 s", float(m.kit.grounds.size()), 0, 0);
    for (int k = 0; k < 5; k++) shoots(m, 1);
    verifies("the fifth is the last", float(m.kit.loaded), 0, 0);
    m.run(.2f);
    verifies("and it goes away", float(m.kit.gun.empty()), 1, 1);
    m.press(AbilityX);
    m.step();
    verifies("for good", float(m.kit.gun.empty()), 1, 1);
    m.kit.felled({1000, 0, 0});
    m.step();
    verifies("another weapon leaves no field", float(m.kit.grounds.size()), 0, 0);
    for (int k = 0; k < 8; k++) m.kit.killed(false);
    m.step();
    verifies("8 kills bring it back", float(m.heard("ultimate.ready")) + float(m.kit.slots[AbilityX].ready), 2, 2);
    // dead with it
    m.press(AbilityX);
    m.run(1);
    m.kit.drop();
    verifies("who dies loses it", float(m.kit.slots[AbilityX].charges), 0, 0);
}

static void fieldOnTheGround() {
    // at the edge of a platform and beside a wall
    Trademark m{{{{-9000, -9000, -50}, {1200, 9000, 0}}, {{1200, -9000, -900}, {9000, 9000, -850}}, {{600, 300, 0}, {1400, 340, 500}}}};
    m.press(AbilityX);
    m.step();
    m.kit.felled({1000, 0, 0});
    m.step();
    if (m.kit.grounds.empty()) return verifies("there is a field", 0, 1, 1);
    bool over = false, beyond = false;
    for (const GroundPiece& q : m.kit.grounds[0].pieces)
        for (size_t k = 0; k < q.points.size(); k++)
            if (q.there[k]) over |= q.points[k].x > 1201, beyond |= q.points[k].y > 341;
    verifies("nothing painted in the air", float(over), 0, 0);
    verifies("nor behind the wall", float(beyond), 0, 0);
}

int main() {
    rendezvous();
    headhunter();
    tourDeForce();
    fieldOnTheGround();
    trapPlacing();
    trapFires();
    trapEnds();
    updraft();
    dash();
    smoke();
    bladeStorm();
    lastUsed();
    glideSounds();
    charges();
    combos();
    lookAhead();
    std::printf("%d failures\n", failures);
    return failures != 0;
}
