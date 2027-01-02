// VAL_POLLING: the real game while a mouse of 0, 1000, 4000 and 8000 Hz moves, with the buffer of RawMouse off and on. docs/TESTING.md.
#pragma once
#include <windows.h>
#include <atomic>
#include <string>
#include <thread>
#include <vector>

class PollingRun {
public:
    PollingRun(HWND window, double seconds) : window_(window), seconds_(seconds) {}
    ~PollingRun() { stop(); }

    struct Frame {
        double gap = 0, pump = 0, keys = 0;  // ms: since the frame before, the messages and the mouse, the keys
        long counts = 0;  // of the mouse, to the sides, without sign
    };
    bool step(const Frame& frame);  // once per frame; false: it ended
    bool moving() const { return run_ >= 0; }  // the window is in front and the mouse is of this test
    bool buffered() const { return run_ % 2 == 1; }
    const std::string& results() const { return results_; }

private:
    void start();
    void stop();
    void send(int rate);
    void tell();

    HWND window_;
    double seconds_, asked_ = 0, from_ = 0;  // from_: when this run began
    int run_ = -1;
    std::thread sender_;
    std::atomic<bool> stops_ = false;
    std::atomic<long> sent_ = 0;
    long received_ = 0;
    std::vector<double> gaps_, pumps_, keys_;
    std::string results_;
};
