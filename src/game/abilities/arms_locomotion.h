// How the first person arms go on moving under what the hands do: the locomotion layer of the arms' program
// (/Game/Characters/_Core/1P/FP_Core_AnimGraph), the same for every pose that fills its slots (IdleAdditiveAnimSlot1P,
// WalkAnimSlot1P, RunAnimSlot1P, CrouchWalkAnimSlot1P, CrouchIdleAnimSlot1P, JumpAnimSlot1P, JumpLandAnimSlot1P).
//
// Read from the program (extractor "json" with EXTRACTOR_LOGIC=1, and "nodes"):
// - BaseAdditives = FP_Core_NullAdd + TwoWayBlend(machine "Idle", machine "Movement", SmoothedMovementAdditiveAlpha)
//   + machine "CrouchTransitions" + machine "Jump"; it goes over the pose of the slots (ApplyMeshSpaceAdditive_1) with the alpha
//   1 - 0.6 GunKickBackAlpha - Additive_DisableCurve, and the aim offsets (LookAnimSlot1P, then Look2AnimSlot1P) go over that.
// - Each state plays its slot's clip from the start when it begins; walk, run and crouch walk repeat at TempMovementSpeedModifier
//   times their speed, the idle additive repeats at 1, jump and landing play once at 1.
// - The states, the rules to leave them (TransitionResult and the copies that feed them) and the crossfades, all
//   EAlphaBlendOption::HermiteCubic, are the ones below.
// What the game computes in native code (UAnimationStateComponent) is not in the program: the movement state, bIsJumping,
// MovementAdditiveAlpha and TempMovementSpeedModifier come from outside; chosenMovementAlpha is our choice.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace arms_locomotion {

// EAresShooterAnimMovementState, from the game's type mappings
enum class Move : std::uint8_t { Idle, Walk, Run, CrouchIdle, CrouchWalk, Jump, Dead };

// EAlphaBlendOption::HermiteCubic
inline float hermite(float x) {
    x = std::clamp(x, 0.f, 1.f);
    return x * x * (3 - 2 * x);
}

// FMath::FInterpTo
inline float interpTo(float from, float to, float dt, float speed) {
    if (speed <= 0) return to;
    const float d = to - from;
    if (d * d < 1e-8f) return to;
    return from + d * std::clamp(dt * speed, 0.f, 1.f);
}

// ApplyMeshSpaceAdditive_1: how much of the locomotion goes over the pose
inline float additiveAlpha(float gunKickBack, float additiveDisableCurve) {
    return std::clamp(1 - .6f * gunKickBack - additiveDisableCurve, 0.f, 1.f);
}

// RotationOffsetBlendSpace_1 (LookAnimSlot1P) and RotationOffsetBlendSpace (Look2AnimSlot1P)
inline float lookAlpha(float springDisableCurve) { return 1 - springDisableCurve; }
inline float look2Alpha(float springDisableCurve, bool zoomedOrAltAnims) {
    return (1 - springDisableCurve) * (1 - .8f * (zoomedOrAltAnims ? 1.f : 0.f));
}

// Our choice, as the game's MovementAdditiveAlpha is native: towards 1 while the state is one of going, towards 0 otherwise, at the
// speed the program itself uses to smooth it (6, SmoothedMovementAdditiveAlpha while crouching changes).
inline float chosenMovementAlpha(float last, Move m, float dt) {
    const bool goes = m == Move::Walk || m == Move::Run || m == Move::CrouchWalk;
    return interpTo(last, goes ? 1.f : 0.f, dt, 6);
}

// One state machine of the program. A crossfade goes from the weights it found to the new state; a state that begins with no weight
// (or one that always resets, as "Jump") plays from its start.
template <int N> struct Machine {
    int state = 0;
    float weight[N]{1}, from[N]{1}, time[N]{};
    float since = 0, lasts = 0;

    void reset(int s) {
        *this = {};
        for (float& w : weight) w = 0;
        for (float& w : from) w = 0;
        state = s;
        weight[s] = from[s] = 1;
    }
    void go(int to, float crossfade, bool restarts = false) {
        if (to == state) return;
        if (restarts || weight[to] <= 0) time[to] = 0;
        std::copy(weight, weight + N, from);
        state = to;
        since = 0;
        lasts = crossfade;
    }
    void advance(float dt, const float (&rate)[N]) {
        since += dt;
        const float a = lasts > 0 ? hermite(since / lasts) : 1.f;
        for (int i = 0; i < N; i++) {
            weight[i] = from[i] + ((i == state ? 1.f : 0.f) - from[i]) * a;
            if (weight[i] > 0 || i == state) time[i] += dt * rate[i];
        }
    }
};

struct Input {
    float dt = 0;
    Move move = Move::Idle;     // AnimationStateParams.MovementState
    bool jumping = false;       // AnimationStateParams.bIsJumping
    bool crouched = false;      // AnimationStateParams.bIsCrouched
    float speed = 0;            // |AnimationStateParams.Velocity|, cm/s
    float movementAlpha = 0;    // AnimationStateParams.MovementAdditiveAlpha
    float speedModifier = 1;    // AnimationStateParams.TempMovementSpeedModifier (1 in the program's own data)
    float landLength = 0;       // seconds of the pose's JumpLand clip; 0 when it has none
};

struct Layer {
    // "Movement"; its "Movement Conduit" is only a crossing, not a state. Air is its state "null": nothing while jumping.
    enum { Still, Walk, Run, CrouchWalk, Air, Movements };
    // "Jump": "null" plays FP_Core_NullAdd, nothing
    enum { NoJump, Jump, Land, Jumps };
    // "Idle": both states play their slot's idle additive
    enum { Idle, CrouchIdle, Idles };

    Machine<Movements> movement;
    Machine<Jumps> jump;
    Machine<Idles> idle;
    float smoothed = 0;  // SmoothedMovementAdditiveAlpha: the TwoWayBlend between "Idle" (0) and "Movement" (1)
    bool uncrouchBlend = false, wasCrouched = false;
    float crouchWay = 0;
    bool idleSeen = true, movementSeen = false;  // whether each side of the TwoWayBlend was evaluated in the last step

    Layer() { movement.reset(Still); jump.reset(NoJump); idle.reset(Idle); }

    // GetRelevantAnimTimeRemaining of the landing
    float landRemaining(float landLength) const { return std::max(0.f, landLength - jump.time[Land]); }

    void step(const Input& in) {
        // BlueprintUpdateAnimation: SmoothedMovementAdditiveAlpha
        const float target = std::clamp(in.movementAlpha, 0.f, 1.f);
        if (wasCrouched != in.crouched) {
            uncrouchBlend = true;
            const float d = target - smoothed;
            crouchWay = d > 0 ? 1.f : d < 0 ? -1.f : 0.f;
        }
        if (uncrouchBlend) {
            smoothed = interpTo(smoothed, target, in.dt, 6);
            if ((target - smoothed) * crouchWay <= .01f) uncrouchBlend = false;
        } else smoothed = target;
        wasCrouched = in.crouched;

        const Move m = in.move;
        const bool crouchState = m == Move::CrouchIdle || m == Move::CrouchWalk;
        // a state machine left out of the pose (its side of the TwoWayBlend at no weight) is not updated, and starts over when it
        // comes back (bReinitializeOnBecomingRelevant)
        const bool idleNow = smoothed < 1 - 1e-5f, movementNow = smoothed > 1e-5f;
        if (idleNow && !idleSeen) idle.reset(Idle);
        if (movementNow && !movementSeen) movement.reset(Still);
        idleSeen = idleNow;
        movementSeen = movementNow;

        if (movementNow) {
            // leave the state, then the conduit takes its first exit that holds; the crossfade is the one of that exit (0.3 s)
            const bool leaves[Movements] = {m != Move::Idle && m != Move::CrouchIdle, m != Move::Walk, m != Move::Run,
                m != Move::CrouchWalk, !in.jumping};
            if (leaves[movement.state]) {
                const int to = m == Move::Walk ? Walk : m == Move::Run ? Run : m == Move::CrouchWalk ? CrouchWalk : in.jumping ? Air
                    : m == Move::Idle || m == Move::CrouchIdle ? Still : -1;
                if (to >= 0) movement.go(to, .3f);
            }
            const float r = std::max(0.f, in.speedModifier);
            movement.advance(in.dt, {1, r, r, r, 1});
        }

        // up to three transitions in one step (MaxTransitionsPerFrame), so landing and jumping again go through "null"
        for (int k = 0; k < 3; k++) {
            const int was = jump.state;
            if (jump.state == NoJump && in.jumping) jump.go(Jump, .2f, true);  // bAlwaysResetOnEntry
            else if (jump.state == Jump && !in.jumping) jump.go(Land, .1f);
            else if (jump.state == Land) {
                const float left = landRemaining(in.landLength);
                if (left < .01f || in.jumping || (left < .4f && in.speed > 150)) jump.go(NoJump, .5f);
            }
            if (jump.state == was) break;
        }
        jump.advance(in.dt, {1, 1, 1});

        if (idleNow) {
            // the way back from CrouchIdle is NOR(MovementState != 4, MovementState != 3), never true: only starting over returns
            if (idle.state == Idle && crouchState) idle.go(CrouchIdle, .2f);
            idle.advance(in.dt, {1, 1});
        }
    }

    // What each clip gets over the pose. Both states of "Idle" play the idle additive; crouch walking plays the walk
    // (CrouchWalkAnimSlot1P and CrouchIdleAnimSlot1P hold the same clips as WalkAnimSlot1P and IdleAdditiveAnimSlot1P in every pose
    // extracted so far).
    float idleWeight(int s) const { return idleSeen ? (1 - smoothed) * idle.weight[s] : 0.f; }
    float movementWeight(int s) const { return movementSeen ? smoothed * movement.weight[s] : 0.f; }
    float jumpWeight(int s) const { return jump.weight[s]; }
};

}  // namespace arms_locomotion
