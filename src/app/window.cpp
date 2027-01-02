#include "app/window.h"
#include <shellapi.h>
#include "engine/render/renderer.h"
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <windowsx.h>
#include <utility>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

UiState ui;

static int keyCode(UINT key, UINT scan, bool extended) {
    if (key == VK_SHIFT) key = MapVirtualKeyW(scan, MAPVK_VSC_TO_VK_EX);
    if (key == VK_CONTROL) key = extended ? VK_RCONTROL : VK_LCONTROL;
    if (key == VK_MENU) key = extended ? VK_RMENU : VK_LMENU;
    if (key == VK_RETURN && extended) return kNumpadEnter;
    return key > 0 && key < 255 ? int(key) : 0;
}

static int mediaKey(LPARAM data) {
    switch (GET_APPCOMMAND_LPARAM(data)) {
    case APPCOMMAND_VOLUME_MUTE: return VK_VOLUME_MUTE;
    case APPCOMMAND_VOLUME_DOWN: return VK_VOLUME_DOWN;
    case APPCOMMAND_VOLUME_UP: return VK_VOLUME_UP;
    case APPCOMMAND_MEDIA_NEXTTRACK: return VK_MEDIA_NEXT_TRACK;
    case APPCOMMAND_MEDIA_PREVIOUSTRACK: return VK_MEDIA_PREV_TRACK;
    case APPCOMMAND_MEDIA_STOP: return VK_MEDIA_STOP;
    case APPCOMMAND_MEDIA_PLAY_PAUSE: return VK_MEDIA_PLAY_PAUSE;
    case APPCOMMAND_BROWSER_BACKWARD: return VK_BROWSER_BACK;
    case APPCOMMAND_BROWSER_FORWARD: return VK_BROWSER_FORWARD;
    case APPCOMMAND_BROWSER_REFRESH: return VK_BROWSER_REFRESH;
    case APPCOMMAND_BROWSER_STOP: return VK_BROWSER_STOP;
    case APPCOMMAND_BROWSER_SEARCH: return VK_BROWSER_SEARCH;
    case APPCOMMAND_BROWSER_FAVORITES: return VK_BROWSER_FAVORITES;
    case APPCOMMAND_BROWSER_HOME: return VK_BROWSER_HOME;
    case APPCOMMAND_LAUNCH_MAIL: return VK_LAUNCH_MAIL;
    case APPCOMMAND_LAUNCH_MEDIA_SELECT: return VK_LAUNCH_MEDIA_SELECT;
    case APPCOMMAND_LAUNCH_APP1: return VK_LAUNCH_APP1;
    case APPCOMMAND_LAUNCH_APP2: return VK_LAUNCH_APP2;
    default: return 0;
    }
}

// UI strings are UTF-8. Some native error messages still arrive in the system code page.
std::wstring windowText(const std::string& text) {
    if (text.empty()) return {};
    std::wstring result(text.size(), L'\0');
    const int length = int(text.size());
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), length, result.data(), length);
    if (!n) n = MultiByteToWideChar(CP_ACP, 0, text.data(), length, result.data(), length);
    result.resize(size_t(n));
    return result;
}

static LRESULT CALLBACK windowProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    const auto captureInput = [](int key) {
        if (!key || !ui.menuOpen || ui.captureAction < 0) return false;
        if (ui.captureInput) return true;
        if (keyModifier(key)) {
            if (!ui.captureModifier) ui.captureModifier = key;
            ui.captureMods |= keyModifier(key);
            return true;
        }
        int mods = ui.captureMods;
        if (!ui.unattended) for (int modifier : {VK_LCONTROL, VK_RCONTROL, VK_LSHIFT, VK_RSHIFT, VK_LMENU, VK_RMENU, VK_LWIN, VK_RWIN})
            if (GetAsyncKeyState(modifier) & 0x8000) mods |= keyModifier(modifier);
        ui.captureInput = makeBinding(key, mods);
        return true;
    };
    const auto keyboardDown = [&](int key) {
        if (!key) return false;
        ui.keyPressed[size_t(key)] = true;
        return captureInput(key);
    };
    if ((m == WM_KEYDOWN || m == WM_SYSKEYDOWN) && !(l & (1L << 30))) {
        const int key = keyCode(UINT(w), (UINT(l) >> 16) & 255, (l & (1L << 24)) != 0);
        if (key == VK_RETURN) ui.enterHeld = true;
        if (key == kNumpadEnter) ui.numpadEnterHeld = true;
        if (keyboardDown(key)) return 0;
    }
    if ((m == WM_KEYUP || m == WM_SYSKEYUP) && w == VK_RETURN)
        ((l & (1L << 24)) ? ui.numpadEnterHeld : ui.enterHeld) = false;
    if ((m == WM_KEYUP || m == WM_SYSKEYUP) && ui.captureAction >= 0 && ui.captureModifier) {
        const int key = keyCode(UINT(w), (UINT(l) >> 16) & 255, (l & (1L << 24)) != 0);
        if (key == ui.captureModifier && !ui.captureInput && ui.captureMods == keyModifier(key)) ui.captureInput = key;
        ui.captureMods &= ~keyModifier(key);
    }
    if (m == WM_APPCOMMAND && keyboardDown(mediaKey(l))) return TRUE;
    if (m == WM_KEYUP && w == VK_SNAPSHOT && keyboardDown(VK_SNAPSHOT)) return 0;
    if (m == WM_MOUSEWHEEL && captureInput(GET_WHEEL_DELTA_WPARAM(w) < 0 ? kWheelDown : kWheelUp)) return 0;
    if ((m == WM_MBUTTONDOWN || m == WM_MBUTTONDBLCLK) && captureInput(VK_MBUTTON)) return 0;
    if (m == WM_LBUTTONDOWN && captureInput(VK_LBUTTON)) return 0;
    if (m == WM_RBUTTONDOWN && captureInput(VK_RBUTTON)) return 0;
    if (m == WM_XBUTTONDOWN && captureInput(GET_XBUTTON_WPARAM(w) == XBUTTON1 ? VK_XBUTTON1 : VK_XBUTTON2)) return TRUE;
    // Releasing a key or button always goes to the interface: if the window closed before that (Esc, click on the weapon), it
    // thought the key was still down and the search erased or swallowed what was typed.
    const bool released = m == WM_KEYUP || m == WM_SYSKEYUP || m == WM_LBUTTONUP || m == WM_RBUTTONUP || m == WM_MBUTTONUP
        || m == WM_XBUTTONUP || m == WM_KILLFOCUS || m == WM_SETFOCUS;
    if (m == WM_MBUTTONDOWN || m == WM_MBUTTONDBLCLK) ui.middlePressed = true;
    if (m == WM_KILLFOCUS) {
        ui.middlePressed = false;
        ui.captureInput = 0;
        ui.captureModifier = ui.captureMods = 0;
        ui.keyPressed = {};
        ui.enterHeld = ui.numpadEnterHeld = false;
        ui.menuKeyDown = false;
        ui.captureAction = -1;
    }
    if (ui.ready && m == WM_CHAR && (l & (1 << 30)) && !ImGui::GetIO().WantTextInput)
        return 0;  // a key that was already held does not start a search
    if (ui.ready && m == WM_MOUSEMOVE && ui.renderer->isStretched()) {
        // from the window to the screen of the resolution in use
        const Renderer& r = *ui.renderer;
        l = MAKELPARAM(int(float(GET_X_LPARAM(l)) * r.screenWidth() / r.windowWidth()), int(float(GET_Y_LPARAM(l)) * r.screenHeight() / r.windowHeight()));
    }
    if (ui.ready && (ui.menuOpen || ui.shopOpen || released) && ImGui_ImplWin32_WndProcHandler(h, m, w, l)) return 1;
    switch (m) {
        case WM_INPUT:
            {
                RAWINPUT ri;
                UINT n = sizeof ri;
                if (GetRawInputData(reinterpret_cast<HRAWINPUT>(l), RID_INPUT, &ri, &n, sizeof(RAWINPUTHEADER)) != UINT(-1)) {
                    if (ri.header.dwType == RIM_TYPEMOUSE) {
                        const RAWMOUSE& mouse = ri.data.mouse;
                        if (mouse.usButtonFlags & RI_MOUSE_MIDDLE_BUTTON_DOWN) captureInput(VK_MBUTTON);
                        if (mouse.usButtonFlags & RI_MOUSE_WHEEL)
                            captureInput(static_cast<SHORT>(mouse.usButtonData) < 0 ? kWheelDown : kWheelUp);
                        if (!(mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) {
                            ui.mouseX += mouse.lLastX;
                            ui.mouseY += mouse.lLastY;
                        }
                    } else if (ri.header.dwType == RIM_TYPEKEYBOARD && !(ri.data.keyboard.Flags & RI_KEY_BREAK)) {
                        const RAWKEYBOARD& key = ri.data.keyboard;
                        if (ui.captureAction >= 0) captureInput(keyCode(key.VKey, key.MakeCode, (key.Flags & RI_KEY_E0) != 0));
                    }
                }
                break;
            }
        case WM_KEYDOWN:
            return 0;
        case WM_SYSKEYDOWN:
            if (w == VK_F4) break;
            return 0;  // Alt and F10 are keys like the others: they do not open the window menu
        case WM_SYSKEYUP:
        case WM_SYSCHAR:
            return 0;
        case WM_MOUSEWHEEL:
            ui.wheel[GET_WHEEL_DELTA_WPARAM(w) < 0]++;
            return 0;
        case WM_SETFOCUS:
            ui.focused = true;
            return 0;
        case WM_KILLFOCUS:
            ui.focused = false;
            ui.menuOpen = true;
            ui.shopOpen = ui.holdsEscape = false;
            return 0;
        case WM_SIZE:
            if (ui.ready) ui.renderer->resize(LOWORD(l), HIWORD(l));
            return 0;
        case WM_SETCURSOR:
            if (LOWORD(l) == HTCLIENT && !ui.menuOpen && !ui.shopOpen) {
                SetCursor(nullptr);
                return TRUE;
            }
            break;
        case WM_DROPFILES: {
            wchar_t name[32768];
            if (DragQueryFileW(HDROP(w), 0, name, 32768)) ui.dropped = name;
            DragFinish(HDROP(w));
            return 0;
        }
        case WM_CLOSE:
            ui.quit = true;
            return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

HWND createWindow(HINSTANCE instance, bool full) {
    WNDCLASSEXW wc{sizeof wc};
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.lpszClassName = L"ValEngine";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    RegisterClassExW(&wc);
    const HWND made = full ? CreateWindowExW(0, wc.lpszClassName, L"ValEngine", WS_POPUP | WS_SYSMENU | WS_MINIMIZEBOX, 0, 0,
        GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), nullptr, nullptr, instance, nullptr)
        : CreateWindowExW(0, wc.lpszClassName, L"ValEngine", WS_OVERLAPPEDWINDOW, 80, 60, 1296, 759, nullptr, nullptr,
        instance, nullptr);
    if (made) DragAcceptFiles(made, TRUE);
    return made;
}
