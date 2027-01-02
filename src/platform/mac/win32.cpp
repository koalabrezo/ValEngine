// What the application asks of Windows, done by the Mac: see mac/include/windows.h. The window and the keys come from window.mm, and here they turn into the
// messages that src/app/window.cpp already knows.
#include <windows.h>
#include <shellapi.h>
#include <psapi.h>
#include "engine/core/bytes.h"
#include "platform/mac/window.h"
#include <crt_externs.h>
#include <filesystem>
#include <mach-o/dyld.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <sys/resource.h>
#include <time.h>

namespace {
    WNDPROC procedure = nullptr;
    HWND open = nullptr;
    MacEvent now;  // the one of the message being given
    int mouse[2]{};

    std::string narrow(const wchar_t* s) { return s ? std::filesystem::path(s).string() : std::string(); }
}

int MultiByteToWideChar(UINT page, DWORD flags, const char* from, int bytes, wchar_t* to, int room) {
    int n = 0;
    for (int i = 0; i < bytes;) {
        const auto c = static_cast<unsigned char>(from[i++]);
        wchar_t letter = c;
        if (page == CP_UTF8 && c >= 0x80) {
            static constexpr int kLeast[]{0, 0x80, 0x800, 0x10000};
            const int more = c >= 0xC2 && c < 0xE0 ? 1 : c >= 0xE0 && c < 0xF0 ? 2 : c >= 0xF0 && c < 0xF5 ? 3 : 0;
            bool good = more && i + more <= bytes;
            letter = c & (0x3F >> more);
            for (int k = 0; good && k < more; k++) {
                good = (from[i + k] & 0xC0) == 0x80;
                letter = letter << 6 | (from[i + k] & 0x3F);
            }
            good = good && letter >= kLeast[more] && letter < 0x110000 && (letter < 0xD800 || letter > 0xDFFF);
            if (good) i += more;
            else if (flags & MB_ERR_INVALID_CHARS) return 0;
            else letter = 0xFFFD;
        }
        if (n >= room) return 0;
        to[n++] = letter;
    }
    return n;
}

DWORD GetEnvironmentVariableW(const wchar_t* name, wchar_t* to, DWORD room) {
    const char* v = std::getenv(narrow(name).c_str());
    if (!v) return 0;
    const std::wstring text = std::filesystem::path(v).wstring();
    if (text.size() >= room) return DWORD(text.size() + 1);
    std::copy_n(text.c_str(), text.size() + 1, to);
    return DWORD(text.size());
}

ATOM RegisterClassExW(const WNDCLASSEXW* c) {
    procedure = c->lpfnWndProc;
    return 1;
}

HWND CreateWindowExW(DWORD, const wchar_t*, const wchar_t* title, DWORD style, int, int, int w, int h, HWND, HANDLE, HINSTANCE, void*) {
    const bool full = (style & WS_POPUP) != 0;
    // the size of a window of Windows counts its edges
    return open = openMacWindow(narrow(title), full ? w : w - 16, full ? h : h - 39, full, false);
}

BOOL ShowWindow(HWND window, int how) {
    showMacWindow(window, how != SW_SHOWNOACTIVATE);
    return TRUE;
}

BOOL SetForegroundWindow(HWND window) {
    showMacWindow(window, true);
    return TRUE;
}

HWND GetForegroundWindow() { return open && macWindowHasFocus(open) ? open : nullptr; }

BOOL PeekMessageW(MSG* m, HWND, UINT, UINT, UINT) {
    if (!open || !nextMacEvent(open, now)) return FALSE;
    *m = {open, 0, 0, 0};
    const LPARAM place = MAKELPARAM(mouse[0], mouse[1]), before = now.repeats ? 1 << 30 : 0;
    switch (now.kind) {
        case MacEvent::KeyDown:
        case MacEvent::KeyUp: {
            const bool isDown = now.kind == MacEvent::KeyDown, system = isMacKeyDown(VK_MENU) || now.key == VK_MENU;
            m->message = isDown ? system ? WM_SYSKEYDOWN : WM_KEYDOWN : system ? WM_SYSKEYUP : WM_KEYUP;
            m->wParam = WPARAM(now.key);
            m->lParam = before;
            break;
        }
        case MacEvent::Text:
            m->message = WM_CHAR;
            m->wParam = now.text;
            m->lParam = before;
            break;
        case MacEvent::MouseAt:
            mouse[0] = now.x;
            mouse[1] = now.y;
            m->message = WM_MOUSEMOVE;
            m->lParam = MAKELPARAM(now.x, now.y);
            break;
        case MacEvent::MouseBy:
            m->message = WM_INPUT;
            m->lParam = reinterpret_cast<LPARAM>(&now);
            break;
        case MacEvent::ButtonDown:
        case MacEvent::ButtonUp: {
            const int k = now.key;
            m->message = (k == VK_LBUTTON ? WM_LBUTTONDOWN : k == VK_RBUTTON ? WM_RBUTTONDOWN : k == VK_MBUTTON ? WM_MBUTTONDOWN : WM_XBUTTONDOWN)
                + (now.kind == MacEvent::ButtonUp);
            m->wParam = k == VK_XBUTTON1 ? 1 << 16 : k == VK_XBUTTON2 ? 2 << 16 : 0;
            m->lParam = place;
            break;
        }
        case MacEvent::Wheel: {
            m->message = WM_MOUSEWHEEL;
            m->wParam = WPARAM(WORD(SHORT((now.y > 0 ? 1 : -1) * WHEEL_DELTA))) << 16;
            m->lParam = place;
            break;
        }
        case MacEvent::Focus: m->message = WM_SETFOCUS; break;
        case MacEvent::Blur: m->message = WM_KILLFOCUS; break;
        case MacEvent::Resize:
            m->message = WM_SIZE;
            m->lParam = MAKELPARAM(now.x, now.y);
            break;
        case MacEvent::Close: m->message = WM_CLOSE; break;
    }
    return TRUE;
}

LRESULT DispatchMessageW(const MSG* m) {
    if (!procedure) return 0;
    // Windows asks for the pointer before each movement of the mouse
    if (m->message == WM_MOUSEMOVE) procedure(m->hwnd, WM_SETCURSOR, 0, HTCLIENT);
    if (now.kind == MacEvent::Wheel)
        for (int k = std::abs(now.y); k-- > 1;) procedure(m->hwnd, m->message, m->wParam, m->lParam);
    return procedure(m->hwnd, m->message, m->wParam, m->lParam);
}

LRESULT DefWindowProcW(HWND, UINT m, WPARAM, LPARAM) {
    if (m == WM_SETCURSOR) hideMacMouse(false);
    return 0;
}

int GetSystemMetrics(int what) {
    int w = 0, h = 0;
    macScreenSize(w, h);
    return what == SM_CXSCREEN ? w : h;
}

UINT GetDpiForWindow(HWND window) { return UINT(96 * macWindowScale(window)); }

int MessageBoxA(HWND, const char* text, const char* title, UINT icon) {
    showMacMessage(text, title, icon == MB_ICONERROR);
    return 1;
}

int MessageBoxW(HWND owner, const wchar_t* text, const wchar_t* title, UINT icon) {
    return MessageBoxA(owner, narrow(text).c_str(), narrow(title).c_str(), icon);
}

UINT GetRawInputData(HRAWINPUT of, UINT, void* to, UINT* size, UINT) {
    const MacEvent& e = *static_cast<const MacEvent*>(of);
    *static_cast<RAWINPUT*>(to) = {{RIM_TYPEMOUSE}, {{0, e.x, e.y}}};
    return *size;
}

BOOL ClipCursor(const RECT* r) {
    if (open) holdMacMouse(open, r != nullptr);
    return TRUE;
}

int MapWindowPoints(HWND, HWND, POINT*, UINT) { return 0; }  // only for ClipCursor, which holds the mouse in the whole window

BOOL GetCursorPos(POINT* p) {
    int x = 0, y = 0;
    macMousePlace(x, y);
    *p = {x, y};
    return TRUE;
}

BOOL ScreenToClient(HWND window, POINT* p) {
    int x = p->x, y = p->y;
    macPlaceInWindow(window, x, y);
    *p = {x, y};
    return TRUE;
}

HCURSOR SetCursor(HCURSOR c) {
    hideMacMouse(!c);
    return nullptr;
}

SHORT GetAsyncKeyState(int key) { return isMacKeyDown(key) ? SHORT(0x8000) : SHORT(0); }

DWORD GetModuleFileNameW(HMODULE, wchar_t* to, DWORD size) {
    char b[4096];
    uint32_t n = sizeof b;
    if (!size || _NSGetExecutablePath(b, &n)) return 0;
    std::error_code e;
    const auto whole = std::filesystem::canonical(b, e);
    const std::wstring w = (e ? std::filesystem::path(b) : whole).wstring();
    if (w.size() >= size) return 0;
    std::wmemcpy(to, w.c_str(), w.size() + 1);
    return DWORD(w.size());
}

wchar_t* GetCommandLineW() { return nullptr; }

wchar_t** CommandLineToArgvW(const wchar_t*, int* count) {
    static std::vector<std::wstring> all;
    all.clear();
    for (int i = 0; i < *_NSGetArgc(); i++) all.push_back(std::filesystem::path((*_NSGetArgv())[i]).wstring());
    *count = int(all.size());
    wchar_t** r = new wchar_t*[all.size() + 1]{};
    for (size_t i = 0; i < all.size(); i++) r[i] = all[i].data();
    return r;
}

HINSTANCE ShellExecuteW(HWND, const wchar_t*, const wchar_t* file, const wchar_t*, const wchar_t*, int) {
    return reinterpret_cast<HINSTANCE>(uintptr_t(openWithMac(narrow(file)) ? 42 : 2));  // above 32: it opened
}

HINSTANCE ShellExecuteW(HWND, const wchar_t*, const char* file, const wchar_t*, const wchar_t*, int) {
    return reinterpret_cast<HINSTANCE>(uintptr_t(openWithMac(file) ? 42 : 2));
}

void valClock(LONGLONG* ticks) { *ticks = LONGLONG(clock_gettime_nsec_np(CLOCK_UPTIME_RAW)); }

namespace { struct Timer { uint64_t due = 0; }; }

HANDLE CreateWaitableTimerExW(void*, const wchar_t*, DWORD, DWORD) { return new Timer; }

BOOL setTimer(HANDLE timer, LONGLONG due) {
    static const auto base = [] {
        mach_timebase_info_data_t b;
        mach_timebase_info(&b);
        return b;
    }();
    static_cast<Timer*>(timer)->due = mach_absolute_time() + uint64_t(-due) * 100 * base.denom / base.numer;
    return TRUE;
}

DWORD WaitForSingleObject(HANDLE timer, DWORD) {
    mach_wait_until(static_cast<Timer*>(timer)->due);
    return WAIT_OBJECT_0;
}

BOOL CloseHandle(HANDLE timer) {
    delete static_cast<Timer*>(timer);
    return TRUE;
}

void Sleep(DWORD ms) {
    const timespec t{time_t(ms / 1000), long(ms % 1000) * 1000000};
    nanosleep(&t, nullptr);
}

BOOL SetPriorityClass(HANDLE, DWORD) { return setpriority(PRIO_PROCESS, 0, 5) == 0; }

BOOL GetProcessMemoryInfo(HANDLE, PROCESS_MEMORY_COUNTERS* to, DWORD) {
    task_vm_info_data_t i;
    mach_msg_type_number_t n = TASK_VM_INFO_COUNT;
    if (task_info(mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>(&i), &n) != KERN_SUCCESS) return FALSE;
    to->WorkingSetSize = i.phys_footprint;
    return TRUE;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int);
int main() { return wWinMain(nullptr, nullptr, nullptr, 0); }
