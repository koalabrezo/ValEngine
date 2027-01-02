// Counts sent and counts received, and what reading them costs, with the same code as the game. Not a test of the list: it opens a small window,
// needs it in front and moves the cursor inside it. docs/TESTING.md says how to use it and what it does not prove.
//   polling_probe [fps] [seconds of each part]          sends known counts at 1000, 2000, 4000 and 8000 Hz
//   polling_probe real [fps] [seconds of each part]     sends nothing: counts what the mouse of the person brings
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include "app/frame_clock.h"
#include "engine/core/held_cursor.h"
#include "engine/core/raw_mouse.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <timeapi.h>
#include <utility>
#include <vector>

static RawMouse mouse;
static HeldCursor cursor;
static HWND window;
static POINT center;  // of the window, on the screen
static RECT inside;  // where the cursor may go
static long moves = 0, readings = 0;  // messages that got to the window

static LRESULT CALLBACK windowProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_MOUSEMOVE) moves++;
    if (m == WM_INPUT) {
        readings++;
        mouse.read(l);
    }
    return DefWindowProcW(h, m, w, l);
}

static bool inFront() { return GetForegroundWindow() == window; }

struct Sent { long x = 0, y = 0, events = 0; double seconds = 0; bool stopped = false; };

// Only while the window of the probe is in front: nothing goes to another program.
static void send(int rate, double seconds, Sent& sent) {
    const double start = now();
    for (double next = start; next < start + seconds; next += 1.0 / rate) {
        while (now() < next) YieldProcessor();
        if (!inFront()) {
            sent.stopped = true;
            break;
        }
        INPUT i{};
        i.type = INPUT_MOUSE;
        i.mi.dwFlags = MOUSEEVENTF_MOVE;
        // never back, for a lost one not to be hidden by another; and small, since Windows may accelerate the larger ones that a program sends
        i.mi.dx = 1 + sent.events % 3;
        i.mi.dy = 1 + sent.events % 2;
        if (SendInput(1, &i, sizeof i) != 1) continue;
        sent.x += i.mi.dx;
        sent.y += i.mi.dy;
        sent.events++;
    }
    sent.seconds = now() - start;
}

enum class Way { Off, On, Changing };  // the setting; Changing: another one in every frame

// rate 0: nothing is sent. held: the cursor, as the game does while playing; free, as in its menus. hitch: in the middle, a frame of that many seconds.
static bool measure(const char* name, int rate, Way way, bool held, float fps, double seconds, double hitch = 0) {
    if (held) cursor.hold(window);
    else {
        cursor.release(window);
        ClipCursor(&inside);
    }
    mouse.pump(true);
    mouse.x = mouse.y = 0;
    moves = readings = 0;
    Sent sent;
    std::atomic<bool> done = false;
    std::thread sender([&] {
        if (rate) send(rate, seconds, sent);
        else Sleep(DWORD(seconds * 1000));
        done = true;
    });
    Limiter limiter;
    std::vector<double> cost;
    long x = 0, y = 0;
    const double start = now();
    // a little longer than what is sent, for the last ones to arrive
    for (double end = 0; !end || now() < end;) {
        if (!end && done) end = now() + .1;
        limiter.waitFor(fps);
        if (hitch > 0 && now() - start > seconds / 2) Sleep(DWORD(std::exchange(hitch, 0) * 1000));
        const double before = now();
        mouse.pump(way == Way::On || (way == Way::Changing && cost.size() % 2));
        cost.push_back((now() - before) * 1000);
        x += std::exchange(mouse.x, 0);
        y += std::exchange(mouse.y, 0);
        if (held) cursor.hold(window);
        // a cursor stopped at the edge brings no message
        else if (POINT p; GetCursorPos(&p) && (std::abs(p.x - center.x) > 100 || std::abs(p.y - center.y) > 100)) SetCursorPos(center.x, center.y);
    }
    sender.join();
    const size_t n = cost.size();
    double sum = 0;
    for (const double c : cost) sum += c;
    std::sort(cost.begin(), cost.end());
    const char *ways[]{"off", "on", "changing"}, *place = held ? "held" : "free";
    const bool same = x == sent.x && y == sent.y;
    if (rate)
        std::printf("%-6s %5d Hz  %-8s cursor %s  sent %7.0f /s  counts sent %6ld %6ld  received %6ld %6ld  %s", name, rate, ways[int(way)], place,
            double(sent.events) / sent.seconds, sent.x, sent.y, x, y,
            sent.stopped ? "STOPPED: the window lost the focus" : same ? "same" : "DIFFERENT");
    else std::printf("%-6s %-8s cursor %s  counts %6ld %6ld  readings one by one %.0f /s", name, ways[int(way)], place, x, y, double(readings) / seconds);
    std::printf("  | input ms per frame: mean %.4f  99%% %.4f  longest %.4f  | moves to the window per frame %.2f\n", sum / double(n),
        cost[std::min(n - 1, n * 99 / 100)], cost.back(), double(moves) / double(n));
    std::fflush(stdout);
    return !sent.stopped && (!rate || same);
}

int main(int count, char** words) {
    const bool real = count > 1 && std::string(words[1]) == "real";
    const int first = real ? 2 : 1;
    const float fps = count > first ? float(std::atof(words[first])) : 500;
    const double seconds = std::clamp(count > first + 1 ? std::atof(words[first + 1]) : 3., .5, 60.);
    timeBeginPeriod(1);
    WNDCLASSEXW wc{sizeof wc};
    wc.lpfnWndProc = windowProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));  // IDC_ARROW
    wc.lpszClassName = L"PollingProbe";
    RegisterClassExW(&wc);
    window = CreateWindowExW(WS_EX_TOPMOST, wc.lpszClassName, L"polling_probe", WS_POPUP | WS_VISIBLE | WS_BORDER, 200, 200, 600, 400, nullptr, nullptr,
        wc.hInstance, nullptr);
    // as the game registers it
    const RAWINPUTDEVICE device{1, 2, 0, window};
    if (!window || !RegisterRawInputDevices(&device, 1, sizeof device)) {
        std::puts("ERROR the window or the mouse could not be used");
        return 2;
    }
    SetForegroundWindow(window);
    std::puts(real ? "Keep moving the mouse until the end." : "Do not touch the mouse until the end.");
    for (const double start = now(); !inFront() && now() - start < 15; Sleep(10)) mouse.pump(true);
    if (!inFront()) {
        std::puts("ERROR the window is not in front: click on it in the first 15 seconds");
        return 2;
    }
    POINT before;
    GetCursorPos(&before);
    GetWindowRect(window, &inside);
    center = {(inside.left + inside.right) / 2, (inside.top + inside.bottom) / 2};
    SetCursorPos(center.x, center.y);
    ClipCursor(&inside);
    for (const double start = now(); now() - start < .3; Sleep(5)) mouse.pump(true);
    bool ok = true;
    if (real) {
        for (const bool held : {false, true})
            for (const Way way : {Way::Off, Way::On}) ok = measure("real", 0, way, held, fps, seconds) && ok;
    } else {
        for (const int rate : {1000, 2000, 4000, 8000})
            for (const bool held : {false, true})
                for (const Way way : {Way::Off, Way::On}) ok = ok && measure("steady", rate, way, held, fps, seconds);
        ok = ok && measure("change", 8000, Way::Changing, true, fps, seconds);
        for (const bool held : {false, true})
            for (const Way way : {Way::Off, Way::On}) ok = ok && measure("hitch", 8000, way, held, fps, seconds, .5);
    }
    cursor.release(window);
    ClipCursor(nullptr);
    SetCursorPos(before.x, before.y);
    DestroyWindow(window);
    timeEndPeriod(1);
    std::puts(ok ? "ok" : "FAIL");
    return ok ? 0 : 1;
}
