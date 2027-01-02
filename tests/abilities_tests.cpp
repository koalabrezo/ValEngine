#include "game/abilities/ability_beam.h"
#include "game/abilities/concussion.h"
#include "game/abilities/jett.h"
#include "game/abilities/neon.h"
#include "game/abilities/wall_mesh.h"
#include <cmath>
#include <cstdio>
#include <functional>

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
    float weapon = -1;  // how heavy the weapon is, as the application tells the movement; -1: always as in the settings

    explicit MatchOf(std::initializer_list<Box> boxes) {
        for (const Box& b : boxes) world.add(b);
        world.prepare();
        p.pos.z = 1;
        run(.5f);
    }

    void step() {
        Command c = in.moves;
        if (weapon >= 0) a.weaponFactor = kit.takesHands() ? kit.weaponFactor() : weapon;
        kit.push(c, p, world, kStep);
        stepMovement(p, c, a, world);
        in.eye = p.pos + Vec3{0, 0, p.eye};
        world.veils.clear();
        kit.step(in, p, world, kStep);
        for (const SmokeCloud& s : kit.clouds) world.veils.push_back({s.center, s.radius()});
        world.screens = kit.screens;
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

// Neon. The times, speeds and rates are the game's; where a distance comes out of the movement, the test keeps what the rules give.
// with a weapon as light as the knife, and nothing in the hands with the abilities, as the application does
struct NeonMatch : MatchOf<Neon> {
    explicit NeonMatch(std::initializer_list<Box> boxes) : MatchOf<Neon>(boxes) { weapon = 1; }
};

static bool isSprinting(const NeonMatch& m) { return m.kit.sprinting(); }

static void highGear() {
    NeonMatch m{{kFloor}};
    verifies("Neon starts with a full tank", m.kit.fuel, 1, 1);
    m.press(AbilityE);
    m.step();
    verifies("High Gear starts on the press", float(isSprinting(m)), 1, 1);
    verifies("and empties the hands", float(m.kit.takesHands()), 1, 1);
    verifies("without keeping the weapon keys", float(m.kit.blocksWeapons()), 0, 0);
    m.in.moves.forward = 1;
    m.run(2);
    verifies("running with it, 675 x 1.35 (uu/s)", horizontalSpeed(m.p), 910, 912);
    m.in.moves.walk = true;
    m.run(1);
    verifies("walking it does nothing (uu/s)", horizontalSpeed(m.p), 404, 406);
    m.in.moves.walk = false;
    m.run(1);
    verifies("4 s of it spend a quarter of the fuel", m.kit.fuel, .745f, .755f);
    m.press(AbilityE);
    m.step();
    verifies("E again stops it", float(isSprinting(m)) + float(m.kit.takesHands()), 0, 0);
    verifies("and the weapon comes back fast", float(m.kit.draw(false) == WeaponDraw::Quick), 1, 1);
    m.run(1);
    verifies("the speed of the weapon again (uu/s)", horizontalSpeed(m.p), 674, 676);
    m.run(5);
    verifies("the fuel comes back at 1/60 per second", m.kit.fuel, .845f, .855f);
    // the fire button and another weapon stop it too
    m.press(AbilityE);
    m.run(.1f);
    m.in.fire = true;
    m.step();
    m.in.fire = false;
    verifies("fire stops it", float(isSprinting(m)), 0, 0);
    m.press(AbilityE);
    m.run(.1f);
    m.in.leaves = true;
    m.step();
    m.in.leaves = false;
    verifies("another weapon stops it", float(isSprinting(m)), 0, 0);
    verifies("and comes out as it always does", float(m.kit.draw(false) == WeaponDraw::Normal), 1, 1);
    // to the end of the fuel
    NeonMatch e{{kFloor}};
    e.press(AbilityE);
    e.run(15.9f);
    verifies("16 s from full to empty", float(isSprinting(e)), 1, 1);
    e.run(.2f);
    verifies("and then it stops", float(isSprinting(e)) + float(e.kit.takesHands()), 0, 0);
    verifies("saying so", float(e.heard("fuel.empty")), 1, 1);
    e.run(1);
    e.press(AbilityE);
    e.step();
    verifies("it does not start with less than 0.02", float(isSprinting(e)), 0, 0);
    e.run(.3f);
    e.press(AbilityE);
    e.step();
    verifies("and does after 1.2 s", float(isSprinting(e)), 1, 1);
    // endless abilities keep the tank full
    NeonMatch f{{kFloor}};
    f.kit.endless = true;
    f.press(AbilityE);
    f.run(20);
    verifies("endless: the fuel does not go down", f.kit.fuel, 1, 1);
}

// Sprints ahead for a second and asks for the slide; returns how far it went in the 0.6 s of the slide.
static float slideFrom(float forward, float side, Vec3* end = nullptr, NeonMatch* out = nullptr) {
    NeonMatch m{{kFloor}};
    m.press(AbilityE);
    m.in.moves.forward = 1;
    m.run(1);
    m.in.moves.forward = forward;
    m.in.moves.side = side;
    const Vec3 from = m.p.pos;
    m.in.burst = true;
    m.step();
    m.in.burst = false;
    m.run(Neon::kSlideLasts - kStep);
    const Vec3 d = m.p.pos - from;
    if (end) *end = d;
    if (out) *out = m;
    return std::hypot(d.x, d.y);
}

static void slide() {
    NeonMatch m{{kFloor}};
    Vec3 d;
    const float ahead = slideFrom(1, 0, nullptr, &m);
    verifies("slide in 0.6 s, as the rules give it (uu)", ahead, 600, 720);
    verifies("it crouches", m.p.height, 155, 157);
    verifies("the one charge is spent", float(m.kit.slots[AbilityE].charges), 0, 0);
    verifies("and it is no longer sprinting", float(isSprinting(m)), 0, 0);
    verifies("the weapon keys wait", float(m.kit.blocksWeapons()), 1, 1);
    m.run(.19f);
    verifies("until 0.2 s after it", float(m.kit.takesHands()), 1, 1);
    m.run(.02f);
    verifies("then the weapon is back", float(m.kit.takesHands()), 0, 0);
    verifies("at once (Instant)", float(m.kit.draw(true) == WeaponDraw::Instant), 1, 1);
    verifies("slide to the right (uu)", slideFrom(0, 1, &d), 450, 720);
    verifies("and to the right", d.y, 450, 720);
    verifies("without keys, ahead (uu)", slideFrom(0, 0, &d), 600, 720);
    // what it needs
    const auto slides = [](float sprintFor, float forward, bool sprint) {
        NeonMatch n{{kFloor}};
        if (sprint) n.press(AbilityE);
        n.in.moves.forward = forward;
        n.run(sprintFor);
        n.in.burst = true;
        n.step();
        n.in.burst = false;
        return n.kit.sliding();
    };
    verifies("not in the 0.6 s after the press", float(slides(.5f, 1, true)), 0, 0);
    verifies("not without High Gear", float(slides(1, 1, false)), 0, 0);
    verifies("not standing still", float(slides(1, 0, true)), 0, 0);
    verifies("not going back", float(slides(1, -1, true)), 0, 0);
    verifies("but going ahead", float(slides(1, 1, true)), 1, 1);
    // asked in the air, it waits 0.1 s for the ground
    for (const float early : {.05f, .3f}) {
        NeonMatch a{{kFloor}};
        a.press(AbilityE);
        a.in.moves.forward = 1;
        a.run(1);
        a.in.moves.jump = true;
        a.step();
        float air = 0;
        NeonMatch probe = a;
        while (!probe.p.onGround && air < 2) {
            probe.step();
            air += kStep;
        }
        a.run(air - early);
        a.in.burst = true;
        a.step();
        a.in.burst = false;
        a.run(early + .02f);
        verifies(early < .1f ? "asked in the air just before landing, it slides" : "asked too soon in the air, it does not",
            float(a.kit.sliding()), early < .1f ? 1.f : 0.f, early < .1f ? 1.f : 0.f);
    }
    // one per round
    NeonMatch o{{kFloor}};
    o.press(AbilityE);
    o.in.moves.forward = 1;
    o.run(1);
    o.in.burst = true;
    o.step();
    o.in.burst = false;
    o.run(1.5f);
    o.press(AbilityE);
    o.run(1);
    o.in.burst = true;
    o.step();
    o.in.burst = false;
    verifies("no second slide in a round", float(o.kit.sliding()), 0, 0);
    o.kit.refill();
    verifies("the next round brings it back", float(o.kit.slots[AbilityE].charges), 1, 1);
    // two halves of a step are a step, while it slides
    NeonMatch h{{kFloor}};
    h.press(AbilityE);
    h.in.moves.forward = 1;
    h.run(1);
    h.in.burst = true;
    h.step();
    h.in.burst = false;
    h.run(.2f);
    Player half = h.p;
    for (int k = 0; k < 2; k++) {
        Command c = h.in.moves;
        h.kit.push(c, half, h.world, kStep / 2);
        stepMovement(half, c, h.a, h.world, kStep / 2);
    }
    h.step();
    verifies("the slide in two halves of a step", std::fabs(half.pos.x - h.p.pos.x), 0, .5f);
}

static void fastLane() {
    NeonMatch m{{kFloor}};
    m.press(AbilityC);
    m.step();
    verifies("Fast Lane leaves at once", float(m.heard("lane.throw")), 1, 1);
    verifies("and keeps the hands", float(m.kit.blocksWeapons()), 1, 1);
    m.run(.3f);
    verifies("nothing hides before it is up", float(m.kit.screens.size()), 0, 0);
    m.run(.68f);
    verifies("the hands for 1 s", float(m.kit.takesHands()), 1, 1);
    m.run(.03f);
    verifies("then the weapon, fast", float(m.kit.takesHands()) + float(m.kit.draw(true) != WeaponDraw::Quick), 0, 0);
    m.run(.2f);
    float most = 0, left = 0, right = 0;
    for (const World::Screen& s : m.kit.screens) {
        most = std::fmax(most, std::fmax(s.a.x, s.b.x));
        left = std::fmax(left, s.a.y);
        right = std::fmin(right, s.a.y);
    }
    verifies("up along its whole length (uu)", most, 4499, 4501);
    verifies("one wall 175 to the left", left, 174, 176);
    verifies("and one 175 to the right", right, -176, -174);
    verifies("up 1.2 s after the throw", float(!m.kit.screens.empty()), 1, 1);
    if (m.kit.screens.empty()) return;
    verifies("on the floor", m.kit.screens[0].a.z, -.01f, .01f);
    verifies("675 high", m.kit.screens[0].height, 675, 675);
    verifies("the bots do not see through it", float(m.world.sees({1000, -600, 100}, {1000, 0, 100})), 0, 0);
    verifies("nor over it below 675", float(m.world.sees({1000, -600, 600}, {1000, 0, 600})), 0, 0);
    verifies("but over it", float(m.world.sees({1000, -600, 700}, {1000, 0, 700})), 1, 1);
    verifies("and along the lane inside", float(m.world.sees({100, 0, 100}, {3000, 0, 100})), 1, 1);
    verifies("bullets go through", float(m.world.raycast({1000, -600, 100}, {1000, 0, 100}).found), 0, 0);
    verifies("it hurts who stands by it, 30 a second", m.kit.harm({1000, 150, 0}), 29.9f, 30.1f);
    verifies("and not who is in the middle", m.kit.harm({1000, 0, 0}), 0, 0);
    m.press(AbilityC);
    m.run(.1f);
    verifies("one charge", float(m.kit.takesHands()), 0, 0);
    m.run(3.2f);
    verifies("still up 4.4 s after the throw", float(!m.kit.screens.empty()), 1, 1);
    m.run(.2f);
    verifies("the damage goes on while it fades", m.kit.harm({1000, 150, 0}), 29.9f, 30.1f);
    m.run(.4f);
    verifies("the sight is back 0.55 s after it ends", float(m.kit.screens.size()), 0, 0);
    verifies("and the damage stops when the floor mark is half gone (0.6 s)", m.kit.harm({1000, 150, 0}), 0, 0);
    // a wall ahead stops it, and it stops a little before
    NeonMatch w{{kFloor, {{2000, -3000, 0}, {2100, 3000, 900}}}};
    w.press(AbilityC);
    w.run(1.5f);
    most = 0;
    for (const World::Screen& s : w.kit.screens) most = std::fmax(most, std::fmax(s.a.x, s.b.x));
    verifies("a wall ahead ends it 125 before (uu)", most, 1870, 1880);
    // the damage begins 0.25 s after it is up
    NeonMatch b{{kFloor}};
    b.press(AbilityC);
    b.run(.6f);
    verifies("no damage 0.6 s after the throw", b.kit.harm({1000, 150, 0}), 0, 0);
    b.run(.1f);
    verifies("and after 0.65 s", b.kit.harm({1000, 150, 0}), 29.9f, 30.1f);
}

// What is seen of Fast Lane: the dart ahead of it, the floor marks as it is laid, and when they go.
static void fastLaneSeen() {
    const auto pairs = Neon::laneDecals(8);
    verifies("floor marks join every other point, from the second", float(pairs.size()), 3, 3);
    verifies("the first from point 1 to 3", float(pairs.empty() ? -1 : pairs[0].first * 10 + pairs[0].second), 13, 13);
    verifies("the last from point 5 to 7", float(pairs.empty() ? -1 : pairs.back().first * 10 + pairs.back().second), 57, 57);
    verifies("none with fewer than four points", float(Neon::laneDecals(3).size()), 0, 0);
    NeonMatch m{{kFloor}};
    std::vector<AbilityEvent> seen;
    const auto keep = [&] { seen.insert(seen.end(), m.kit.events.begin(), m.kit.events.end()); m.kit.events.clear(); };
    m.press(AbilityC);
    m.step();
    keep();
    verifies("the dart leaves with the throw", float(m.kit.thrown.size()), 1, 1);
    if (m.kit.thrown.empty()) return;
    verifies("at 6000 uu/s", std::sqrt(dot(m.kit.thrown[0].vel, m.kit.thrown[0].vel)), 5999, 6001);
    const float eye = m.kit.thrown[0].pos.z + 100;  // it leaves 100 below the eye
    m.run(.5f, keep);
    verifies("in first person it comes up 100 to the line in 0.5 s", m.kit.thrown.empty() ? -1 : eye - m.kit.thrown[0].pos.z, -.5f, .5f);
    m.run(.24f, keep);
    verifies("flying until 4500 (0.75 s)", float(m.kit.thrown.size()), 1, 1);
    m.run(.02f, keep);
    verifies("and then no more", float(m.kit.thrown.size()), 0, 0);
    int decals = 0, impacts = 0, lands = 0;
    float turned = 0;
    for (const AbilityEvent& e : seen) {
        decals += e.name == "lane.decal";
        impacts += e.name == "lane.impact";
        lands += e.name == "lane.land";
        if (e.name == "lane.decal") turned = std::fmax(turned, std::fabs(e.way.y) + std::fabs(e.way.z));
    }
    // 4500 / 125 + 1 = 37 points on each side: 17 marks each
    verifies("the floor marks of both sides (laid at 15000 uu/s, all in 0.3 s)", float(decals), 34, 34);
    verifies("each one turned along the line", turned, 0, 0);
    verifies("no hit in the open", float(impacts), 0, 0);
    verifies("and the dart ends once", float(lands), 1, 1);
    for (const AbilityEvent& e : seen)
        if (e.name == "lane.decal") {
            verifies("the first mark between the points at 125 and 375 (uu)", e.at.x, 249, 251);
            verifies("on the floor, at a side", e.at.z + std::fabs(std::fabs(e.at.y) - 175), -.01f, .01f);
            break;
        }
    seen.clear();
    m.run(3.7f, keep);  // 4.47 s from the throw: the walls ended at 4.4
    bool off = false, gone = false;
    for (const AbilityEvent& e : seen) off |= e.name == "lane.decals.off";
    verifies("the marks stop 0.05 s after the walls end", float(off), 1, 1);
    seen.clear();
    m.run(2.5f, keep);
    for (const AbilityEvent& e : seen) gone |= e.name == "lane.gone";
    verifies("and go 2.5 s after the walls end", float(gone), 1, 1);
    // a wall ahead: the dart hits it, facing out of it
    NeonMatch w{{kFloor, {{2000, -3000, 0}, {2100, 3000, 900}}}};
    seen.clear();
    const auto keepW = [&] { seen.insert(seen.end(), w.kit.events.begin(), w.kit.events.end()); w.kit.events.clear(); };
    w.press(AbilityC);
    w.run(1, keepW);
    const AbilityEvent* hit = nullptr;
    for (const AbilityEvent& e : seen)
        if (e.name == "lane.impact") hit = &e;
    verifies("the dart hits the wall ahead", float(hit != nullptr), 1, 1);
    if (!hit) return;
    verifies("where it is (uu)", hit->at.x, 1999, 2001);
    verifies("facing out of it", hit->way.x, -1.01f, -.99f);
}

// The wall made while playing for the materials of the game: what each vertex gives them, and where the borders go.
static void wallMesh() {
    const WallShape shape{675, 325, 75, 2};  // WallMesh_Left of GameObject_Sprinter_4_Tunnel
    const WallMesh m = buildWall({{0, 0, 0}, {125, 0, 0}, {250, 0, 10}}, shape);
    // columns at 0, 62.5, 75, 125, 175, 187.5 and 250; rows on the floor, at 675 - 325 and at the top
    verifies("a column at each piece and at each border (vertices)", float(m.v.size()), 21, 21);
    verifies("its length along the floor (uu)", m.length, 249.9f, 250.1f);
    verifies("the inside: 75 from each end, up to 350 (triangles)", float(m.inner.size() / 3), 4, 4);
    verifies("the border: the rest (triangles)", float(m.rim.size() / 3), 20, 20);
    if (m.v.size() != 21) return;
    const WallVertex& top = m.v[5 * 3 + 2];  // the column at 187.5, at the top
    verifies("uv1.x: distance along, for the opening (uu)", top.uv[1][0], 187.4f, 187.6f);
    verifies("uv1.y: height over the floor, for the rise (uu)", top.uv[1][1], 675, 675);
    verifies("uv2.x: distance to the nearer end, for the fade (uu)", top.uv[2][0], 62.4f, 62.6f);
    verifies("uv0.y: 0 at the top", top.uv[0][1], 0, 0);
    verifies("uv0.y: 1 on the floor", m.v[5 * 3].uv[0][1], 1, 1);
    verifies("uv0.x: the points of the line it is between", top.uv[0][0], 1.499f, 1.501f);
    verifies("the floor it stands on, between two points (uu)", m.v[5 * 3].pos.z, 4.99f, 5.01f);
    verifies("and its top as high over it (uu)", top.pos.z, 679.99f, 680.01f);
    verifies("its normal across the line, level", std::fabs(top.normal.y) + std::fabs(top.normal.x) * 10 + std::fabs(top.normal.z) * 10, .99f, 1.01f);
    verifies("its tangent along it", top.tangent.x, .99f, 1.01f);
    for (const uint32_t i : m.inner)
        if (m.v[i].pos.z > 355 || m.v[i].uv[2][0] < 74.9f) {
            verifies("nothing of the inside in a border", 1, 0, 0);
            break;
        }
    // turning: each piece faces its own way, and a foot the two that meet there
    const WallMesh turn = buildWall({{0, 0, 0}, {100, 0, 0}, {100, 100, 0}}, {675, 325, 75, 1});
    float middle = 0;
    for (const WallVertex& v : turn.v)
        if (std::fabs(v.uv[1][0] - 100) < .01f) middle = v.tangent.x;
    verifies("at the corner, halfway between its two pieces", middle, .70f, .72f);
    verifies("nothing from a single point", float(buildWall({{0, 0, 0}}, shape).v.size()), 0, 0);
    verifies("nor from a line without length", float(buildWall({{5, 5, 0}, {5, 5, 20}}, shape).v.size()), 0, 0);
    verifies("a line shorter than both ends is all border", float(buildWall({{0, 0, 0}, {100, 0, 0}}, shape).inner.size()), 0, 0);
}

// What the rules tell the walls of Fast Lane to show, and when: up at 0.4 s, the warning 1 s before the end, then the dissolve.
static void fastLaneWalls() {
    verifies("DissolveEnd starts whole", Neon::laneDissolve(0), 1, 1);
    verifies("half a second in (CurveFloat_0 at 1 / 2)", Neon::laneDissolve(.5f), .64f, .66f);
    verifies("and is gone in DissolveTime 2 s", Neon::laneDissolve(2), 0, 0);
    verifies("the warning starts at 0.1", Neon::laneTell(0), .1f, .1f);
    verifies("and ends at -0.4 in 1 s", Neon::laneTell(1), -.4f, -.4f);
    NeonMatch m{{kFloor}};
    m.press(AbilityC);
    m.run(.38f);
    verifies("no wall is seen before 0.4 s", float(m.kit.walls.size()), 0, 0);
    m.run(.05f);
    verifies("then both, one at each side", float(m.kit.walls.size()), 2, 2);
    if (m.kit.walls.size() != 2) return;
    const AbilityWall& a = m.kit.walls[0];
    verifies("named as in the file", float(a.look == "lane"), 1, 1);
    verifies("over the whole line: a point every 125 up to 4500", float(a.feet.size()), 37, 37);
    verifies("on the floor", a.feet.empty() ? -1 : a.feet.back().z, -.01f, .01f);
    verifies("at the side of the line (uu)", a.feet.empty() ? -1 : std::fabs(a.feet[0].y), 174.9f, 175.1f);
    verifies("the two sides apart", float(m.kit.walls[0].part != m.kit.walls[1].part && m.kit.walls[0].id == m.kit.walls[1].id), 1, 1);
    verifies("facing along the line", a.way.x, .99f, 1.01f);
    verifies("opening since it was up (s)", a.since, .01f, .04f);
    verifies("whole, not warning", float(a.tells) + float(a.ending) + (1 - a.dissolve), 0, 0);
    m.run(3);
    verifies("the warning 3 s after it is up", float(!m.kit.walls.empty() && m.kit.walls[0].tells), 1, 1);
    verifies("its value, as EndTelegraphTimeline has it", m.kit.walls.empty() ? 9 : m.kit.walls[0].tell - Neon::laneTell(m.kit.walls[0].since - 3), -1e-4f, 1e-4f);
    verifies("and not yet going", float(!m.kit.walls.empty() && m.kit.walls[0].ending), 0, 0);
    m.run(1);
    verifies("going away at 4.4 s", float(!m.kit.walls.empty() && m.kit.walls[0].ending), 1, 1);
    verifies("dissolving as DeactivateTimeline has it", m.kit.walls.empty() ? 9 : m.kit.walls[0].dissolve - Neon::laneDissolve(m.kit.walls[0].since - 4), -1e-4f, 1e-4f);
    m.run(2.4f);
    verifies("still there until the actor goes, 2.5 s after the end", float(m.kit.walls.size()), 2, 2);
    m.run(.1f);
    verifies("then gone", float(m.kit.walls.size()), 0, 0);
    NeonMatch r{{kFloor}};
    r.press(AbilityC);
    r.run(1);
    r.kit.refill();
    verifies("a new round takes them away", float(r.kit.walls.size()), 0, 0);
    Match j{{kFloor}};
    j.press(AbilityC);
    j.run(1);
    verifies("Jett has none", float(j.kit.walls.size()), 0, 0);
}

static void relayBolt() {
    // in the open it flies too far to hit a second time: a wall ahead
    NeonMatch m{{kFloor, {{1500, -3000, 0}, {1600, 3000, 3000}}}};
    m.in.look = {std::cos(.7854f), 0, -std::sin(.7854f)};
    m.press(AbilityQ);
    m.step();
    verifies("Relay Bolt leaves at once", float(m.kit.thrown.size()), 1, 1);
    verifies("at 4125 uu/s aiming down", std::sqrt(dot(m.kit.thrown[0].vel, m.kit.thrown[0].vel)), 4110, 4130);
    m.run(.68f);
    verifies("the hands for 0.7 s", float(m.kit.takesHands()), 1, 1);
    m.run(.03f);
    verifies("then the weapon", float(m.kit.takesHands()), 0, 0);
    int hits = 0;
    for (const AbilityEvent& e : m.kit.events) hits += e.name == "bolt.hit";
    verifies("it bounces once and hits twice", float(hits), 2, 2);
    NeonMatch up{{kFloor}};
    up.in.look = {std::cos(.7854f), 0, std::sin(.7854f)};
    up.press(AbilityQ);
    up.step();
    verifies("aiming 45 up it is slower (uu/s)", std::sqrt(dot(up.kit.thrown[0].vel, up.kit.thrown[0].vel)), 4125 * (1 - .5f * 45 / 89.5f) - 10,
        4125 * (1 - .5f * 45 / 89.5f) + 10);
    // at the feet: the player is in it
    NeonMatch f{{kFloor, {{-3000, -3000, 600}, {3000, 3000, 700}}}};
    f.in.look = {0, 0, -1};
    f.press(AbilityQ);
    f.run(.9f);
    verifies("nothing for the first second", float(f.heard("concussed")), 0, 0);
    int blasts = 0;
    f.run(1.2f, [&] { blasts += int(f.kit.blasts.size()); f.kit.blasts.clear(); });
    verifies("two blasts, one at each hit", float(blasts), 2, 2);
    verifies("the one who threw it is concussed", f.kit.concussed(), .5f, 2.5f);
    // from a wall, to the floor below it
    NeonMatch w{{kFloor, {{800, -3000, 0}, {900, 3000, 900}}}};
    w.in.look = {1, 0, 0};
    w.press(AbilityQ);
    Vec3 first{};
    bool found = false;
    w.run(1, [&] {
        for (const AbilityEvent& e : w.kit.events)
            if (e.name == "bolt.sphere" && !found) first = e.at, found = true;
    });
    verifies("a bolt on a wall goes down to the floor", first.z, -.01f, .01f);
    verifies("100 off the wall", first.x, 699, 701);
    std::vector<AbilityBlast> all;
    w.run(1.2f, [&] { for (const AbilityBlast& b : w.kit.blasts) all.push_back(b); w.kit.blasts.clear(); });
    verifies("each blast concusses for 2.5 s", all.empty() ? 0 : all[0].dazes, 2.5f, 2.5f);
    verifies("within 500", all.empty() ? 0 : all[0].radius, 500, 500);
    verifies("and the player 700 away is out of it", w.kit.concussed(), 0, 0);
    w.press(AbilityQ);
    w.run(.1f);
    verifies("one charge", float(w.kit.takesHands()), 0, 0);
}

// Being concussed (Comp_Actor_Concussable, Buff_Global_Concuss, FXC_Global_ConcussedWavy_Prototype) and Neon's own, by Relay Bolt.
static void concussed() {
    Concussion c;
    verifies("without a request it is not on, level 1", c.level() + float(c.on()), 1, 1);
    c.add(0);
    verifies("a request of 0 s is none", float(c.on()), 0, 0);
    c.add(2.5f);
    verifies("a request starts at level 0", c.level(), 0, 0);
    c.step(1.25f);
    verifies("halfway through it, 0.5", c.level(), .499f, .501f);
    c.add(2.5f);
    verifies("a second one counts, being less through", c.level(), 0, 0);
    c.step(2.4f);
    verifies("the first has gone, the second is at 0.96", c.level(), .959f, .961f);
    verifies("the shake's clock runs from the first", c.sinceStart(), 3.649f, 3.651f);
    verifies("0.1 s left", c.left(), .099f, .101f);
    c.step(.2f);
    verifies("then it is over", float(c.on()) + c.left(), 0, 0);
    // the curves, at their keys and between them
    verifies("the distortion whole up to 0.8", concussion::fullscreen(.5f), 1, 1);
    verifies("and gone at 0.95", concussion::fullscreen(.95f), 0, 0);
    verifies("in between", concussion::fullscreen(.875f), .01f, .99f);
    verifies("the border whole up to 0.9", concussion::border(.9f), 1, 1);
    verifies("and gone at the end", concussion::border(1), 0, 0);
    verifies("the white at its start", concussion::blind(0), 1, 1);
    verifies("and gone at 0.15", concussion::blind(.15f), 0, 0);
    verifies("the speed at 15% at first", concussion::speed(.05f), .149f, .151f);
    verifies("75% at 0.9", concussion::speed(.9f), .749f, .751f);
    verifies("and whole at the end", concussion::speed(1), 1, 1);
    verifies("the fire rate at 30% at first", concussion::fireRate(0), .3f, .3f);
    verifies("70% at 0.9", concussion::fireRate(.9f), .699f, .701f);
    verifies("spread recovery 65% at 0.9", concussion::spreadRecovery(.9f), .649f, .651f);
    verifies("the shake starts at the peak of its pitch (deg)", concussion::shake(0, 0).pitch, 1.199f, 1.201f);
    verifies("and of its roll", concussion::shake(0, 0).roll, 1.199f, 1.201f);
    verifies("its yaw at 0", concussion::shake(0, 0).yaw, 0, 0);
    verifies("half as much halfway through", concussion::shake(.5f, 0).pitch, .599f, .601f);
    verifies("yaw at 0.8 rad/s", concussion::shake(0, 1).yaw, 1.2f * std::sin(.8f) - .001f, 1.2f * std::sin(.8f) + .001f);
    verifies("none at the end", std::fabs(concussion::shake(1, .3f).pitch), 0, 0);

    // the bolt at the player's feet: two spheres, one at each hit, a second apart
    NeonMatch f{{kFloor, {{-3000, -3000, 600}, {3000, 3000, 700}}}};
    f.in.look = {0, 0, -1};
    f.press(AbilityQ);
    f.run(.9f);
    verifies("not concussed before the sphere", f.kit.sight.concuss, -1, -1);
    int starts = 0, ends = 0, fading = 0;
    float first = -1, shortly = -1;
    f.run(3.2f, [&] {
        for (const AbilityEvent& e : f.kit.events) {
            starts += e.name == "concussed";
            ends += e.name == "concussed.end";
            fading += e.name == "concussed.fading";
        }
        f.kit.events.clear();
        if (starts && first < 0) first = f.kit.sight.concuss;
        else if (starts && shortly < 0 && f.kit.sight.concussFor >= .5f) shortly = f.kit.sight.concuss;
    });
    verifies("it begins once, at level 0", float(starts) + first, 1, 1.01f);
    // alone it would be 0.2 of the way; the second sphere, a little later, is less through and counts
    verifies("0.5 s later the second sphere counts", shortly, .05f, .19f);
    verifies("its sound fades once, at 0.85", float(fading), 1, 1);
    verifies("and it ends once", float(ends), 1, 1);
    verifies("not concussed after it", f.kit.sight.concuss, -1, -1);
    // dying or a new round takes it away
    NeonMatch d{{kFloor, {{-3000, -3000, 600}, {3000, 3000, 700}}}};
    d.in.look = {0, 0, -1};
    d.press(AbilityQ);
    d.run(1.2f);
    verifies("concussed", float(d.kit.sight.concuss >= 0), 1, 1);
    d.kit.drop();
    verifies("not after dying", d.kit.sight.concuss, -1, -1);
}

// FXC_Sprinter_4_Tunnel_Blind: the overlay of the one whose eyes are by a wall of Fast Lane, the player who threw it too.
static void fastLaneBlind() {
    verifies("the curve: whole up to 21 uu", Neon::laneBlind(21), 1, 1);
    verifies("and none from 60", Neon::laneBlind(60), 0, 0);
    verifies("in between at 40", Neon::laneBlind(40), .01f, .99f);
    const auto at = [](float y, float seconds) {
        NeonMatch m{{kFloor}};
        m.press(AbilityC);
        m.run(seconds, [&] {
            m.p.pos = {1000, y, 0};
            m.p.vel = {};
        });
        return m.kit.sight;
    };
    verifies("nothing before the damage begins (0.6 s)", at(165, .6f).veil, 0, 0);
    const AbilitySight by = at(165, 1.5f);
    verifies("10 from a wall: all of it", by.veil, 1, 1);
    verifies("in the game's colors", by.veilMain.z + by.veilFringe.x, .916666f + .023935f - .001f, .916667f + .023935f + .001f);
    verifies("50 from it: some", at(125, 1.5f).veil, .01f, .99f);
    verifies("in the middle of the lane: none", at(0, 1.5f).veil, 0, 0);
    verifies("nor once the damage has stopped", at(165, 5.6f).veil, 0, 0);
}

static void overdrive() {
    NeonMatch m{{kFloor}};
    m.press(AbilityX);
    m.in.fire = true;
    m.run(.99f);
    verifies("Overdrive needs 1 s before the first shot", float(m.kit.shots.size()), 0, 0);
    verifies("its gun is sprinting", float(isSprinting(m)), 1, 1);
    verifies("with a full tank", m.kit.fuel, .9f, .91f);
    m.run(.05f);
    verifies("then it fires", float(m.kit.shots.size()), 1, 1);
    m.run(.95f);
    verifies("20 a second", float(m.kit.shots.size()), 19, 21);
    m.run(1.1f);
    verifies("40 and it stops", float(m.kit.shots.size()), 40, 40);
    verifies("hot", float(m.heard("beam.overheat")), 1, 1);
    m.run(.9f);
    verifies("for 1 s", float(m.kit.shots.size()), 40, 40);
    m.in.fire = false;
    m.run(1);
    verifies("and fills again at 20 a second", float(m.kit.ammo), 17, 21);
    const Damage d = m.kit.shotDamage();
    verifies("18 up to 20 m", d.at(1999, 0), 18, 18);
    verifies("14 at 32.5 m", d.at(3250, 0), 14, 14);
    verifies("10 from 45 m", d.at(6000, 0), 10, 10);
    verifies("54 on the head", d.at(1000, 1), 54, 54);
    verifies("18 on the legs", d.at(1000, 2), 18, 18);
    m.in.moves.forward = 1;
    m.run(1);
    verifies("running with it (uu/s)", horizontalSpeed(m.p), 910, 912);
    m.in.moves.forward = 0;
    m.press(AbilityE);
    m.step();
    verifies("E does nothing with it in the hands", float(m.heard("sprint.start")), 0, 0);
    // a kill fills the tank
    m.run(1);
    const float before = m.kit.fuel;
    m.kit.killed(true);
    verifies("a kill fills the tank", m.kit.fuel - before, .001f, 1);
    verifies("full", m.kit.fuel, 1, 1);
    // put away and taken again
    m.in.leaves = true;
    m.step();
    m.in.leaves = false;
    verifies("another weapon puts it away", float(m.kit.takesHands()) + float(isSprinting(m)), 0, 0);
    m.press(AbilityX);
    m.in.fire = true;
    m.kit.shots.clear();
    m.run(.29f);
    verifies("taken again it needs 0.3 s", float(m.kit.shots.size()), 0, 0);
    m.run(.03f);
    verifies("not 1 s", float(m.kit.shots.size()), 1, 1);
    m.in.fire = false;
    // to the end of the fuel
    m.run(9.5f);
    verifies("10 s of fuel", float(m.kit.ultimate.active), 1, 1);
    m.run(.6f);
    verifies("then it is over", float(m.kit.ultimate.active) + float(m.kit.takesHands()), 0, 0);
    m.press(AbilityX);
    m.run(.1f);
    verifies("and needs its points again", float(m.kit.takesHands()), 0, 0);
    for (int n = 0; n < 7; n++) m.kit.killed(false);
    verifies("seven kills are not enough", float(m.kit.slots[AbilityX].ready), 0, 0);
    m.kit.killed(false);
    verifies("the eighth is", float(m.kit.slots[AbilityX].ready), 1, 1);
    // it gives the slide back
    NeonMatch s = NeonMatch{{kFloor}};
    slideFrom(1, 0, nullptr, &s);
    s.run(1);
    s.press(AbilityX);
    s.step();
    verifies("Overdrive gives the slide back", float(s.kit.slots[AbilityE].charges), 1, 1);
    s.in.moves.forward = 1;
    s.run(1.5f);
    s.in.burst = true;
    s.step();
    s.in.burst = false;
    verifies("and it slides with the gun", float(s.kit.sliding()), 1, 1);
    verifies("with the slide of the gun", float(s.heard("slide.held")), 1, 1);
    verifies("over the pose of the gun", float(std::string(s.kit.pose()) == "held"), 1, 1);
    s.run(.85f);
    verifies("back to the gun after the slide", float(s.kit.slots[AbilityX].held), 1, 1);
}

// The beam of Overdrive as its effect stretches it (FXC_Sprinter_X_Beam_Ability), and what its shots leave on walls.
static void overdriveBeam() {
    const Vec3 eye{0, 0, 100}, look{1, 0, 0};
    verifies("the beam reaches 6000 when it meets nothing", beamEnd(eye, look, 6000, -1, -1).x, 6000, 6000);
    verifies("it ends on the first wall", beamEnd(eye, look, 6000, 2000, 3000).x, 2000, 2000);
    verifies("or on the first bot", beamEnd(eye, look, 6000, 2000, 1500).x, 1500, 1500);
    verifies("and never beyond its reach", beamEnd(eye, look, 6000, 7000, -1).x, 6000, 6000);
    verifies("along the view", beamEnd(eye, look, 6000, 2000, -1).z, 100, 100);
    verifies("its particle at 0.3 of the way from its lock", beamMiddle({10, 0, 0}, {1010, 0, 0}, .3f).x, 310, 310);
    // its hit: one at once, then one each time 0.1 s have passed since the last, whatever the frame rate
    for (const float dt : {1 / 60.f, .0042f, .0071f, .0083f}) {
        BeamGate g;
        int hits = 0;
        float t = 0;
        for (; t < 1 - 1e-4f; t += dt) hits += g.pass(dt, .1f);
        verifies(dt > .01f ? "hits in a second at 60 images" : "hits in a second at other rates", float(hits), 9, 10);
    }
    BeamGate g;
    verifies("the first hit comes at once", float(g.pass(1 / 60.f, .1f)), 1, 1);
    verifies("the next one waits", float(g.pass(1 / 60.f, .1f)), 0, 0);
    // the numbers of its collection, in a block of the material
    std::vector<float> block(8, 7);
    verifies("a vector is written where it fits", float(writeGlobal(block, 4, 3, {1, 2, 3})), 1, 1);
    verifies("its three numbers", block[4] + block[5] * 10 + block[6] * 100, 321, 321);
    verifies("the alpha stays", block[7], 7, 7);
    verifies("nothing where it does not fit", float(writeGlobal(block, 6, 3, {9, 9, 9})) + block[6], 3, 3);
    verifies("a number alone", float(writeGlobal(block, 0, 1, {.5f, 9, 9})) + block[0] + block[1], 8.5f, 8.5f);
    Neon neon;
    Jett jett;
    verifies("Neon's shots leave the lightning's impact", float(std::string(neon.shotImpact()) == "beam.impact"), 1, 1);
    verifies("Jett's knives leave the knife's, as before", float(std::string(jett.shotImpact()).empty()), 1, 1);
}

// Each ability right after each other, both ways, on the ground and in the air.
static void neonPairs() {
    const AbilityKey keys[] = {AbilityC, AbilityQ, AbilityE, AbilityX};
    const char* said[] = {"lane.throw", "bolt.throw", "sprint.start", "beam.summon"};
    const char* names[] = {"C", "Q", "E", "X"};
    for (const bool air : {false, true})
        for (const AbilityKey a : keys)
            for (const AbilityKey b : keys) {
                if (a == b) continue;
                NeonMatch m{{kFloor}};
                if (air) {
                    m.in.moves.jump = true;
                    m.run(.1f);
                }
                m.press(a);
                m.step();
                // the second key a little before the first lets the hands go: it waits for them
                // the ultimate has no such wait: it is pressed when they are free
                m.run(a == AbilityC ? b == AbilityX ? 1.05f : .85f : a == AbilityQ ? b == AbilityX ? .75f : .55f : .05f);
                m.press(b);
                m.run(1.2f);
                const std::string what = std::string(names[a]) + " then " + names[b] + (air ? " in the air" : "");
                // with the gun of the ultimate in the hands, E does nothing
                const bool second = !(a == AbilityX && b == AbilityE);
                verifies((what + ": both").c_str(), float(m.heard(said[a]) && m.heard(said[b]) == second), 1, 1);
                // what is left in the hands
                const bool sprint = a == AbilityE || b == AbilityE || a == AbilityX || b == AbilityX;
                const bool beam = a == AbilityX || b == AbilityX;
                verifies((what + ": sprinting after").c_str(), float(isSprinting(m)), sprint ? 1.f : 0.f, sprint ? 1.f : 0.f);
                verifies((what + ": the gun after").c_str(), float(m.kit.slots[AbilityX].held), beam ? 1.f : 0.f, beam ? 1.f : 0.f);
            }
    // C and Q in the middle of a sprint: it goes on, and comes back to High Gear
    NeonMatch s{{kFloor}};
    s.press(AbilityE);
    s.in.moves.forward = 1;
    s.run(1);
    s.press(AbilityC);
    s.run(.5f);
    verifies("the sprint goes on with Fast Lane in the hands (uu/s)", horizontalSpeed(s.p), 910, 912);
    s.run(.55f);
    verifies("and High Gear is back after it", float(s.kit.slots[AbilityE].held) * float(s.kit.takesHands()), 1, 1);
    s.in.burst = true;
    s.step();
    s.in.burst = false;
    verifies("with no wait before the slide", float(s.kit.sliding()), 1, 1);
    // the sprint pressed while Fast Lane holds the hands, too soon: it is lost
    NeonMatch l{{kFloor}};
    l.press(AbilityC);
    l.run(.2f);
    l.press(AbilityE);
    l.run(1.2f);
    verifies("E too soon during Fast Lane is lost", float(isSprinting(l)), 0, 0);
}

// A death, another round and another weapon.
static void neonRounds() {
    NeonMatch m{{kFloor}};
    m.press(AbilityE);
    m.run(1);
    m.press(AbilityX);
    m.press(AbilityC);
    m.run(.5f);
    m.kit.drop();
    verifies("dead: nothing in the hands", float(m.kit.takesHands()) + float(isSprinting(m)), 0, 0);
    verifies("and the ultimate is lost", float(m.kit.ultimate.active), 0, 0);
    m.run(1);
    m.kit.refill();
    verifies("a new round: everything back", float(m.kit.slots[AbilityC].charges + m.kit.slots[AbilityQ].charges + m.kit.slots[AbilityE].charges), 3, 3);
    verifies("the tank full", m.kit.fuel, 1, 1);
    verifies("the ultimate ready", float(m.kit.slots[AbilityX].ready), 1, 1);
    verifies("and nothing left in the world", float(m.kit.screens.size() + m.kit.thrown.size()), 0, 0);
    // another weapon asked while Fast Lane holds the hands does nothing
    NeonMatch w{{kFloor}};
    w.press(AbilityC);
    w.run(.2f);
    w.in.leaves = true;
    w.step();
    w.in.leaves = false;
    verifies("the weapon cannot be asked during Fast Lane", float(w.kit.takesHands()), 1, 1);
    // Jett's kit does not know any of this
    Match j{{kFloor}};
    verifies("Jett has no fuel", j.kit.fuel, -1, -1);
    verifies("Jett's knives are as they were", j.kit.shotDamage().at(1000, 1), 150, 150);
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

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    updraft();
    dash();
    smoke();
    bladeStorm();
    lastUsed();
    glideSounds();
    charges();
    combos();
    lookAhead();
    highGear();
    slide();
    fastLane();
    fastLaneSeen();
    wallMesh();
    fastLaneWalls();
    relayBolt();
    concussed();
    fastLaneBlind();
    overdrive();
    overdriveBeam();
    neonPairs();
    neonRounds();
    std::printf("%d failures\n", failures);
    return failures != 0;
}
