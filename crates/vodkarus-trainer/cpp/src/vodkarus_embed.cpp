// Vodkarus: starts the ScriptHookVI core and the Nod Menu inside the runtime
// process. Same flow as the standalone DLL (platform/dllmain.cpp and
// nod_menu/nod_asi_main.cpp of the original source), without a module of its own.
#include <windows.h>

#include "platform/win32_host.h"
#include "platform/win32_dx12.h"
#include "core/shvi_core.h"
#include "nod_menu/nod_menu.h"

#include <atomic>

namespace
{
    HANDLE            g_worker = nullptr;
    std::atomic<bool> g_started{ false };
    std::atomic<bool> g_menuUp{ false };

    DWORD WINAPI RuntimeThread(LPVOID)
    {
        shvi::platform::ImageInfo probe{};
        for (int tries = 0; tries < 6000 && !shvi::win32::IsUnloadRequested(); ++tries)
        {
            if (shvi::platform::LocateGameImage(probe))
                break;
            Sleep(100);
        }
        if (shvi::win32::IsUnloadRequested())
            return 0;

        shvi::dx12::Initialize();

        bool coreReady = false;
        for (int tries = 0; tries < 300 && !shvi::win32::IsUnloadRequested(); ++tries)
        {
            if (shvi::core::Initialize(nullptr))
            {
                coreReady = true;
                break;
            }
            Sleep(200);
        }
        if (!coreReady)
        {
            shvi::platform::LogLine("vodkarus: trainer core init failed");
            return 0;
        }

        HMODULE self = GetModuleHandleW(nullptr);
        nod::menu::Initialize(shviGetHostBridge());
        scriptRegister(self, &nod::menu::ScriptMain);
        g_menuUp.store(true, std::memory_order_release);
        shvi::platform::LogLine("vodkarus: trainer live (Icarus UI)");

        while (!shvi::win32::IsUnloadRequested())
            Sleep(50);

        if (g_menuUp.exchange(false))
        {
            nod::menu::Shutdown();
            scriptUnregister(self);
        }
        shvi::win32::SetMenuCaptured(0);
        shvi::core::Shutdown();
        shvi::dx12::Shutdown();
        shvi::platform::LogLine("vodkarus: trainer stopped");
        return 0;
    }
}

extern "C" int vodkarus_trainer_start(const char* configDir)
{
    if (g_started.exchange(true, std::memory_order_acq_rel))
        return 1;
    shvi::win32::SetSelfModule(GetModuleHandleW(nullptr));
    shvi::win32::SetConfigDirOverride(configDir);
    g_worker = CreateThread(nullptr, 0, &RuntimeThread, nullptr, 0, nullptr);
    return g_worker ? 1 : 0;
}

extern "C" void vodkarus_trainer_set_cursor_hook(void (*hook)(int))
{
    shvi::win32::SetMenuCursorHook(hook);
}

extern "C" void vodkarus_trainer_stop()
{
    if (!g_started.load(std::memory_order_acquire))
        return;
    shvi::win32::RequestUnloadNow();
    if (g_worker)
    {
        WaitForSingleObject(g_worker, 3000);
        CloseHandle(g_worker);
        g_worker = nullptr;
    }
}
