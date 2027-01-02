// The limiter of XAPOFX: see xaudio2.h.
#pragma once
#include "xaudio2.h"
struct FXMasteringLimiter;
template <> constexpr GUID __uuidof_helper<FXMasteringLimiter>() { return GUID{0xC4137916, 0x2BE1, 0x46FD, {0x85, 0x99, 0x44, 0x15, 0x36, 0xF4, 0x98, 0x56}}; }
struct FXMASTERINGLIMITER_PARAMETERS { UINT32 Release, Loudness; };
constexpr UINT32 FXMASTERINGLIMITER_DEFAULT_RELEASE = 6, FXMASTERINGLIMITER_MIN_LOUDNESS = 1;
HRESULT CreateFX(const GUID& which, IUnknown** to, const void* settings, UINT32 size);
