#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "engine/core/raw_mouse.h"
#include <algorithm>
#include <chrono>
#include <utility>

namespace {
    constexpr size_t kBlocks = 512;  // readings in one go: what 8000 Hz brings in 64 ms
    constexpr size_t kLargest = 1 << 20;  // bytes; no reading of a mouse is near it
    constexpr std::chrono::milliseconds kLongest{1};  // see pump

    void dispatch(const MSG& m) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
}

void RawMouse::add(const RAWINPUT& reading) {
    // a position, as in remote desktop, is not a movement
    if (reading.header.dwType != RIM_TYPEMOUSE || reading.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) return;
    x += reading.data.mouse.lLastX;
    y += reading.data.mouse.lLastY;
}

void RawMouse::addBatch(const void* blocks, size_t bytes, UINT count) {
    const auto* at = static_cast<const std::byte*>(blocks);
    for (; count && bytes >= sizeof(RAWINPUTHEADER); count--) {
        const auto& reading = *reinterpret_cast<const RAWINPUT*>(at);
        const size_t size = reading.header.dwSize;
        if (size < sizeof(RAWINPUTHEADER) || size > bytes) return;
        if (size >= offsetof(RAWINPUT, data) + sizeof(RAWMOUSE)) add(reading);
        // NEXTRAWINPUTBLOCK, which needs a type that windows.h does not have
        const size_t next = std::min((size + 7) & ~size_t(7), bytes);
        at += next;
        bytes -= next;
    }
}

bool RawMouse::drain(Reader reader) {
    if (buffer_.empty()) buffer_.resize(kBlocks * sizeof(RAWINPUT) / sizeof(uint64_t));
    while (true) {
        const size_t bytes = buffer_.size() * sizeof(uint64_t);
        UINT size = UINT(bytes);
        const UINT count = reader(reinterpret_cast<RAWINPUT*>(buffer_.data()), &size, sizeof(RAWINPUTHEADER));
        if (!count) return true;
        if (count != UINT(-1)) {
            addBatch(buffer_.data(), bytes, count);
            continue;  // there may be more
        }
        if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || bytes >= kLargest) return false;
        buffer_.resize(std::min(std::max<size_t>(size, bytes * 2), kLargest) / sizeof(uint64_t));
    }
}

void RawMouse::read(LPARAM message) {
    RAWINPUT reading;
    UINT size = sizeof reading;
    if (GetRawInputData(reinterpret_cast<HRAWINPUT>(message), RID_INPUT, &reading, &size, sizeof(RAWINPUTHEADER)) != UINT(-1)) add(reading);
}

void RawMouse::pump(bool buffered) {
    MSG m;
    if (!buffered) {
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) dispatch(m);
        return;
    }
    // First all the readings that are waiting, together. Then the other messages in their order, until the mouse reports again: a fast one always
    // has another reading, and the frame would wait for it to stop. What comes after that one stays for the next frame, where drain goes first.
    // Never with a range of messages in PeekMessage: to Windows, who leaves some out has stopped answering, and after 5 s without the focus it
    // puts a frozen image in the place of the window.
    const bool taken = drain();
    // Windows also sends the cursor moving, which only matters to the menus: of several in a row the last one is enough, always before the
    // click that comes after it.
    MSG moved{};
    const auto start = std::chrono::steady_clock::now();
    while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
        if (m.message == WM_MOUSEMOVE || m.message == WM_NCMOUSEMOVE) {
            moved = m;
            if (std::chrono::steady_clock::now() - start > kLongest) break;  // they come faster than they are taken: the rest is for the next frame
            continue;
        }
        if (moved.message && m.message != WM_INPUT) dispatch(std::exchange(moved, MSG{}));
        dispatch(m);
        if (taken && m.message == WM_INPUT) break;  // if Windows did not give them together, they are taken one by one
    }
    if (moved.message) dispatch(moved);
}
