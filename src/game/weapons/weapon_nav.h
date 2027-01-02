// First-person weapon and cosmetic navigation state machine (Navigation in GN_Core_*_AnimGraph):
// crossfades between Idle/Movement, Jump, JumpLand, CrouchIn and CrouchOut using the game's durations and blend curves.
#pragma once
#include <algorithm>
#include <array>

struct WeaponNav {
    enum State { Idle = 0, Jump = 1, Land = 2, CrouchIn = 3, CrouchOut = 4, Count = 5 };

    // Weights across all 5 states always sum to 1 so interrupting mid-transition never pops.
    std::array<float, Count> w{1, 0, 0, 0, 0};
    std::array<float, Count> t{};
    float crouchBlend = 0;  // 0 standing, 1 crouched (0.5 s transition for Idle <-> CrouchIdle)

    struct Clips {
        bool hasJump = false;
        float landDur = 0;       // > 0 when JumpLand clip exists
        float crouchInDur = 0;   // > 0 when CrouchIn clip exists
        float crouchOutDur = 0;  // > 0 when CrouchOut clip exists
    };

    void reset(bool onGround = true, bool crouched = false) {
        w = {1, 0, 0, 0, 0};
        w0_ = w;
        t = {};
        target_ = Idle;
        blend_ = 1;
        blendDur_ = 0;
        blendCubic_ = false;
        airTime_ = 0;
        crouchBlend = crouched ? 1.f : 0.f;
        wasOnGround_ = onGround;
        wasCrouched_ = crouched;
        ready_ = false;
    }

    void step(float dt, bool onGround, bool crouched, float speedCm, const Clips& clips) {
        if (dt <= 0) return;
        if (!ready_) {
            ready_ = true;
            wasOnGround_ = onGround;
            wasCrouched_ = crouched;
            crouchBlend = crouched ? 1.f : 0.f;
            return;
        }
        const bool jumped = wasOnGround_ && !onGround;
        const bool landed = !wasOnGround_ && onGround;
        const bool crouchStarted = !wasCrouched_ && crouched;
        const bool crouchEnded = wasCrouched_ && !crouched;
        if (!onGround) airTime_ = jumped ? dt : airTime_ + dt;
        const float landedAfter = landed ? airTime_ : 0.f;
        if (onGround) airTime_ = 0.f;
        wasOnGround_ = onGround;
        wasCrouched_ = crouched;

        for (size_t i = 0; i < Count; i++)
            if (w[i] > 0 || int(i) == target_) t[i] += dt;
        crouchBlend = std::clamp(crouchBlend + (crouched ? dt : -dt) / .5f, 0.f, 1.f);

        // State transitions matching GN_Core_*_AnimGraph (Navigation state machine).
        if (!onGround) {
            if (clips.hasJump) {
                if (target_ != Jump) enter(Jump, .2f, true, true);
            } else if (target_ != Idle) {
                enter(Idle, .2f, true, true);
            }
        } else {
            if (target_ == Jump) {
                if (clips.landDur > 0 && landedAfter > .15f) enter(Land, .1f, true, true);
                else enter(Idle, .2f, true, true);
            } else if (target_ == Idle && landed && landedAfter > .15f && clips.landDur > 0 && !clips.hasJump) {
                enter(Land, .1f, true, true);
            } else if (target_ == Land) {
                const float rem = clips.landDur - t[Land];
                if (rem < .01f || (speedCm > 150.f && rem < .4f)) enter(Idle, .5f, true, true);
            } else if (target_ == CrouchIn) {
                if (!crouched) {
                    if (clips.crouchOutDur > 0) enter(CrouchOut, .5f, false, true);
                    else enter(Idle, .5f, false, true);
                } else if (clips.crouchInDur - t[CrouchIn] < .05f) {
                    enter(Idle, .5f, false, true);
                }
            } else if (target_ == CrouchOut) {
                if (crouched) {
                    if (clips.crouchInDur > 0) enter(CrouchIn, .5f, false, true);
                    else enter(Idle, .5f, false, true);
                } else if (clips.crouchOutDur - t[CrouchOut] < .10f) {
                    enter(Idle, .5f, false, true);
                }
            } else if (target_ == Idle) {
                if (crouchStarted && clips.crouchInDur > 0) enter(CrouchIn, .5f, false, true);
                else if (crouchEnded && clips.crouchOutDur > 0) enter(CrouchOut, .5f, false, true);
            }
        }

        if (blendDur_ > 0) blend_ = std::min(1.f, blend_ + dt / blendDur_);
        else blend_ = 1.f;
        const float a = blendCubic_ ? blend_ * blend_ * (3 - 2 * blend_) : blend_;
        for (size_t i = 0; i < Count; i++)
            w[i] = int(i) == target_ ? w0_[i] + (1 - w0_[i]) * a : w0_[i] * (1 - a);
    }

    State state() const { return target_; }

private:
    void enter(State next, float xfade, bool cubic, bool resetTime) {
        w0_ = w;
        target_ = next;
        if (resetTime) t[next] = 0;
        blend_ = 0;
        blendDur_ = xfade;
        blendCubic_ = cubic;
    }

    std::array<float, Count> w0_{1, 0, 0, 0, 0};
    State target_ = Idle;
    float blend_ = 1, blendDur_ = 0;
    bool blendCubic_ = false;
    float airTime_ = 0;
    bool wasOnGround_ = true, wasCrouched_ = false, ready_ = false;
};
