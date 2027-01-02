// The locomotion layer of the first person arms (src/game/abilities/arms_locomotion.h), against the rules read from FP_Core_AnimGraph.
#include "game/abilities/arms_locomotion.h"
#include "game/abilities/jett.h"
#include "game/abilities/neon.h"
#include <cmath>
#include <cstdio>

using namespace arms_locomotion;

static int failures = 0;
static constexpr float kDt = 1.f / 60;

static void verifies(const char* name, float value, float lo, float hi) {
    const bool ok = value >= lo && value <= hi;
    std::printf("%s %-52s %.4f (expected %.4f to %.4f)\n", ok ? "ok   " : "FAIL", name, value, lo, hi);
    failures += !ok;
}

// A player that moves as m for some seconds, with MovementAdditiveAlpha as we choose it.
// Seconds of the landing played when it is left.
struct Going;
static float landLeaves(Going& g, Move m);

struct Going {
    Layer y;
    float alpha = 0;
    Input in;
    void run(Move m, float seconds, bool jumping = false, bool crouched = false) {
        for (int k = 0, n = int(std::lround(seconds / kDt)); k < n; k++) {
            alpha = chosenMovementAlpha(alpha, m, kDt);
            in.dt = kDt;
            in.move = m;
            in.jumping = jumping;
            in.crouched = crouched;
            in.movementAlpha = alpha;
            y.step(in);
        }
    }
};

static float landLeaves(Going& g, Move m) {
    for (int k = 0; k < 600; k++) {
        const float t = g.y.jump.time[Layer::Land];
        g.run(m, kDt);
        if (g.y.jump.state != Layer::Land) return t;
    }
    return -1;
}

int main() {
    // the blends of the program
    verifies("hermite cubic at the start", hermite(0), 0, 0);
    verifies("hermite cubic halfway", hermite(.5f), .5f, .5f);
    verifies("hermite cubic at a quarter", hermite(.25f), .15625f, .15625f);
    verifies("hermite cubic after the end", hermite(2), 1, 1);
    verifies("FInterpTo one step at speed 6", interpTo(0, 1, kDt, 6), .0999f, .1001f);
    verifies("FInterpTo arrives when it is close", interpTo(.99995f, 1, kDt, 6), 1, 1);
    verifies("locomotion over the pose, nothing off", additiveAlpha(0, 0), 1, 1);
    verifies("locomotion over the pose, gun kick back", additiveAlpha(1, 0), .3999f, .4001f);
    verifies("locomotion over the pose, Additive_DisableCurve", additiveAlpha(0, 1), 0, 0);
    verifies("Look2 when zoomed", look2Alpha(0, true), .1999f, .2001f);
    verifies("Look when the spring curve is off", lookAlpha(1), 0, 0);

    {
        Going g;
        g.run(Move::Idle, 1);
        verifies("still: the idle additive whole", g.y.idleWeight(Layer::Idle), 1, 1);
        verifies("still: nothing of the movement", g.y.movementWeight(Layer::Run) + g.y.movementWeight(Layer::Walk), 0, 0);
        verifies("still: the idle additive plays at 1", g.y.idle.time[Layer::Idle], .999f, 1.001f);
        // MovementAdditiveAlpha 0 leaves "Movement" out: it is not updated, whatever the state says
        g.y.step({.dt = kDt, .move = Move::Walk});
        verifies("movement machine waits while it has no weight", float(g.y.movement.state), Layer::Still, Layer::Still);
    }
    {
        Going g;
        g.run(Move::Run, 1);
        verifies("running: the run additive nearly whole", g.y.movementWeight(Layer::Run), .99f, 1);
        verifies("running: the idle additive nearly gone", g.y.idleWeight(Layer::Idle), 0, .01f);
        // the run repeats at TempMovementSpeedModifier, not at the share of the speed: one second is one second of the clip
        verifies("running: the clip at the speed of time", g.y.movement.time[Layer::Run], .99f, 1.001f);
        g.in.speedModifier = 1.5f;
        g.run(Move::Run, 1);
        verifies("running: TempMovementSpeedModifier speeds it", g.y.movement.time[Layer::Run], 2.49f, 2.501f);
        g.in.speedModifier = 1;
        // from run to walk through the conduit: 0.3 s, HermiteCubic
        g.run(Move::Walk, .15f);
        verifies("run to walk: halfway at 0.15 s", g.y.movement.weight[Layer::Walk], .49f, .51f);
        verifies("run to walk: the walk starts from its beginning", g.y.movement.time[Layer::Walk], .149f, .151f);
        g.run(Move::Walk, .15f);
        verifies("run to walk: done at 0.3 s", g.y.movement.weight[Layer::Walk], .999f, 1);
        g.run(Move::CrouchWalk, .3f, false, true);
        verifies("crouch walking has its own state", g.y.movement.weight[Layer::CrouchWalk], .999f, 1);
    }
    {
        Going g;
        g.in.landLength = .5f;
        g.run(Move::Run, 1);
        g.run(Move::Jump, .2f, true);
        verifies("jump: whole after 0.2 s", g.y.jumpWeight(Layer::Jump), .999f, 1);
        verifies("jump: the jump plays once from its start", g.y.jump.time[Layer::Jump], .199f, .201f);
        g.run(Move::Jump, .1f, true);
        verifies("jump: the movement goes to nothing in 0.3 s", g.y.movementWeight(Layer::Run), 0, .001f);
        g.run(Move::Idle, .1f);
        verifies("landing: whole after 0.1 s", g.y.jumpWeight(Layer::Land), .999f, 1);
        verifies("landing: from its start", g.y.jump.time[Layer::Land], .099f, .101f);
        // GetRelevantAnimTimeRemaining below 0.01 s
        verifies("landing standing: left at its end", landLeaves(g, Move::Idle), .49f, .49f + kDt * 1.01f);
        g.run(Move::Idle, .25f - kDt);
        verifies("landing standing: 0.5 s to leave, halfway", g.y.jumpWeight(Layer::Land), .49f, .52f);
    }
    {
        Going g;
        g.in.landLength = .5f;
        g.in.speed = 300;
        g.run(Move::Jump, .3f, true);
        // below 0.4 s with a velocity above 150
        verifies("landing at speed: left 0.4 s before its end", landLeaves(g, Move::Run), .1f, .1f + kDt * 1.01f);
        g.in.speed = 0;
        // jumping again while it still lands: landing, nothing and jump in the same step, and the jump from its start
        g.run(Move::Jump, kDt, true);
        verifies("jumping again: back in the jump", float(g.y.jump.state), Layer::Jump, Layer::Jump);
        verifies("jumping again: from its start", g.y.jump.time[Layer::Jump], 0, kDt * 1.01f);
    }
    {
        Going g;
        g.run(Move::CrouchIdle, .2f, false, true);
        verifies("crouched: the crouched idle whole in 0.2 s", g.y.idleWeight(Layer::CrouchIdle), .999f, 1);
        g.run(Move::Idle, 1);
        verifies("standing up still: it stays crouched (no way back)", float(g.y.idle.state), Layer::CrouchIdle, Layer::CrouchIdle);
        g.run(Move::Run, 3);
        g.run(Move::Idle, kDt);
        verifies("after running the idle machine starts over", float(g.y.idle.state), Layer::Idle, Layer::Idle);
    }
    {
        // a change of crouching smooths SmoothedMovementAdditiveAlpha at 6 instead of taking it at once
        Layer y;
        y.step({.dt = kDt, .move = Move::Walk, .crouched = true, .movementAlpha = 1});
        verifies("crouching changes: the alpha goes at speed 6", y.smoothed, .0999f, .1001f);
        Layer z;
        z.step({.dt = kDt, .move = Move::Walk, .movementAlpha = 1});
        verifies("otherwise: the alpha at once", z.smoothed, 1, 1);
    }
    // which agents take the layer: Neon; Jett's hands stay as they were
    verifies("Neon takes the arms' locomotion", Neon().armsLocomotion() ? 1.f : 0.f, 1, 1);
    verifies("Jett keeps its own", Jett().armsLocomotion() ? 1.f : 0.f, 0, 0);

    std::printf("%s\n", failures ? "FAILURES" : "all good");
    return failures ? 1 : 0;
}
