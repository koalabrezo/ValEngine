#pragma once
#include <windows.h>
struct PROCESS_MEMORY_COUNTERS { SIZE_T WorkingSetSize; };
BOOL GetProcessMemoryInfo(HANDLE, PROCESS_MEMORY_COUNTERS* to, DWORD);
