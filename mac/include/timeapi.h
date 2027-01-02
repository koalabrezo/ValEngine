#pragma once
#include <windows.h>
inline UINT timeBeginPeriod(UINT) { return 0; }  // the clock of the Mac is already fine enough
inline UINT timeEndPeriod(UINT) { return 0; }
