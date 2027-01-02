// The meter of XAudio2: see xaudio2.h.
#pragma once
#include "xaudio2.h"
struct XAUDIO2FX_VOLUMEMETER_LEVELS { float *pPeakLevels, *pRMSLevels; UINT32 ChannelCount; };
HRESULT XAudio2CreateVolumeMeter(IUnknown** to);
