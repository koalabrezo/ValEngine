// The game window and what the person does to it. Windows calls windowProc, so its state is a single global: ui.
#pragma once
#include "engine/core/raw_mouse.h"
#include <windows.h>
#include <string>
#include <vector>

class Renderer;

struct UiState {
    enum class ChatKey { Back, Enter, Escape, Tab, Up, Down };
    Renderer* renderer = nullptr;
    bool quit = false, menuOpen = false, shopOpen = false,  // shopOpen: the buy menu
        chatTyping = false, focused = true, ready = false;
    RawMouse mouse;
    long wheel[2]{};  // turns up and down since the last frame
    std::string chatChars;
    int chatWaits = 0;  // the key that opened the chat, until it is released: its message may come after the chat is already open
    std::vector<ChatKey> chatKeys;
    int captureAction = -1, captureSlot = 0;  // key being chosen in the menu
    bool captureReleased = false;
    int captureRest = 0;  // frames in which the mouse button just chosen is not yet a click of the menu
    bool holdsEscape = false;  // a list, a question or a text being written takes the Esc
    std::wstring dropped;  // a file let go over the window; whoever takes it empties it
    bool unattended = false;  // a test: nothing may open another window, or touch the mouse and the clipboard
};

extern UiState ui;

std::wstring windowText(const std::string& text);

// Borderless full screen on the main monitor, or a small window that can be resized.
HWND createWindow(HINSTANCE instance, bool full);
bool isFull(HWND window);

struct Monitor {
    HMONITOR handle;
    RECT area;
    int number;  // the one Windows gives it
    bool isMain;
};
std::vector<Monitor> monitors();  // in the order of their numbers
// From one to the other. monitor: the number of the one where it goes, or the main one when that is not connected; 0: where it is
void setFull(HWND window, bool full, int monitor = 0);
