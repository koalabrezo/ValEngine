// NVIDIA Reflex: the driver holds the start of each frame so that it does not wait in line for the graphics card. Nothing of NVIDIA comes
// with the game: it is asked of the driver of the PC, and without one (another card, an old driver) everything here does nothing.
#pragma once
#include <cstdint>
#include <d3d11.h>
#include <wrl/client.h>

class LowLatency {
public:
    enum class Mode { Off, On, Boost };  // in the order of the setting; Boost: the clocks of the card stay up too
    enum class Mark : std::uint32_t { SimulationStart, SimulationEnd, RenderStart, RenderEnd, PresentStart, PresentEnd, InputSample };  // the values are of the driver

    LowLatency() = default;
    ~LowLatency();
    LowLatency(const LowLatency&) = delete;
    LowLatency& operator=(const LowLatency&) = delete;

    void init(ID3D11Device* device, UINT vendor);
    bool available() const { return available_; }
    void want(Mode mode, float fps);  // every frame; only what changed goes to the driver. fps: the limit, 0 none
    bool working() const { return confirmed_; }  // the driver accepted it, and says it is on
    bool limits() const { return confirmed_ && sleeps_; }  // the limit of the frame rate is kept by beginFrame
    // At the start of every frame, before reading the mouse, also when off: the limits of the NVIDIA panel apply here.
    void beginFrame();
    void mark(Mark m);  // only between beginFrame and PresentEnd
    int lastError() const { return error_; }  // of the driver; 0: none

private:
    void confirm();
    struct Driver;
    const Driver* driver_ = nullptr;
    Microsoft::WRL::ComPtr<ID3D11Device> device_;
    bool available_ = false, asked_ = false, accepted_ = false, confirmed_ = false, sleeps_ = false, inFrame_ = false;
    Mode mode_ = Mode::Off;
    std::uint32_t interval_ = 0;
    std::uint64_t frame_ = 0;
    int untilConfirm_ = 0, error_ = 0;
};
