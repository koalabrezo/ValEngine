#include "engine/render/low_latency.h"
#include "engine/core/frame_schedule.h"
#include <cstddef>
#include <cstdlib>
#include <type_traits>

// What is used of NVAPI, with the layout, the versions and the numbers of nvapi.h and nvapi_interface.h
// (https://github.com/NVIDIA/nvapi, MIT: third_party/licenses/NVAPI.txt).
namespace {
#pragma pack(push, 8)
    struct SleepMode {
        std::uint32_t version;
        std::uint8_t on, boost;
        std::uint32_t minimumIntervalUs;
        std::uint8_t useMarkersToOptimize, useMinQueueTime;
        std::uint8_t reserved[30];
    };

    struct SleepStatus {
        std::uint32_t version;
        std::uint8_t on, fullscreenVrr, panelVsync;
        std::uint32_t sleepIntervalUs;
        std::uint8_t gameSleeps, fullscreenFlip, multiplier, dynamicControl;
        std::uint32_t dynamicTargetUs;
        std::uint8_t reserved[114];
    };

    struct MarkerParams {
        std::uint32_t version;
        std::uint64_t frame;
        std::uint32_t marker;
        std::uint64_t reserved0;
        std::uint8_t reserved[56];
    };
#pragma pack(pop)
    static_assert(sizeof(SleepMode) == 44 && offsetof(SleepMode, minimumIntervalUs) == 8);
    static_assert(sizeof(SleepStatus) == 136 && offsetof(SleepStatus, sleepIntervalUs) == 8 && offsetof(SleepStatus, dynamicTargetUs) == 16);
    static_assert(sizeof(MarkerParams) == 88 && offsetof(MarkerParams, frame) == 8 && offsetof(MarkerParams, reserved0) == 24);

    // the three are of version 1
    template <class T> T fresh() {
        T t{};
        t.version = std::uint32_t(sizeof(T)) | 1u << 16;
        return t;
    }

    constexpr UINT kNvidia = 0x10DE;
    constexpr int kConfirmEvery = 30;  // frames

    bool refused() {
        char v[8]{};
        size_t n = 0;
        return getenv_s(&n, v, "VAL_NVAPI") == 0 && v[0] == '0';
    }
}

struct LowLatency::Driver {
    int(__cdecl* setSleepMode)(IUnknown*, SleepMode*);
    int(__cdecl* sleep)(IUnknown*);
    int(__cdecl* sleepStatus)(IUnknown*, SleepStatus*);
    int(__cdecl* setMarker)(IUnknown*, MarkerParams*);

    // null: this PC does not have it
    static const Driver* open() {
        // only the one of the system, never one left next to the game; it stays loaded until the end
        const HMODULE dll = LoadLibraryExW(L"nvapi64.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!dll) return nullptr;
        using Query = void*(__cdecl*)(unsigned);
        const auto query = reinterpret_cast<Query>(reinterpret_cast<void*>(GetProcAddress(dll, "nvapi_QueryInterface")));
        static Driver d;
        const auto find = [&](auto& function, unsigned id) {
            function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(query(id));
            return function != nullptr;
        };
        int(__cdecl* initialize)() = nullptr;
        if (!query || !find(initialize, 0x0150e828) || !find(d.setSleepMode, 0xac1ca9e0)
            || !find(d.sleep, 0x852cd1d2) || !find(d.sleepStatus, 0xaef96ca1) || !find(d.setMarker, 0xd9984c05) || initialize())
            return nullptr;
        return &d;
    }
};

LowLatency::~LowLatency() {
    // The driver library stays loaded until the process ends: it leaves objects of its own in the device, which Direct3D only releases after
    // this, and without the library the program crashed while closing.
    if (driver_ && mode_ != Mode::Off) want(Mode::Off, 0);
}

void LowLatency::init(ID3D11Device* device, UINT vendor) {
    if (driver_ || vendor != kNvidia || refused()) return;
    driver_ = Driver::open();
    if (!driver_) return;
    device_ = device;
    // a card without Reflex answers here with an error
    auto status = fresh<SleepStatus>();
    error_ = driver_->sleepStatus(device, &status);
    available_ = !error_;
}

void LowLatency::want(Mode mode, float fps) {
    if (!available_) return;
    // when off, the limit is of who calls
    const std::uint32_t interval = mode == Mode::Off ? 0 : frameIntervalUs(fps);
    if (asked_ && mode == mode_ && interval == interval_) return;
    const bool sameMode = asked_ && mode == mode_;
    asked_ = true;
    mode_ = mode;
    interval_ = interval;
    auto p = fresh<SleepMode>();
    p.on = mode != Mode::Off;
    p.boost = mode == Mode::Boost;
    p.minimumIntervalUs = interval;
    error_ = driver_->setSleepMode(device_.Get(), &p);
    accepted_ = !error_;
    if (sameMode && accepted_) return;  // only the limit changed: it goes on as it was
    confirmed_ = false;
    untilConfirm_ = 1;
}

// The panel of NVIDIA may have the last word, so what was asked does not say what is on.
void LowLatency::confirm() {
    if (--untilConfirm_ > 0) return;
    untilConfirm_ = kConfirmEvery;
    auto status = fresh<SleepStatus>();
    confirmed_ = accepted_ && mode_ != Mode::Off && !driver_->sleepStatus(device_.Get(), &status) && status.on;
}

void LowLatency::beginFrame() {
    if (!available_) return;
    const int result = driver_->sleep(device_.Get());
    sleeps_ = !result;
    if (result) error_ = result;
    if (mode_ != Mode::Off) confirm();
    frame_++;
    inFrame_ = true;
    mark(Mark::SimulationStart);
}

void LowLatency::mark(Mark m) {
    if (!inFrame_) return;
    auto p = fresh<MarkerParams>();
    p.frame = frame_;
    p.marker = std::uint32_t(m);
    driver_->setMarker(device_.Get(), &p);
    if (m == Mark::PresentEnd) inFrame_ = false;
}
