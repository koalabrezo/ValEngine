#include "app/window.h"
#include <shellapi.h>
#include "engine/render/renderer.h"
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <windowsx.h>
#include <algorithm>
#include <cwchar>
#include <utility>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

UiState ui;

static constexpr DWORD kFullStyle = WS_POPUP | WS_SYSMENU | WS_MINIMIZEBOX;
static constexpr int kWindowWide = 1296, kWindowHigh = 759;  // 1280 x 720, with the edges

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
    // Releasing a key or button always goes to the interface: if the window closed before that (Esc, click on the weapon), it
    // thought the key was still down and the search erased or swallowed what was typed.
    const bool released = m == WM_KEYUP || m == WM_SYSKEYUP || m == WM_LBUTTONUP || m == WM_RBUTTONUP || m == WM_MBUTTONUP
        || m == WM_XBUTTONUP || m == WM_KILLFOCUS || m == WM_SETFOCUS;
    if (ui.ready && m == WM_CHAR && (l & (1 << 30)) && !ui.chatTyping && !ImGui::GetIO().WantTextInput)
        return 0;  // a key that was already held does not start a search
    if (ui.ready && m == WM_MOUSEMOVE && ui.renderer->isStretched()) {
        // from the window to the screen of the resolution in use
        float x = float(GET_X_LPARAM(l)), y = float(GET_Y_LPARAM(l));
        ui.renderer->toScreen(x, y);
        l = MAKELPARAM(int(x), int(y));
    }
    if (ui.ready && (ui.menuOpen || ui.shopOpen || released) && ImGui_ImplWin32_WndProcHandler(h, m, w, l)) return 1;
    switch (m) {
        case WM_INPUT:
            ui.mouse.read(l);  // what the buffer did not take
            break;
        case WM_CHAR:
            if (ui.chatTyping && ui.chatWaits && (ui.chatWaits != VK_RETURN || (l & (1 << 30)))) return 0;
            if (ui.chatTyping && w >= 32 && w != 127) {
                // what is past the first 65536, as an emoji, comes in two halves
                static wchar_t first = 0;
                if (IS_HIGH_SURROGATE(w)) {
                    first = wchar_t(w);
                    return 0;
                }
                const wchar_t both[2]{std::exchange(first, wchar_t(0)), wchar_t(w)};
                const bool pair = both[0] && IS_LOW_SURROGATE(w);
                char utf8[8]{};
                const int n = WideCharToMultiByte(CP_UTF8, 0, pair ? both : both + 1, pair ? 2 : 1, utf8, sizeof utf8, nullptr, nullptr);
                if (n > 0) ui.chatChars.append(utf8, size_t(n));
                return 0;
            }
            break;
        case WM_KEYDOWN:
            if (ui.chatTyping) {
                if (int(w) == ui.chatWaits) return 0;
                const bool repeat = (l & (1 << 30)) != 0;
                if (w == VK_BACK) ui.chatKeys.push_back(UiState::ChatKey::Back);
                else if (w == VK_UP) ui.chatKeys.push_back(UiState::ChatKey::Up);
                else if (w == VK_DOWN) ui.chatKeys.push_back(UiState::ChatKey::Down);
                else if (!repeat && w == VK_RETURN) ui.chatKeys.push_back(UiState::ChatKey::Enter);
                else if (!repeat && w == VK_ESCAPE) ui.chatKeys.push_back(UiState::ChatKey::Escape);
                else if (!repeat && w == VK_TAB) ui.chatKeys.push_back(UiState::ChatKey::Tab);
                return 0;
            }
            if (l & (1 << 30)) return 0;
            if (w == VK_ESCAPE) {
                if (ui.captureAction >= 0) ui.captureAction = -1;
                else if (ui.holdsEscape) return 0;
                else if (ui.shopOpen) ui.shopOpen = false;
                else ui.menuOpen = !ui.menuOpen;
            }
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
    const HWND made = full ? CreateWindowExW(0, wc.lpszClassName, L"ValEngine", kFullStyle, 0, 0,
        GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), nullptr, nullptr, instance, nullptr)
        : CreateWindowExW(0, wc.lpszClassName, L"ValEngine", WS_OVERLAPPEDWINDOW, 80, 60, kWindowWide, kWindowHigh, nullptr, nullptr,
        instance, nullptr);
    if (made) DragAcceptFiles(made, TRUE);
    return made;
}

bool isFull(HWND window) { return (GetWindowLongPtrW(window, GWL_STYLE) & WS_CAPTION) != WS_CAPTION; }

std::vector<Monitor> monitors() {
    std::vector<Monitor> all;
    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR m, HDC, LPRECT, LPARAM to) -> BOOL {
        MONITORINFOEXW i{};
        i.cbSize = sizeof i;
        if (!GetMonitorInfoW(m, &i)) return TRUE;
        const wchar_t* number = std::wcspbrk(i.szDevice, L"0123456789");  // of a name such as DISPLAY2
        reinterpret_cast<std::vector<Monitor>*>(to)->push_back({m, i.rcMonitor, number ? int(std::wcstol(number, nullptr, 10)) : 0,
            (i.dwFlags & MONITORINFOF_PRIMARY) != 0});
        return TRUE;
    }, reinterpret_cast<LPARAM>(&all));
    std::sort(all.begin(), all.end(), [](const Monitor& a, const Monitor& b) { return a.number < b.number; });
    return all;
}

void setFull(HWND window, bool full, int monitor) {
    HMONITOR on = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
    if (monitor > 0) {
        on = MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY);
        for (const Monitor& m : monitors())
            if (m.number == monitor) on = m.handle;
    }
    MONITORINFO at{sizeof at};
    if (!GetMonitorInfoW(on, &at)) return;
    RECT r = at.rcMonitor;
    if (!full) {
        const RECT& work = at.rcWork;
        const LONG w = std::min<LONG>(kWindowWide, work.right - work.left), h = std::min<LONG>(kWindowHigh, work.bottom - work.top);
        r.left = (work.left + work.right - w) / 2;
        r.top = (work.top + work.bottom - h) / 2;
        r.right = r.left + w;
        r.bottom = r.top + h;
    }
    const LONG_PTR seen = GetWindowLongPtrW(window, GWL_STYLE) & WS_VISIBLE;
    SetWindowLongPtrW(window, GWL_STYLE, LONG_PTR(full ? kFullStyle : WS_OVERLAPPEDWINDOW) | seen);
    SetWindowPos(window, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}
