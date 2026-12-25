#pragma once

#include "../../sdk/nod_renderer.h"

namespace shvi::dx12
{
    bool Initialize();
    void Shutdown();
    void SuspendUiCallbacks();
    void ResumeUiCallbacks();
    const NodHostBridge* GetHostBridge();
}
