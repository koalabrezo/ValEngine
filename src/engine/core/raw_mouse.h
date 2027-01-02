// The mouse as the device counts it, and the messages of the window, which bring it. A mouse of 8000 Hz has many readings in a frame: with
// the buffer they are taken together, and not one message at a time. The counts are only added up: nothing here smooths, scales or drops them.
#pragma once
#include <windows.h>
#include <cstddef>
#include <cstdint>
#include <vector>

class RawMouse {
public:
    using Reader = UINT(WINAPI*)(PRAWINPUT, PUINT, UINT);  // GetRawInputBuffer, or the one of a test

    long x = 0, y = 0;  // counts since the last frame

    // Every message that is waiting, once per frame. The game always reads with the buffer, as VALORANT does since 11.06; without it is only for the
    // tests to compare. Changing between two calls loses nothing: a reading is always in only one place.
    void pump(bool buffered = true);
    void read(LPARAM message);  // the reading of a WM_INPUT, for the window
    bool drain(Reader reader = GetRawInputBuffer);  // all the ones that are waiting; false: Windows did not give them
    void addBatch(const void* blocks, size_t bytes, UINT count);  // blocks: aligned to 8 bytes, as Windows writes them
    void add(const RAWINPUT& reading);

private:
    std::vector<uint64_t> buffer_;  // not of bytes, for the alignment
};
