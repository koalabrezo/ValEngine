// The game window and what the person does to it. Windows calls windowProc, so its state is a single global: ui.
#pragma once
#include "game/settings/keys.h"
#include <windows.h>
#include <array>
#include <string>

class Renderer;

struct UiState {
    Renderer* renderer = nullptr;
    bool quit = false, menuOpen = false, shopOpen = false,  // shopOpen: the buy menu
        focused = true, ready = false;
    long mouseX = 0, mouseY = 0;  // counts since the last frame
    long wheel[2]{};  // turns up and down since the last frame
    bool middlePressed = false;  // catches a complete click between frames
    int captureAction = -1, captureSlot = 0;  // key being chosen in the menu
    int captureInput = 0, captureModifier = 0, captureMods = 0;
    std::array<bool, kKeyCount> keyPressed{};
    bool enterHeld = false, numpadEnterHeld = false;
    bool captureReleased = false;
    bool menuKeyDown = false;
    int captureRest = 0;  // frames in which the mouse button just chosen is not yet a click of the menu
    bool holdsEscape = false;  // a list, a question or a text being written takes the Esc
    std::wstring dropped;  // a file let go over the window; whoever takes it empties it
    bool unattended = false;  // a test: nothing may open another window, or touch the mouse and the clipboard
};

extern UiState ui;

std::wstring windowText(const std::string& text);

// Borderless full screen on the main monitor, or a small window.
HWND createWindow(HINSTANCE instance, bool full);
