#pragma once

#include "../../sdk/scripthook_vi.h"
#include "../../sdk/nod_renderer.h"

#include <cstdint>
#include <cstddef>

namespace shvi::platform
{
    struct ImageInfo
    {
        uintptr_t base     = 0;
        size_t    size     = 0;
        uintptr_t textBase = 0;
        size_t    textSize = 0;
        uintptr_t pdataBase = 0;
        size_t    pdataSize = 0;
        char      hostName[64] = "Unknown";
    };

    using FiberFn = void (*)(void* arg);

    bool     CallProtected(void (*fn)(void*), void* arg);
    bool     CallProtectedWithFinally(void (*fn)(void*), void (*finallyFn)(void*), void* arg);

    bool     LocateGameImage(ImageInfo& out);
    bool     SafeRead(uintptr_t addr, void* dst, size_t len);
    uint64_t GetTimeMs();
    void     SleepMs(uint32_t ms);
    void     LogLine(const char* text);

    using UpdateAllFn = void (*)(void* threadCollection);
    bool     HookUpdateAll(const ImageInfo& img, UpdateAllFn detour, UpdateAllFn* origOut);
    void     UnhookUpdateAll();
    void     ReleaseDetourMemory();

    void*    ConvertCurrentThreadToFiber();
    void*    CreateFiberHandle(size_t stackBytes, FiberFn fn, void* arg);
    void     SwitchFiber(void* fiber);
    void     DeleteFiberHandle(void* fiber);

    void     LoadPlugins(const char* overrideDir);
    void     UnloadPlugins();
    void     RequestReloadPlugins();
    void     SuspendUiCallbacks();
    void     ResumeUiCallbacks();

    const NodHostBridge* GetHostBridge();

    void     RequestUnload();
}
