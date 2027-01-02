#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "engine/core/held_cursor.h"
#include <algorithm>

RECT HeldCursor::pointIn(const RECT& area, POINT at) {
    const LONG x = std::clamp(at.x, area.left, area.right - 1), y = std::clamp(at.y, area.top, area.bottom - 1);
    return {x, y, x + 1, y + 1};
}

void HeldCursor::hold(HWND window) {
    RECT area;
    if (!GetClientRect(window, &area) || IsRectEmpty(&area)) return release(window);
    MapWindowPoints(window, nullptr, reinterpret_cast<POINT*>(&area), 2);
    POINT at{place_.left, place_.top};
    if (!holds_ && !GetCursorPos(&at)) at = {(area.left + area.right) / 2, (area.top + area.bottom) / 2};
    const RECT wanted = pointIn(area, at);
    if (RECT now; !holds_ || !GetClipCursor(&now) || !EqualRect(&now, &wanted)) ClipCursor(&wanted);
    place_ = wanted;
    holds_ = true;
    // every frame: it does not move, so no message of Windows comes to hide it again after the interface changes its shape
    SetCursor(nullptr);
}

void HeldCursor::release(HWND window) {
    if (!holds_) return;
    holds_ = false;
    ClipCursor(nullptr);
    if (GetForegroundWindow() != window) return;
    // what Windows would only say when it moves: its shape, and where it is
    SendMessageW(window, WM_SETCURSOR, WPARAM(window), MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
    POINT at{place_.left, place_.top};
    if (ScreenToClient(window, &at)) PostMessageW(window, WM_MOUSEMOVE, 0, MAKELPARAM(at.x, at.y));
}
