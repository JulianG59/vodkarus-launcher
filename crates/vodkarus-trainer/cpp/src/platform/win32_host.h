#pragma once

#include "../core/shvi_platform.h"

#include <windows.h>
#include <cstdint>

namespace shvi::win32
{
    void SetSelfModule(HMODULE mod);
    HMODULE GetSelfModule();

    void AttachWindow(HWND hwnd);
    void DetachWindow();
    void SetMenuCaptured(int mode);
    bool IsMenuCaptured();
    void SetMenuCursorHook(void (*hook)(int));
    void SetCustomToggleVk(uint32_t vk);
    bool IsUnloadRequested();
    void RequestUnloadNow();
    void RequestReloadPluginsNow();
    bool ConsumeReloadPluginsRequest();

    void PollInput(NodInput& out, float screenW, float screenH, const char* hostName);

    struct DetourSite;
    DetourSite* InstallDetour(uintptr_t target, size_t stealLen, void* replacement, void** trampolineOut);
    void        RestoreDetour(DetourSite*& site);
    void        FreeRetiredCaves();

    const char* HostName();
    const char* ConfigDir();
    void SetConfigDirOverride(const char* dir);
}
