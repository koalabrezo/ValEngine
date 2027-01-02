// The cursor while the player looks around. Windows moves it with every reading of the mouse, and each time sends the window a message that is
// only for menus. Held on a single point it has nowhere to go. The raw counts, which turn the view, are not touched.
#pragma once
#include <windows.h>

class HeldCursor {
public:
    void hold(HWND window);  // once per frame while playing: hidden, where it was. Windows lets go of it by itself when another window comes
    void release(HWND window);  // nothing if it is not held

    static RECT pointIn(const RECT& area, POINT at);  // the nearest one; area: not empty

private:
    bool holds_ = false;
    RECT place_{};  // on the screen
};
