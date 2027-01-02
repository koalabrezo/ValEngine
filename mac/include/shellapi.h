#pragma once
#include <windows.h>
#include <string>
constexpr DWORD ASFW_ANY = DWORD(-1);
inline BOOL AllowSetForegroundWindow(DWORD) { return TRUE; }
HINSTANCE ShellExecuteW(HWND, const wchar_t* verb, const wchar_t* file, const wchar_t* arguments, const wchar_t* folder, int how);  // opens a file or a folder
HINSTANCE ShellExecuteW(HWND, const wchar_t* verb, const char* file, const wchar_t* arguments, const wchar_t* folder, int how);  // a path of the Mac
bool trashWithMac(const std::string& path);  // false: it stayed where it was
wchar_t** CommandLineToArgvW(const wchar_t*, int* count);
inline HANDLE LocalFree(void* p) { delete[] static_cast<wchar_t**>(p); return nullptr; }
