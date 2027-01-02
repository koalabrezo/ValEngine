// The counts of the mouse: batches as Windows writes them, in every size, and the messages of the window around them. No mouse is moved.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include "engine/core/frame_stats.h"
#include "engine/core/held_cursor.h"
#include "engine/core/raw_mouse.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <string>
#include <utility>

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) failures++;
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

static RAWINPUT move(long x, long y, USHORT flags = MOUSE_MOVE_RELATIVE) {
    RAWINPUT r{};
    r.header.dwType = RIM_TYPEMOUSE;
    r.header.dwSize = sizeof r;
    r.data.mouse.usFlags = flags;
    r.data.mouse.lLastX = x;
    r.data.mouse.lLastY = y;
    return r;
}

// Smaller than a reading of the mouse, or of a size that is not a multiple of 8. What would be the movement has numbers that must not count.
static RAWINPUT other(DWORD type, DWORD size) {
    RAWINPUT r = move(1000, 1000);
    r.header.dwType = type;
    r.header.dwSize = size;
    return r;
}

// What GetRawInputBuffer gives: whole readings, one after the other, until the buffer is full.
static std::deque<RAWINPUT> waiting;
static int calls = 0;
static DWORD broken = 0;  // the error it gives, if any
static size_t written(std::byte* to, size_t room, UINT& count) {
    size_t used = 0;
    for (count = 0; !waiting.empty(); count++) {
        const DWORD size = waiting.front().header.dwSize;
        if (used + size > room) break;
        std::memcpy(to + used, &waiting.front(), std::min<size_t>(size, sizeof(RAWINPUT)));
        used += (size + 7) & ~7u;
        waiting.pop_front();
        if (used > room) used = room;
    }
    return used;
}
static UINT WINAPI fromWaiting(PRAWINPUT to, PUINT size, UINT header) {
    calls++;
    if (broken || header != sizeof(RAWINPUTHEADER) || reinterpret_cast<uintptr_t>(to) % 8) {
        SetLastError(broken ? broken : ERROR_INVALID_PARAMETER);
        return UINT(-1);
    }
    if (waiting.empty()) return 0;
    if (waiting.front().header.dwSize > *size) {
        *size = waiting.front().header.dwSize;
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return UINT(-1);
    }
    UINT count;
    written(reinterpret_cast<std::byte*>(to), *size, count);
    return count;
}

static RawMouse batch(const std::deque<RAWINPUT>& all, size_t cut = 0, UINT more = 0) {
    std::vector<uint64_t> room(all.size() * sizeof(RAWINPUT) / 8 + 8);
    waiting = all;
    UINT count;
    const size_t used = written(reinterpret_cast<std::byte*>(room.data()), room.size() * 8, count);
    RawMouse m;
    m.addBatch(room.data(), used - cut, count + more);
    return m;
}

// The messages the window got, in order: the moves with where they were, and the others by their number.
static std::string got;
static LRESULT CALLBACK windowProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_MOUSEMOVE) got += "m" + std::to_string(LOWORD(l)) + " ";
    else if (m == WM_LBUTTONDOWN) got += "down ";
    else if (m == WM_LBUTTONUP) got += "up ";
    else if (m == WM_KEYUP) got += "key ";
    else if (m == WM_MOUSEWHEEL) got += "wheel ";
    else return DefWindowProcW(h, m, w, l);
    return 0;
}

int main() {
    RawMouse m = batch({move(3, -4), move(-10, 1), move(0, 7)});
    check(m.x == -7 && m.y == 4, "adds the movements, each one once");
    m = batch({move(5, 5), move(30000, 30000, MOUSE_MOVE_ABSOLUTE),
        move(20000, 20000, MOUSE_MOVE_ABSOLUTE | MOUSE_VIRTUAL_DESKTOP), move(1, 2)});
    check(m.x == 6 && m.y == 7, "a position is not a movement, and the ones after it count");
    m = batch({other(RIM_TYPEKEYBOARD, sizeof(RAWINPUTHEADER) + sizeof(RAWKEYBOARD)), move(1, 1), other(RIM_TYPEHID, 37), move(2, 2),
        other(RIM_TYPEHID, 41), move(4, 4)});
    check(m.x == 7 && m.y == 7, "keyboards and other devices in the middle, of any size");
    m = batch({move(1, 1), move(2, 2)}, 8);
    check(m.x == 1 && m.y == 1, "does not read past the end of the buffer");
    m = batch({move(1, 1)}, 0, 5);
    check(m.x == 1 && m.y == 1, "nor more than what is there");
    m = batch({move(1, 1), other(RIM_TYPEMOUSE, 8), move(2, 2)});
    check(m.x == 1 && m.y == 1, "a reading smaller than its own header ends the batch, instead of going on forever");

    // a second of 8000 Hz at 500, 60 and 1 FPS: the last ones do not fit in the first buffer
    for (const int fps : {500, 60, 1}) {
        RawMouse mouse;
        long x = 0, y = 0, sumX = 0, sumY = 0;
        bool read = true;
        calls = 0;
        for (int k = 0; k < 8000; k++) {
            const long dx = k * 7 % 23 - 11, dy = k * 5 % 17 - 9;
            waiting.push_back(move(dx, dy));
            x += dx;
            y += dy;
            if ((k + 1) % (8000 / fps) && k != 7999) continue;
            read = mouse.drain(fromWaiting) && read;
            sumX += std::exchange(mouse.x, 0);
            sumY += std::exchange(mouse.y, 0);
        }
        std::printf("     %d FPS: %ld %ld of %ld %ld in %d calls\n", fps, sumX, sumY, x, y, calls);
        check(read && sumX == x && sumY == y && waiting.empty(), "8000 Hz: no count lost or added");
    }
    {
        RawMouse mouse;
        waiting = {move(2, 3), other(RIM_TYPEHID, 200000), move(4, 5)};
        check(mouse.drain(fromWaiting) && mouse.x == 6 && mouse.y == 8 && waiting.empty(), "the buffer grows for a reading that does not fit");
        waiting = {move(2, 3), other(RIM_TYPEHID, 1 << 24)};
        check(!mouse.drain(fromWaiting) && mouse.x == 8, "but not for any size, and what came before it counts");
        waiting = {move(1, 1)};
        broken = ERROR_INVALID_FUNCTION;
        calls = 0;
        check(!mouse.drain(fromWaiting) && calls == 1 && mouse.x == 8, "an error ends it, without counting anything");
        // the setting changes, or the buffer fails: a reading was either in the batch or comes in its message
        for (const RAWINPUT& r : waiting) mouse.add(r);
        waiting.clear();
        broken = 0;
        check(mouse.drain(fromWaiting) && mouse.x == 9 && mouse.y == 12, "from one way to the other, each reading counts once");
    }

    const auto held = [](const RECT& area, POINT at, LONG x, LONG y) {
        const RECT p = HeldCursor::pointIn(area, at);
        return p.left == x && p.top == y && p.right == x + 1 && p.bottom == y + 1;
    };
    const RECT left{-1920, 0, 0, 1080};  // a monitor to the left of the main one
    check(held(left, {-500, 300}, -500, 300), "the cursor is held where it is");
    check(held(left, {40, -7}, -1, 0) && held(left, {-3000, 1080}, -1920, 1079), "or on the nearest point of the window");

    std::vector<double> times(2000, 2.);
    times[7] = 12;
    times[1500] = 8;
    const auto nearby = [](double a, double b) { return std::abs(a - b) < 1e-9; };
    const FrameStats some = FrameStats::of(times), one = FrameStats::of({4});
    check(nearby(some.mean, (1998 * 2 + 12 + 8) / 2000.) && some.longest == 12 && some.p99 == 2, "mean and longest time of a list");
    check(nearby(some.low1, (18 * 2 + 12 + 8) / 20.) && nearby(some.low01, 10), "the slowest 1% and .1%");
    check(one.mean == 4 && one.low01 == 4 && one.p99 == 4 && FrameStats::of({}).longest == 0, "with one time, or none");

    // the window: a real queue of Windows, with messages only for it
    WNDCLASSEXW wc{sizeof wc};
    wc.lpfnWndProc = windowProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"RawMouseTests";
    RegisterClassExW(&wc);
    const HWND window = CreateWindowExW(0, wc.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, wc.hInstance, nullptr);
    check(window != nullptr, "a window that is not seen");
    const auto post = [&] {
        for (int k = 1; k <= 20; k++) PostMessageW(window, WM_MOUSEMOVE, 0, MAKELPARAM(k, 0));
        PostMessageW(window, WM_LBUTTONDOWN, 0, 0);
        PostMessageW(window, WM_LBUTTONUP, 0, 0);
        for (int k = 21; k <= 40; k++) PostMessageW(window, WM_MOUSEMOVE, 0, MAKELPARAM(k, 0));
        PostMessageW(window, WM_KEYUP, 'A', 0);
        PostMessageW(window, WM_MOUSEWHEEL, 0, 0);
        PostMessageW(window, WM_MOUSEMOVE, 0, MAKELPARAM(41, 0));
        got.clear();
    };
    RawMouse mouse;
    post();
    for (int k = 0; k < 50; k++) mouse.pump(true);  // a slow computer may leave some moves for the next call
    std::printf("     %s\n", got.c_str());
    check(got.find("m20 down up ") != got.npos && got.find("m40 key wheel m41 ") != got.npos, "a click finds the mouse where it was, and nothing changes places");
    check(got.size() < 100, "moves in a row come as one");
    post();
    mouse.pump(false);
    check(got.find("m1 m2 m3 ") == 0 && got.ends_with("m40 key wheel m41 "), "without the buffer, every message comes as Windows gives it");
    got.clear();
    mouse.pump(true);
    mouse.pump(false);
    check(got.empty() && mouse.x == 0 && mouse.y == 0, "and nothing is left over");
    DestroyWindow(window);

    // Windows gives up on a window after 5 s; it does not do it with the ones of HWND_MESSAGE
    const HWND top = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, wc.lpszClassName, L"", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, wc.hInstance, nullptr);
    bool hung = !top;
    for (const ULONGLONG start = GetTickCount64(); !hung && GetTickCount64() - start < 8000; Sleep(4)) {
        mouse.pump(true);
        hung = IsHungAppWindow(top);
    }
    check(!hung, "Windows never takes the game for one that stopped answering");
    DestroyWindow(top);
    std::printf("%d failures\n", failures);
    return failures != 0;
}
