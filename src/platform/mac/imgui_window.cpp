// The part of Dear ImGui that on Windows is backends/imgui_impl_win32.cpp: the mouse, the keys and the text that the window receives.
#include <windows.h>
#include <windowsx.h>
#include <imgui.h>
#include <imgui_impl_win32.h>
#include "platform/mac/window.h"

namespace {
    HWND window = nullptr;
    LONGLONG before = 0;
    int shape = -1;

    ImGuiKey keyOf(int k) {
        if (k >= 'A' && k <= 'Z') return ImGuiKey(ImGuiKey_A + (k - 'A'));
        if (k >= '0' && k <= '9') return ImGuiKey(ImGuiKey_0 + (k - '0'));
        if (k >= VK_F1 && k <= VK_F12) return ImGuiKey(ImGuiKey_F1 + (k - VK_F1));
        if (k >= VK_NUMPAD0 && k <= VK_NUMPAD9) return ImGuiKey(ImGuiKey_Keypad0 + (k - VK_NUMPAD0));
        switch (k) {
            case VK_TAB: return ImGuiKey_Tab;
            case VK_LEFT: return ImGuiKey_LeftArrow;
            case VK_RIGHT: return ImGuiKey_RightArrow;
            case VK_UP: return ImGuiKey_UpArrow;
            case VK_DOWN: return ImGuiKey_DownArrow;
            case VK_PRIOR: return ImGuiKey_PageUp;
            case VK_NEXT: return ImGuiKey_PageDown;
            case VK_HOME: return ImGuiKey_Home;
            case VK_END: return ImGuiKey_End;
            case VK_INSERT: return ImGuiKey_Insert;
            case VK_DELETE: return ImGuiKey_Delete;
            case VK_BACK: return ImGuiKey_Backspace;
            case VK_SPACE: return ImGuiKey_Space;
            case VK_RETURN: return ImGuiKey_Enter;
            case VK_ESCAPE: return ImGuiKey_Escape;
            case VK_OEM_1: return ImGuiKey_Semicolon;
            case VK_OEM_2: return ImGuiKey_Slash;
            case VK_OEM_3: return ImGuiKey_GraveAccent;
            case VK_OEM_4: return ImGuiKey_LeftBracket;
            case VK_OEM_5: return ImGuiKey_Backslash;
            case VK_OEM_6: return ImGuiKey_RightBracket;
            case VK_OEM_7: return ImGuiKey_Apostrophe;
            case VK_OEM_PLUS: return ImGuiKey_Equal;
            case VK_OEM_COMMA: return ImGuiKey_Comma;
            case VK_OEM_MINUS: return ImGuiKey_Minus;
            case VK_OEM_PERIOD: return ImGuiKey_Period;
            case VK_DECIMAL: return ImGuiKey_KeypadDecimal;
            case VK_DIVIDE: return ImGuiKey_KeypadDivide;
            case VK_MULTIPLY: return ImGuiKey_KeypadMultiply;
            case VK_SUBTRACT: return ImGuiKey_KeypadSubtract;
            case VK_ADD: return ImGuiKey_KeypadAdd;
            case VK_LWIN: return ImGuiKey_LeftSuper;
            case VK_RWIN: return ImGuiKey_RightSuper;
        }
        return ImGuiKey_None;
    }

    void modifiers(ImGuiIO& io) {
        io.AddKeyEvent(ImGuiMod_Ctrl, isMacKeyDown(VK_CONTROL));
        io.AddKeyEvent(ImGuiMod_Shift, isMacKeyDown(VK_SHIFT));
        io.AddKeyEvent(ImGuiMod_Alt, isMacKeyDown(VK_MENU));
        io.AddKeyEvent(ImGuiMod_Super, isMacKeyDown(VK_LWIN) || isMacKeyDown(VK_RWIN));
    }
}

bool ImGui_ImplWin32_Init(void* hwnd) {
    window = hwnd;
    valClock(&before);
    shape = -1;
    ImGui::GetIO().BackendPlatformName = "ValEngine for Mac";
    ImGui::GetIO().BackendFlags |= ImGuiBackendFlags_HasMouseCursors;
    return true;
}

void ImGui_ImplWin32_Shutdown() {
    ImGui::GetIO().BackendPlatformName = nullptr;
    ImGui::GetIO().BackendFlags &= ~ImGuiBackendFlags_HasMouseCursors;
    window = nullptr;
}

void ImGui_ImplWin32_NewFrame() {
    ImGuiIO& io = ImGui::GetIO();
    int w = 0, h = 0;
    macWindowSize(window, w, h);
    io.DisplaySize = {float(w), float(h)};
    LONGLONG t;
    valClock(&t);
    io.DeltaTime = std::max(float(double(t - before) * 1e-9), 1e-6f);
    before = t;
    const ImGuiMouseCursor c = ImGui::GetMouseCursor();
    const int now = c == ImGuiMouseCursor_TextInput ? 1 : c == ImGuiMouseCursor_Hand ? 2 : 0;
    if (now != shape) shapeMacMouse(shape = now);
}

LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT m, WPARAM w, LPARAM l) {
    if (!ImGui::GetCurrentContext()) return 0;
    ImGuiIO& io = ImGui::GetIO();
    const auto button = [&](int which, bool isDown) {
        io.AddMouseButtonEvent(which, isDown);
        return 0;
    };
    switch (m) {
        case WM_MOUSEMOVE:
            io.AddMousePosEvent(float(GET_X_LPARAM(l)), float(GET_Y_LPARAM(l)));
            return 0;
        case WM_LBUTTONDOWN: return button(0, true);
        case WM_LBUTTONUP: return button(0, false);
        case WM_RBUTTONDOWN: return button(1, true);
        case WM_RBUTTONUP: return button(1, false);
        case WM_MBUTTONDOWN: return button(2, true);
        case WM_MBUTTONUP: return button(2, false);
        case WM_XBUTTONDOWN: return button(HIWORD(w) == 1 ? 3 : 4, true);
        case WM_XBUTTONUP: return button(HIWORD(w) == 1 ? 3 : 4, false);
        case WM_MOUSEWHEEL:
            io.AddMouseWheelEvent(0, float(GET_WHEEL_DELTA_WPARAM(w)) / WHEEL_DELTA);
            return 0;
        case WM_KEYDOWN:
        case WM_KEYUP:
        case WM_SYSKEYDOWN:
        case WM_SYSKEYUP: {
            const bool isDown = m == WM_KEYDOWN || m == WM_SYSKEYDOWN;
            modifiers(io);
            if (w == WPARAM(VK_SHIFT) || w == WPARAM(VK_CONTROL) || w == WPARAM(VK_MENU)) {
                constexpr struct { int key; ImGuiKey to; } kSides[] = {{VK_LSHIFT, ImGuiKey_LeftShift}, {VK_RSHIFT, ImGuiKey_RightShift},
                    {VK_LCONTROL, ImGuiKey_LeftCtrl}, {VK_RCONTROL, ImGuiKey_RightCtrl}, {VK_LMENU, ImGuiKey_LeftAlt}, {VK_RMENU, ImGuiKey_RightAlt}};
                for (const auto& s : kSides)
                    if (isMacKeyDown(s.key) != ImGui::IsKeyDown(s.to)) io.AddKeyEvent(s.to, isMacKeyDown(s.key));
            } else if (const ImGuiKey k = keyOf(int(w)); k != ImGuiKey_None) io.AddKeyEvent(k, isDown);
            return 0;
        }
        case WM_CHAR:
            io.AddInputCharacterUTF16(ImWchar16(w));
            return 0;
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
            io.AddFocusEvent(m == WM_SETFOCUS);
            return 0;
    }
    return 0;
}
