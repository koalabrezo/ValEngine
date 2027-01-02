#pragma once
#include <windows.h>
#define GET_X_LPARAM(l) (int(SHORT(LOWORD(l))))
#define GET_Y_LPARAM(l) (int(SHORT(HIWORD(l))))
