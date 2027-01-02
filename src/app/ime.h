#pragma once
#include <windows.h>

// Custom fields use the same caret as ImGui's InputText. Coordinates are in the rendered frame.
void imeCaret(float x, float y, float height);

// The window keeps its original Windows input context only while a field accepts text.
class WindowIme {
public:
    void open(HWND window);
    void update(bool allow);
    void blur();
    void close();
    bool consumes(UINT message, WPARAM key);

private:
    void place();
    HWND window_ = nullptr;
    HIMC context_ = nullptr;
    RECT caret_{};
    bool editing_ = false, composing_ = false;
};
