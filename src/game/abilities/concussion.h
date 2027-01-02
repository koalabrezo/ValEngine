// Being concussed, as the game keeps it for any character (Comp_Actor_Concussable) and as it shows and weighs on the one who is
// (Buff_Global_Concuss, FXC_Global_ConcussedWavy_Prototype, CameraShake_Global_Concussed). No agent of its own: whoever concusses
// asks for seconds, and everything else follows the level.
#pragma once
#include <vector>

class Concussion {
public:
    // ApplyConcuss: another request, from now. Each one has its own clock; they are kept until their end.
    void add(float seconds);
    void step(float dt);  // Tick Concuss Array: the requests that ended go
    void clear() { requests_.clear(); now_ = 0; }  // AuthStopAllConcuss
    bool on() const { return !requests_.empty(); }  // IsConcussed; while on, the game holds Buff_Global_Concuss
    // GetConcussLevel: from 0 when the request that counts began to 1 at its end, the one that counts being the one least through
    // (ConcussStartTime and ConcussEndTime); 1 without any
    float level() const;
    float sinceStart() const;  // seconds since the buff came (the first request while there was none): the clock of the shake
    float left() const;  // seconds until the last request ends

private:
    struct Request { float start, seconds; };
    std::vector<Request> requests_;
    float now_ = 0, began_ = 0;
};

// What the level does. The curves are the game's CurveFloat assets, evaluated at the level as the buff's FloatCurve magnitudes
// (its GameplayEffect level is GetConcussLevel, set by UpdateConcussBuff) and as the FXC's curves are.
namespace concussion {
    // Buff_Global_Concuss: MovementSlow, added (Curve_Global_Concuss_MovementSlow); FiringRateModifier and SpreadRecoveryModifier,
    // multiplied (Curve_Global_Concuss_FireRate_Prototype, Curve_Global_Concuss_SpreadRecovery_Prototype); ZoomDisabled 1;
    // DashSpeedMultiplier at most 0.5; MinimapBlinded 1.
    float movementSlow(float level);
    float fireRate(float level);
    float spreadRecovery(float level);
    constexpr float kDashSpeed = .5f;
    // The speed multiplied by this. Our choice: 1 + MovementSlow. The attribute starts at 0 and the buff adds to it; the native code
    // that reads it is not decompiled.
    float speed(float level);

    // FXC_Global_ConcussedWavy_Prototype, UpdateMaterialParameters: Concuss_Fullscreen of Concuss_Post (the post process),
    // Concuss_Border of the border in front of the camera, and Screen_Alpha of the flat overlay, shown only while it is above 0.
    float fullscreen(float level);  // Curve_Global_ConcussedWavy_FullScreen
    float border(float level);      // Curve_Global_ConcussedWavy_Border
    float blind(float level);       // Curve_Global_ConcussedWavy_BlindAmount
    // the FXC posts Play_Buff_Concuss_Base_Sweep once when the level reaches this (FadeOutAudioPlaying)
    constexpr float kFadeSound = .85f;

    // CameraShake_Global_Concussed: one oscillation per axis, played from when the buff came, whose amplitude the Blueprint sets
    // every frame to (1 - level) times its base, times GetScopeAdjustmentMultiplier (1 without zoom, which the buff disables).
    // Degrees of pitch, yaw and roll. As UE's FFOscillator: amplitude * sin(offset + seconds * frequency), the frequency in
    // radians per second. Pitch and roll start at EOO_OffsetMax, a value of Riot's that stock UE does not have: our reading is the
    // peak, pi / 2. Yaw has the default, EOO_OffsetRandom: our choice, 0.
    struct Shake { float pitch = 0, yaw = 0, roll = 0; };
    Shake shake(float level, float seconds);
}
