#include "app/window.h"
#include <shellapi.h>
#include "engine/render/renderer.h"
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <windowsx.h>
#include <utility>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

UiState ui;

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
    if (ui.ready && ui.ime.consumes(m, w)) return 0;
    // Let Windows commit through WM_CHAR once, for both ImGui and the chat.
    if (m == WM_IME_COMPOSITION || m == WM_IME_CHAR) return DefWindowProcW(h, m, w, l);
    // Releasing a key or button always goes to the interface: if the window closed before that (Esc, click on the weapon), it
    // thought the key was still down and the search erased or swallowed what was typed.
    const bool released = m == WM_KEYUP || m == WM_SYSKEYUP || m == WM_LBUTTONUP || m == WM_RBUTTONUP || m == WM_MBUTTONUP
        || m == WM_XBUTTONUP || m == WM_KILLFOCUS || m == WM_SETFOCUS;
    if (ui.ready && m == WM_CHAR && (l & (1 << 30)) && !ui.chatTyping && !ImGui::GetIO().WantTextInput)
        return 0;  // a key that was already held does not start a search
    if (ui.ready && m == WM_MOUSEMOVE && ui.renderer->isStretched()) {
        // from the window to the screen of the resolution in use
        const Renderer& r = *ui.renderer;
        l = MAKELPARAM(int(float(GET_X_LPARAM(l)) * r.screenWidth() / r.windowWidth()), int(float(GET_Y_LPARAM(l)) * r.screenHeight() / r.windowHeight()));
    }
    if (ui.ready && (ui.menuOpen || ui.shopOpen || released) && ImGui_ImplWin32_WndProcHandler(h, m, w, l)) return 1;
    switch (m) {
        case WM_INPUT:
            ui.mouse.read(l);  // what the buffer did not take
            break;
        case WM_CHAR:
            if ((ui.chatTyping || ui.menuOpen || ui.shopOpen) && w >= 0x3400 && w <= 0x9fff) ui.hanInput = true;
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
            ui.ime.blur();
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
