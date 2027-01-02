// Time in seconds and the frame rate limiter.
#pragma once
#include "engine/core/frame_schedule.h"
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
        const double start = schedule_.next(n, fps);
        const double sleep = start - n - 0.0007;
        if (t_ && sleep > 0) {
            LARGE_INTEGER d;
            d.QuadPart = -LONGLONG(sleep * 1e7);
            if (SetWaitableTimer(t_, &d, 0, nullptr, nullptr, FALSE)) WaitForSingleObject(t_, 1000);
        }
        while (now() < start) YieldProcessor();
    }

private:
    HANDLE t_;
    FrameSchedule schedule_;
};
