// The window on a Mac, as the HWND that Direct3D (DXMT) draws in, and what the person does to it. Everything here is for the main thread.
#pragma once
#include <string>

using HWND = void*;  // as in windows.h, which cannot be together with AppKit

// In points; null when there is no screen. full: without borders, over the whole main screen. It is only seen after showMacWindow.
HWND openMacWindow(const std::string& title, int width, int height, bool full = false, bool seen = true);
void showMacWindow(HWND window, bool takesFocus);
bool pumpMacWindow(HWND window);  // for who only looks: false once it was closed (or with Cmd+Q)
void closeMacWindow(HWND window);
void macWindowSize(HWND window, int& width, int& height);  // in pixels
void macScreenSize(int& width, int& height);               // of the main one, in points
float macWindowScale(HWND window);                         // pixels in each point
bool macWindowHasFocus(HWND window);

// One thing that happened. Keys with the numbers of Windows (platform/virtual_keys.h), places in pixels from the top left corner.
struct MacEvent {
    enum Kind { KeyDown, KeyUp, Text, MouseAt, MouseBy, ButtonDown, ButtonUp, Wheel, Focus, Blur, Resize, Close } kind;
    int key = 0;          // of the keyboard, or the button of the mouse
    bool repeats = false;  // the key was already down
    int x = 0, y = 0;      // where, how far the hand went, the turns of the wheel (y, up) or the new size
    unsigned text = 0;     // UTF-16
};
bool nextMacEvent(HWND window, MacEvent& e);  // false: nothing else for now
bool isMacKeyDown(int key);                   // any key or button, while the window has the focus
void holdMacMouse(HWND window, bool held);    // held: it stays in the middle of the window, unseen, and only MouseBy says what it does
void hideMacMouse(bool hidden);
void shapeMacMouse(int shape);                // 0 arrow, 1 text, 2 hand
void macMousePlace(int& x, int& y);           // on the screen, in pixels of the window it is over
void macPlaceInWindow(HWND window, int& x, int& y);
void showMacMessage(const std::string& text, const std::string& title, bool isError);
bool trashWithMac(const std::string& path);   // false: it stayed where it was
bool openWithMac(const std::string& path);    // a file or a folder, with what the Mac opens it with
