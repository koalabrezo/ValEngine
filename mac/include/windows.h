// What the code of ValEngine takes from Windows besides Direct3D, for the Mac. The types come from the headers of DXMT.
#pragma once
#include_next <windows.h>
#include <cerrno>
#include <pthread.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>

// HWND: made by openMacWindow (src/platform/mac/window.h)
void macWindowSize(HWND window, int& width, int& height);
inline BOOL GetClientRect(HWND window, RECT* to) {  // in pixels, not in points
    *to = {};
    macWindowSize(window, to->right, to->bottom);
    return TRUE;
}

inline DWORD GetCurrentThreadId() {
    uint64_t id = 0;
    pthread_threadid_np(nullptr, &id);
    return DWORD(id);
}

inline int _stricmp(const char* a, const char* b) { return strcasecmp(a, b); }

// size: with the zero at the end; 0 when it is not there
template <size_t N> int getenv_s(size_t* size, char (&to)[N], const char* name) {
    const char* v = std::getenv(name);
    *size = v ? std::strlen(v) + 1 : 0;
    to[0] = 0;
    if (*size > N) return ERANGE;
    if (v) std::memcpy(to, v, *size);
    return 0;
}

inline DWORD GetEnvironmentVariableA(const char* name, char*, DWORD) {  // only to ask if it is there
    const char* v = std::getenv(name);
    return v ? DWORD(std::strlen(v) + 1) : 0;
}

// Only the size when it does not fit, as on Windows; only plain letters and UTF-8
constexpr UINT CP_ACP = 0, CP_UTF8 = 65001;
constexpr DWORD MB_ERR_INVALID_CHARS = 8;
int MultiByteToWideChar(UINT page, DWORD flags, const char* from, int bytes, wchar_t* to, int room);
DWORD GetEnvironmentVariableW(const wchar_t* name, wchar_t* to, DWORD room);

#define sscanf_s std::sscanf  // ValEngine reads only numbers with it, which are written the same way

#pragma pack(push, 2)
struct BITMAPFILEHEADER {
    WORD bfType;
    DWORD bfSize;
    WORD bfReserved1, bfReserved2;
    DWORD bfOffBits;
};
#pragma pack(pop)
struct BITMAPINFOHEADER {
    DWORD biSize;
    LONG biWidth, biHeight;
    WORD biPlanes, biBitCount;
    DWORD biCompression, biSizeImage;
    LONG biXPelsPerMeter, biYPelsPerMeter;
    DWORD biClrUsed, biClrImportant;
};

// ---- What the application itself asks of Windows: the window and its messages, the mouse, the keys, the clock. src/platform/mac/win32.cpp does it.
#include "platform/virtual_keys.h"
#include <cwchar>
#include <iterator>

using WPARAM = uintptr_t;
using LPARAM = intptr_t;
using LRESULT = intptr_t;
using ATOM = WORD;
using HCURSOR = HANDLE;
using HICON = HANDLE;
using HRAWINPUT = HANDLE;
using WNDPROC = LRESULT (*)(HWND, UINT, WPARAM, LPARAM);
#define CALLBACK
#define MAX_PATH 4096
#define LOWORD(l) (WORD(uintptr_t(l) & 0xffff))
#define HIWORD(l) (WORD((uintptr_t(l) >> 16) & 0xffff))
#define MAKELPARAM(a, b) (LPARAM(DWORD(WORD(a)) | DWORD(WORD(b)) << 16))
#define MAKEINTRESOURCEW(i) (reinterpret_cast<const wchar_t*>(uintptr_t(i)))
#define GET_WHEEL_DELTA_WPARAM(w) (SHORT(HIWORD(w)))

enum : UINT {
    WM_SIZE = 0x05, WM_SETFOCUS = 0x07, WM_KILLFOCUS = 0x08, WM_CLOSE = 0x10, WM_SETCURSOR = 0x20, WM_INPUT = 0xFF, WM_KEYDOWN = 0x100,
    WM_KEYUP = 0x101, WM_CHAR = 0x102, WM_SYSKEYDOWN = 0x104, WM_SYSKEYUP = 0x105, WM_SYSCHAR = 0x106, WM_MOUSEMOVE = 0x200,
    WM_LBUTTONDOWN = 0x201, WM_LBUTTONUP = 0x202, WM_RBUTTONDOWN = 0x204, WM_RBUTTONUP = 0x205, WM_MBUTTONDOWN = 0x207, WM_MBUTTONUP = 0x208,
    WM_MOUSEWHEEL = 0x20A, WM_XBUTTONDOWN = 0x20B, WM_XBUTTONUP = 0x20C
};
constexpr int HTCLIENT = 1, PM_REMOVE = 1, SM_CXSCREEN = 0, SM_CYSCREEN = 1, SW_SHOWNORMAL = 1, SW_SHOWNOACTIVATE = 4, SW_SHOW = 5, WHEEL_DELTA = 120;
constexpr DWORD WS_POPUP = 0x80000000, WS_SYSMENU = 0x80000, WS_MINIMIZEBOX = 0x20000, WS_OVERLAPPEDWINDOW = 0xCF0000;
constexpr UINT MB_OK = 0, MB_ICONERROR = 0x10, MB_ICONWARNING = 0x30;
#define IDC_ARROW (reinterpret_cast<const wchar_t*>(uintptr_t(32512)))

struct MSG { HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; };
struct WNDCLASSEXW {
    UINT cbSize, style;
    WNDPROC lpfnWndProc;
    int cbClsExtra, cbWndExtra;
    HINSTANCE hInstance;
    HICON hIcon;
    HCURSOR hCursor;
    HANDLE hbrBackground;
    const wchar_t *lpszMenuName, *lpszClassName;
    HICON hIconSm;
};
ATOM RegisterClassExW(const WNDCLASSEXW* c);
HWND CreateWindowExW(DWORD more, const wchar_t* type, const wchar_t* title, DWORD style, int x, int y, int w, int h, HWND, HANDLE, HINSTANCE, void*);
BOOL ShowWindow(HWND window, int how);
BOOL SetForegroundWindow(HWND window);
HWND GetForegroundWindow();
BOOL PeekMessageW(MSG* m, HWND, UINT, UINT, UINT);
inline BOOL TranslateMessage(const MSG*) { return TRUE; }  // what is written already comes as WM_CHAR
LRESULT DispatchMessageW(const MSG* m);
LRESULT DefWindowProcW(HWND window, UINT m, WPARAM w, LPARAM l);
int GetSystemMetrics(int what);  // of the main screen, in points, as CreateWindowExW expects
UINT GetDpiForWindow(HWND window);
int MessageBoxA(HWND owner, const char* text, const char* title, UINT icon);
int MessageBoxW(HWND owner, const wchar_t* text, const wchar_t* title, UINT icon);

// The mouse. Clipped, it stays still, and only how much the hand moved it is told (WM_INPUT): the window does not need its place.
struct RAWINPUTHEADER { DWORD dwType; };
struct RAWMOUSE { USHORT usFlags; LONG lLastX, lLastY; };
struct RAWINPUT { RAWINPUTHEADER header; struct { RAWMOUSE mouse; } data; };
struct RAWINPUTDEVICE { USHORT usUsagePage, usUsage; DWORD dwFlags; HWND hwndTarget; };
constexpr UINT RID_INPUT = 0x10000003, RIM_TYPEMOUSE = 0;
constexpr USHORT MOUSE_MOVE_ABSOLUTE = 1;
inline BOOL RegisterRawInputDevices(const RAWINPUTDEVICE*, UINT, UINT) { return TRUE; }
UINT GetRawInputData(HRAWINPUT of, UINT, void* to, UINT* size, UINT);
BOOL ClipCursor(const RECT* r);  // null: free
int MapWindowPoints(HWND, HWND, POINT*, UINT);
BOOL GetCursorPos(POINT* p);
BOOL ScreenToClient(HWND window, POINT* p);
HCURSOR SetCursor(HCURSOR c);  // null: hidden
inline HCURSOR LoadCursor(HINSTANCE, const wchar_t*) { return reinterpret_cast<HCURSOR>(uintptr_t(1)); }
inline HICON LoadIconW(HINSTANCE, const wchar_t*) { return nullptr; }
SHORT GetAsyncKeyState(int key);

DWORD GetModuleFileNameW(HMODULE, wchar_t* to, DWORD size);
wchar_t* GetCommandLineW();
inline double _wtof(const wchar_t* s) { return std::wcstod(s, nullptr); }
inline int _wtoi(const wchar_t* s) { return int(std::wcstol(s, nullptr, 10)); }

void valClock(LONGLONG* ticks);  // nanoseconds
template <class T> BOOL QueryPerformanceFrequency(T* q) { q->QuadPart = 1000000000; return TRUE; }
template <class T> BOOL QueryPerformanceCounter(T* q) { LONGLONG t; valClock(&t); q->QuadPart = t; return TRUE; }
constexpr DWORD CREATE_WAITABLE_TIMER_HIGH_RESOLUTION = 2, TIMER_ALL_ACCESS = 0x1F0003;
HANDLE CreateWaitableTimerExW(void*, const wchar_t*, DWORD, DWORD);
BOOL setTimer(HANDLE timer, LONGLONG due);  // negative: from now, in units of 100 ns
template <class T> BOOL SetWaitableTimer(HANDLE timer, const T* due, LONG, void*, void*, BOOL) { return setTimer(timer, due->QuadPart); }
DWORD WaitForSingleObject(HANDLE timer, DWORD most);
BOOL CloseHandle(HANDLE timer);
void Sleep(DWORD ms);
inline void YieldProcessor() { __asm__ volatile("yield"); }

// Only for the tests, which here leave alone what Windows would do when one of them fails.
constexpr UINT SEM_FAILCRITICALERRORS = 1, SEM_NOGPFAULTERRORBOX = 2, _WRITE_ABORT_MSG = 1, _CALL_REPORTFAULT = 2;
constexpr DWORD BELOW_NORMAL_PRIORITY_CLASS = 0x4000;
inline UINT SetErrorMode(UINT) { return 0; }
inline UINT _set_abort_behavior(UINT, UINT) { return 0; }
inline HANDLE GetCurrentProcess() { return nullptr; }
BOOL SetPriorityClass(HANDLE, DWORD);
inline HANDLE GetCurrentThread() { return nullptr; }
constexpr int THREAD_PRIORITY_BELOW_NORMAL = -1;
inline BOOL SetThreadPriority(HANDLE, int) { return pthread_set_qos_class_self_np(QOS_CLASS_UTILITY, 0) == 0; }  // only asked for what goes on behind
constexpr int DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 = 2;
inline BOOL SetProcessDpiAwarenessContext(int) { return TRUE; }
