// Time in seconds, the frame rate limiter and where the power comes from.
#pragma once
#include <windows.h>

inline double now() {
    static const double f = [] {
        LARGE_INTEGER q;
        QueryPerformanceFrequency(&q);
        return 1.0 / double(q.QuadPart);
    }();
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return double(t.QuadPart) * f;
}

// Waits on the timer and completes the end with a short busy wait.
class Limiter {
public:
    Limiter() : t_(CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS)) {}
    ~Limiter() { if (t_) CloseHandle(t_); }

    void waitFor(float fps) {
        const double n = now();
        if (fps < 1) {
            next_ = n;
            return;
        }
        next_ += 1.0 / fps;
        if (next_ < n - 0.1 || next_ > n + 1.0) {
            next_ = n;
            return;
        }
        const double sleep = next_ - n - 0.0007;
        if (t_ && sleep > 0) {
            LARGE_INTEGER d;
            d.QuadPart = -LONGLONG(sleep * 1e7);
            if (SetWaitableTimer(t_, &d, 0, nullptr, nullptr, FALSE)) WaitForSingleObject(t_, 1000);
        }
        while (now() < next_) YieldProcessor();
    }

private:
    HANDLE t_;
    double next_ = 0;
};

// Whether the computer runs on its battery. Windows is only asked once a second.
class PowerSource {
public:
    void update() {
        const double n = now();
        if (pretends_ || n < next_) return;
        next_ = n + 1;
        SYSTEM_POWER_STATUS s;
        if (!GetSystemPowerStatus(&s)) return;
        hasBattery_ = s.BatteryFlag != 255 && !(s.BatteryFlag & 128);  // 255: not known, 128: none
        onBattery_ = hasBattery_ && !s.ACLineStatus;
    }
    void pretend() { pretends_ = hasBattery_ = onBattery_ = true; }  // for the tests
    bool hasBattery() const { return hasBattery_; }
    bool onBattery() const { return onBattery_; }

private:
    bool pretends_ = false, hasBattery_ = false, onBattery_ = false;
    double next_ = 0;
};
