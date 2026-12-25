#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <xinput.h>

#include "win32_host.h"
#include "win32_dx12.h"
#include "../core/shvi_core.h"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <mutex>
#include <string>
#include <vector>

#pragma comment(lib, "psapi.lib")

namespace shvi::win32
{
    struct DetourSite
    {
        uintptr_t addr = 0;
        size_t    len  = 0;
        uint8_t   orig[32] = {};
        uint8_t*  cave = nullptr;
    };

    namespace
    {
        constexpr DWORD kKnownStamp     = 0x6AF783D4u;
        constexpr DWORD kKnownImageSize = 0x0B06D000u;
        constexpr DWORD kMinImageSize   = 0x09000000u;

        constexpr uint8_t kUpdateAllSig[] = {
            0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53,
            0x48, 0x83, 0xEC, 0x28, 0x48, 0x8D, 0xB1, 0x10, 0x07, 0x00, 0x00
        };
        constexpr uintptr_t kUpdateAllFallbackRva = 0x4F677A0ull;
        constexpr size_t    kUpdateAllStealLen    = 5;

        HMODULE             g_selfModule = nullptr;
        std::atomic<bool>   g_unloadReq{ false };
        std::atomic<bool>   g_reloadReq{ false };
        std::atomic<bool>   g_menuCaptured{ false };
        std::atomic<bool>   g_lockGameInput{ false };
        std::atomic<uint32_t> g_customToggleVk{ 0 };
        bool                g_isLeonidaHost = false;
        char                g_hostName[64] = "Windows";

        std::mutex          g_logMutex;
        FILE*               g_logFile = nullptr;
        bool                g_logTried = false;

        std::mutex          g_pluginMutex;
        std::vector<HMODULE> g_loadedPlugins;

        DetourSite*         g_updateSite = nullptr;
        std::mutex          g_retiredMutex;
        std::vector<uint8_t*> g_retiredCaves;

        std::atomic<HWND>   g_hwnd{ nullptr };
        WNDPROC             g_origWndProc = nullptr;
        std::atomic<int32_t> g_inWndProc{ 0 };
        std::atomic<int32_t> g_wheelAccum{ 0 };
        std::atomic<bool>   g_lmbDown{ false };
        std::atomic<bool>   g_lmbEdgeDown{ false };
        std::atomic<bool>   g_lmbEdgeUp{ false };
        std::atomic<bool>   g_mouseMoved{ false };
        int64_t             g_lastInputQpc = 0;

        struct RepeatState { bool prev = false; uint64_t nextRepeatMs = 0; };
        RepeatState g_repUp{}, g_repDown{}, g_repLeft{}, g_repRight{};
        bool        g_prevToggle = false;
        bool        g_prevAccept = false;
        bool        g_prevBack   = false;
        bool        g_prevTabPrev = false;
        bool        g_prevTabNext = false;
        bool        g_prevEnd     = false;
        bool        g_prevCardPrev = false;
        bool        g_prevCardNext = false;

        using XInputGetStateFn = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);
        XInputGetStateFn g_xinputGetState = nullptr;
        bool             g_xinputTried = false;
        uint64_t         g_lastPadMs = 0;
        uint64_t         g_lastPadProbeMs = 0;
        int              g_activePadSlot = -1;
        XINPUT_STATE     g_lastPadState{};
        bool             g_padConnected = false;

        char g_configOverride[MAX_PATH] = {};
        std::atomic<void(*)(int)> g_menuCursorHook{ nullptr };

        void EnsureLogOpen()
        {
            if (g_logTried) return;
            g_logTried = true;

            if (g_configOverride[0])
            {
                wchar_t wdir[MAX_PATH] = {};
                MultiByteToWideChar(CP_UTF8, 0, g_configOverride, -1, wdir, MAX_PATH);
                std::wstring path = std::wstring(wdir) + L"\\vodkarus-trainer.log";
                g_logFile = _wfopen(path.c_str(), L"a");
                if (g_logFile) return;
            }

            wchar_t path[MAX_PATH] = {};
            if (g_selfModule && GetModuleFileNameW(g_selfModule, path, MAX_PATH))
            {
                if (wchar_t* slash = wcsrchr(path, L'\\'))
                {
                    wcscpy_s(slash + 1, MAX_PATH - static_cast<size_t>((slash + 1) - path), L"ScriptHookVI.log");
                    g_logFile = _wfopen(path, L"a");
                }
            }
            if (!g_logFile)
            {
                wchar_t localApp[MAX_PATH] = {};
                if (GetEnvironmentVariableW(L"LOCALAPPDATA", localApp, MAX_PATH))
                {
                    std::wstring dir = std::wstring(localApp) + L"\\ScriptHookVI";
                    CreateDirectoryW(dir.c_str(), nullptr);
                    std::wstring file = dir + L"\\ScriptHookVI.log";
                    g_logFile = _wfopen(file.c_str(), L"a");
                }
            }
        }

        bool IsReadableRange(uintptr_t addr, size_t len)
        {
            if (addr < 0x10000ull || len == 0) return false;
            uintptr_t cur = addr;
            const uintptr_t end = addr + len;
            if (end < cur) return false;

            while (cur < end)
            {
                MEMORY_BASIC_INFORMATION mbi{};
                if (!VirtualQuery(reinterpret_cast<LPCVOID>(cur), &mbi, sizeof(mbi)))
                    return false;
                if (mbi.State != MEM_COMMIT)
                    return false;
                if (mbi.Protect == 0 || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
                    return false;
                const uintptr_t next = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
                if (next <= cur) return false;
                cur = next;
            }
            return true;
        }

        bool SafeReadImpl(uintptr_t addr, void* dst, size_t len)
        {
            if (!dst || !IsReadableRange(addr, len)) return false;
            __try
            {
                std::memcpy(dst, reinterpret_cast<const void*>(addr), len);
                return true;
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                return false;
            }
        }

        bool ParseGuestPe(uintptr_t base, shvi::platform::ImageInfo& out, bool& matchedStrong, bool& hasScarlettSections)
        {
            matchedStrong = false;
            hasScarlettSections = false;

            IMAGE_DOS_HEADER dos{};
            if (!SafeReadImpl(base, &dos, sizeof(dos)) || dos.e_magic != IMAGE_DOS_SIGNATURE)
                return false;
            if (dos.e_lfanew <= 0 || dos.e_lfanew > 0x1000)
                return false;

            IMAGE_NT_HEADERS64 nt{};
            if (!SafeReadImpl(base + static_cast<uintptr_t>(dos.e_lfanew), &nt, sizeof(nt)))
                return false;
            if (nt.Signature != IMAGE_NT_SIGNATURE || nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC)
                return false;

            const DWORD imgSize = nt.OptionalHeader.SizeOfImage;
            if (imgSize < kMinImageSize)
                return false;

            if (nt.FileHeader.TimeDateStamp == kKnownStamp && imgSize == kKnownImageSize)
                matchedStrong = true;

            const auto& expDir = nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
            if (expDir.VirtualAddress && expDir.Size >= sizeof(IMAGE_EXPORT_DIRECTORY))
            {
                IMAGE_EXPORT_DIRECTORY ed{};
                if (SafeReadImpl(base + expDir.VirtualAddress, &ed, sizeof(ed)) && ed.Name)
                {
                    char expName[64] = {};
                    if (SafeReadImpl(base + ed.Name, expName, sizeof(expName) - 1))
                    {
                        if (_stricmp(expName, "game_scarlett_master.exe") == 0)
                            matchedStrong = true;
                    }
                }
            }

            bool hasXbld = false, hasRetplne = false;
            uintptr_t textBase = 0;
            size_t    textSize = 0;
            const uintptr_t secBase = base + static_cast<uintptr_t>(dos.e_lfanew)
                + offsetof(IMAGE_NT_HEADERS64, OptionalHeader) + nt.FileHeader.SizeOfOptionalHeader;

            for (WORD i = 0; i < nt.FileHeader.NumberOfSections && i < 64; ++i)
            {
                IMAGE_SECTION_HEADER sh{};
                if (!SafeReadImpl(secBase + i * sizeof(sh), &sh, sizeof(sh)))
                    break;
                char name[9] = {};
                std::memcpy(name, sh.Name, 8);
                if (std::strcmp(name, ".text") == 0 || (!textBase && (sh.Characteristics & IMAGE_SCN_MEM_EXECUTE)))
                {
                    textBase = base + sh.VirtualAddress;
                    textSize = sh.Misc.VirtualSize ? sh.Misc.VirtualSize : sh.SizeOfRawData;
                }
                if (std::strcmp(name, ".xbld") == 0) hasXbld = true;
                if (std::strcmp(name, ".retplne") == 0) hasRetplne = true;
            }
            hasScarlettSections = (hasXbld && hasRetplne);

            if (!textBase || !textSize)
                return false;

            out.base     = base;
            out.size     = imgSize;
            out.textBase = textBase;
            out.textSize = textSize;

            const auto& excDir = nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
            if (excDir.VirtualAddress && excDir.Size)
            {
                out.pdataBase = base + excDir.VirtualAddress;
                out.pdataSize = excDir.Size;
            }
            return true;
        }

        void DetectHostLabel(char* out, size_t cap)
        {
            wchar_t exePath[MAX_PATH] = {};
            if (!GetModuleFileNameW(nullptr, exePath, MAX_PATH))
            {
                std::snprintf(out, cap, "Windows");
                return;
            }
            const wchar_t* leaf = wcsrchr(exePath, L'\\');
            leaf = leaf ? leaf + 1 : exePath;

            g_isLeonidaHost = (_wcsnicmp(leaf, L"leonida", 7) == 0);
            if (g_isLeonidaHost)                          std::snprintf(out, cap, "Leonida");
            else if (_wcsnicmp(leaf, L"viper", 5) == 0)   std::snprintf(out, cap, "VIper");
            else if (_wcsnicmp(leaf, L"furrvi", 6) == 0)  std::snprintf(out, cap, "FurrVI");
            else if (_wcsnicmp(leaf, L"victory-fox", 11) == 0 || _wcsnicmp(leaf, L"foxhound", 8) == 0)
                std::snprintf(out, cap, "Foxhound");
            else if (_wcsnicmp(leaf, L"victory", 7) == 0) std::snprintf(out, cap, "VIctory");
            else
            {
                char u8[64] = {};
                WideCharToMultiByte(CP_UTF8, 0, leaf, -1, u8, sizeof(u8), nullptr, nullptr);
                std::snprintf(out, cap, "%s", u8[0] ? u8 : "Windows");
            }
        }

        uint8_t* AllocNear(uintptr_t target, size_t size)
        {
            SYSTEM_INFO si{};
            GetSystemInfo(&si);
            const uintptr_t gran = si.dwAllocationGranularity;
            const uintptr_t span = 0x70000000ull;
            const uintptr_t lo   = (target > span) ? (target - span) : 0x10000ull;
            const uintptr_t hi   = target + span;

            MEMORY_BASIC_INFORMATION mbi{};
            for (uintptr_t a = (target + gran) & ~(gran - 1); a < hi; a += gran)
            {
                if (VirtualQuery(reinterpret_cast<LPCVOID>(a), &mbi, sizeof(mbi)) != sizeof(mbi)) break;
                if (mbi.State != MEM_FREE)
                {
                    a = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
                    a -= gran;
                    continue;
                }
                if (void* p = VirtualAlloc(reinterpret_cast<LPVOID>(a), size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE))
                    return static_cast<uint8_t*>(p);
            }
            for (uintptr_t a = (target - gran) & ~(gran - 1); a > lo; a -= gran)
            {
                if (VirtualQuery(reinterpret_cast<LPCVOID>(a), &mbi, sizeof(mbi)) != sizeof(mbi)) break;
                if (mbi.State != MEM_FREE)
                {
                    a = reinterpret_cast<uintptr_t>(mbi.AllocationBase);
                    if (a < gran) break;
                    continue;
                }
                if (void* p = VirtualAlloc(reinterpret_cast<LPVOID>(a), size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE))
                    return static_cast<uint8_t*>(p);
            }
            return nullptr;
        }

        bool WriteCodeRaw(uintptr_t addr, const void* src, size_t len)
        {
            DWORD oldProt = 0;
            if (!VirtualProtect(reinterpret_cast<LPVOID>(addr), len, PAGE_EXECUTE_READWRITE, &oldProt))
                return false;
            std::memcpy(reinterpret_cast<void*>(addr), src, len);
            FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<LPCVOID>(addr), len);
            DWORD dummy = 0;
            VirtualProtect(reinterpret_cast<LPVOID>(addr), len, oldProt, &dummy);
            return true;
        }

        bool SafeWriteCode(uintptr_t addr, const void* src, size_t len)
        {
            using NtGetNextThreadFn = LONG(NTAPI*)(HANDLE, HANDLE, ACCESS_MASK, ULONG, ULONG, PHANDLE);
            static const NtGetNextThreadFn pNtGetNextThread = []() -> NtGetNextThreadFn {
                HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
                return ntdll ? reinterpret_cast<NtGetNextThreadFn>(GetProcAddress(ntdll, "NtGetNextThread")) : nullptr;
            }();

            std::vector<HANDLE> threads;
            threads.reserve(128);
            const DWORD self = GetCurrentThreadId();
            const DWORD pid  = GetCurrentProcessId();

            if (pNtGetNextThread)
            {
                HANDLE cur = nullptr, skipSelf = nullptr;
                for (;;)
                {
                    HANDLE next = nullptr;
                    const LONG st = pNtGetNextThread(GetCurrentProcess(), cur,
                        THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_LIMITED_INFORMATION, 0, 0, &next);
                    if (skipSelf) { CloseHandle(skipSelf); skipSelf = nullptr; }
                    if (st < 0 || !next) break;
                    cur = next;
                    if (GetThreadId(cur) == self) skipSelf = cur;
                    else threads.push_back(cur);
                }
            }
            if (threads.empty())
            {
                HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
                if (snap != INVALID_HANDLE_VALUE)
                {
                    THREADENTRY32 te{ sizeof(te) };
                    if (Thread32First(snap, &te))
                    {
                        do
                        {
                            if (te.th32OwnerProcessID != pid || te.th32ThreadID == self) continue;
                            if (HANDLE h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, te.th32ThreadID))
                                threads.push_back(h);
                        } while (Thread32Next(snap, &te));
                    }
                    CloseHandle(snap);
                }
            }

            bool ok = false;
            for (int attempt = 0; attempt < 40; ++attempt)
            {
                for (HANDLE h : threads) SuspendThread(h);
                bool clear = true;
                for (HANDLE h : threads)
                {
                    CONTEXT c{};
                    c.ContextFlags = CONTEXT_CONTROL;
                    if (GetThreadContext(h, &c) && c.Rip > addr && c.Rip < addr + len)
                    {
                        clear = false;
                        break;
                    }
                }
                if (clear) ok = WriteCodeRaw(addr, src, len);
                for (HANDLE h : threads) ResumeThread(h);
                if (clear) break;
                Sleep(1);
            }

            for (HANDLE h : threads) CloseHandle(h);
            return ok;
        }

        uintptr_t DecodeJumpTarget(uintptr_t p, size_t& jumpLen)
        {
            jumpLen = 0;
            uint8_t b[14] = {};
            if (!SafeReadImpl(p, b, sizeof(b))) return 0;
            if (b[0] == 0xE9)
            {
                int32_t rel = 0;
                std::memcpy(&rel, b + 1, 4);
                jumpLen = 5;
                return p + 5 + static_cast<intptr_t>(rel);
            }
            if (b[0] == 0xFF && b[1] == 0x25)
            {
                int32_t rel = 0;
                std::memcpy(&rel, b + 2, 4);
                uint64_t tgt = 0;
                if (SafeReadImpl(p + 6 + static_cast<intptr_t>(rel), &tgt, 8))
                {
                    jumpLen = 6;
                    return static_cast<uintptr_t>(tgt);
                }
            }
            if (b[0] == 0x48 && b[1] == 0xB8 && b[10] == 0xFF && b[11] == 0xE0)
            {
                uint64_t tgt = 0;
                std::memcpy(&tgt, b + 2, 8);
                jumpLen = 12;
                return static_cast<uintptr_t>(tgt);
            }
            return 0;
        }

        uintptr_t FindPattern(uintptr_t start, size_t size, const uint8_t* pat, size_t patLen)
        {
            if (!start || size < patLen || !patLen) return 0;
            uintptr_t cur = start;
            const uintptr_t end = start + size;
            while (cur < end)
            {
                MEMORY_BASIC_INFORMATION mbi{};
                if (!VirtualQuery(reinterpret_cast<LPCVOID>(cur), &mbi, sizeof(mbi))) break;
                const uintptr_t regEnd = (std::min)(end, reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize);
                if (mbi.State == MEM_COMMIT && !(mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) && regEnd >= cur + patLen)
                {
                    const auto* p = reinterpret_cast<const uint8_t*>(cur);
                    const size_t limit = static_cast<size_t>(regEnd - cur) - patLen;
                    __try
                    {
                        for (size_t i = 0; i <= limit; ++i)
                        {
                            if (p[i] == pat[0] && std::memcmp(p + i, pat, patLen) == 0)
                                return cur + i;
                        }
                    }
                    __except (EXCEPTION_EXECUTE_HANDLER) {}
                }
                if (regEnd <= cur) break;
                cur = regEnd;
            }
            return 0;
        }

        LRESULT CALLBACK SubclassWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
        {
            struct WndProcGuard {
                WndProcGuard()  { g_inWndProc.fetch_add(1, std::memory_order_acquire); }
                ~WndProcGuard() { g_inWndProc.fetch_sub(1, std::memory_order_release); }
            } guard;

            if (msg == WM_KEYDOWN || msg == WM_KEYUP || msg == WM_SYSKEYDOWN || msg == WM_SYSKEYUP)
            {
                const shvi_dword_t vk     = static_cast<shvi_dword_t>(wp);
                const shvi_word_t  rep    = static_cast<shvi_word_t>(lp & 0xFFFFu);
                const shvi_byte_t  scan   = static_cast<shvi_byte_t>((lp >> 16) & 0xFFu);
                const shvi_bool_t  ext    = (lp & (1u << 24)) ? 1 : 0;
                const shvi_bool_t  alt    = (lp & (1u << 29)) ? 1 : 0;
                const shvi_bool_t  wasDn  = (lp & (1u << 30)) ? 1 : 0;
                const shvi_bool_t  isUp   = (msg == WM_KEYUP || msg == WM_SYSKEYUP) ? 1 : 0;
                shvi::core::OnKeyboardEvent(vk, rep, scan, ext, alt, wasDn, isUp);
            }

            const bool menuOpen = g_menuCaptured.load(std::memory_order_acquire);
            const bool lockGame = g_lockGameInput.load(std::memory_order_acquire);
            if (menuOpen)
            {
                if (msg == WM_MOUSEMOVE)
                {
                    g_mouseMoved.store(true, std::memory_order_relaxed);
                    if (lockGame) return 0;
                }
                else if (msg == WM_LBUTTONDOWN)
                {
                    g_mouseMoved.store(true, std::memory_order_relaxed);
                    g_lmbDown.store(true, std::memory_order_relaxed);
                    g_lmbEdgeDown.store(true, std::memory_order_relaxed);
                    if (lockGame) return 0;
                }
                else if (msg == WM_LBUTTONUP)
                {
                    g_lmbDown.store(false, std::memory_order_relaxed);
                    g_lmbEdgeUp.store(true, std::memory_order_relaxed);
                    if (lockGame) return 0;
                }
                else if (msg == WM_MOUSEWHEEL)
                {
                    g_wheelAccum.fetch_add(GET_WHEEL_DELTA_WPARAM(wp), std::memory_order_relaxed);
                    if (lockGame) return 0;
                }
                else if (lockGame)
                {
                    switch (msg)
                    {
                    case WM_KEYDOWN:
                    case WM_CHAR:
                    case WM_DEADCHAR:
                    case WM_UNICHAR:
                    case WM_INPUT:
                        return 0;
                    case WM_SYSKEYDOWN:
                        if (((lp & (1u << 29)) == 0) && wp != VK_MENU && wp != VK_TAB && wp != VK_F4)
                            return 0;
                        break;
                    case WM_LBUTTONDBLCLK:
                    case WM_RBUTTONDOWN:
                    case WM_RBUTTONUP:
                    case WM_RBUTTONDBLCLK:
                    case WM_MBUTTONDOWN:
                    case WM_MBUTTONUP:
                    case WM_MBUTTONDBLCLK:
                    case WM_XBUTTONDOWN:
                    case WM_XBUTTONUP:
                    case WM_XBUTTONDBLCLK:
                    case WM_MOUSEHWHEEL:
                        return 0;
                    case WM_SETCURSOR:
                        if (LOWORD(lp) == HTCLIENT)
                        {
                            SetCursor(LoadCursorA(nullptr, IDC_ARROW));
                            return TRUE;
                        }
                        break;
                    default:
                        break;
                    }
                }
            }

            WNDPROC orig = g_origWndProc;
            return orig ? CallWindowProcW(orig, hwnd, msg, wp, lp)
                        : DefWindowProcW(hwnd, msg, wp, lp);
        }

        bool KeyDown(int vk)
        {
            return (GetAsyncKeyState(vk) & 0x8000) != 0;
        }

        bool EdgePress(bool down, bool& prev)
        {
            const bool edge = down && !prev;
            prev = down;
            return edge;
        }

        bool RepeatPress(bool down, RepeatState& st, uint64_t nowMs)
        {
            if (!down)
            {
                st.prev = false;
                st.nextRepeatMs = 0;
                return false;
            }
            if (!st.prev)
            {
                st.prev = true;
                st.nextRepeatMs = nowMs + 300;
                return true;
            }
            if (nowMs >= st.nextRepeatMs)
            {
                st.nextRepeatMs = nowMs + 75;
                return true;
            }
            return false;
        }

        void PollXInput(uint64_t nowMs)
        {
            if (!g_xinputTried)
            {
                g_xinputTried = true;
                // Load from System32 so a proxy xinput DLL beside the game cannot mask the physical pad.
                wchar_t sysDir[MAX_PATH] = {};
                const UINT sysLen = GetSystemDirectoryW(sysDir, MAX_PATH);
                static const wchar_t* const kDlls[] = { L"xinput1_4.dll", L"xinput1_3.dll", L"xinput9_1_0.dll" };
                for (const wchar_t* d : kDlls)
                {
                    std::wstring full = (sysLen > 0 && sysLen < MAX_PATH) ? (std::wstring(sysDir) + L"\\" + d) : std::wstring(d);
                    if (HMODULE m = LoadLibraryExW(full.c_str(), nullptr, 0))
                    {
                        g_xinputGetState = reinterpret_cast<XInputGetStateFn>(GetProcAddress(m, "XInputGetState"));
                        if (g_xinputGetState) break;
                    }
                }
            }
            if (!g_xinputGetState) return;

            if (g_activePadSlot >= 0)
            {
                if (nowMs - g_lastPadMs < 8) return;
                g_lastPadMs = nowMs;
                XINPUT_STATE st{};
                if (g_xinputGetState(static_cast<DWORD>(g_activePadSlot), &st) == ERROR_SUCCESS)
                {
                    g_lastPadState = st;
                    g_padConnected = true;
                    return;
                }
                g_activePadSlot = -1;
                g_padConnected = false;
                g_lastPadProbeMs = nowMs;
                return;
            }

            if (g_lastPadProbeMs != 0 && (nowMs - g_lastPadProbeMs) < 1000) return;
            g_lastPadProbeMs = nowMs;
            g_padConnected = false;
            for (DWORD i = 0; i < 4; ++i)
            {
                XINPUT_STATE st{};
                if (g_xinputGetState(i, &st) == ERROR_SUCCESS)
                {
                    g_activePadSlot = static_cast<int>(i);
                    g_lastPadState = st;
                    g_padConnected = true;
                    g_lastPadMs = nowMs;
                    break;
                }
            }
        }
    }

    void    SetSelfModule(HMODULE mod) { g_selfModule = mod; }
    HMODULE GetSelfModule()            { return g_selfModule; }
    const char* HostName()             { return g_hostName; }

    void SetConfigDirOverride(const char* dir)
    {
        if (dir) strncpy_s(g_configOverride, sizeof(g_configOverride), dir, _TRUNCATE);
    }

    const char* ConfigDir()
    {
        static char s_dir[MAX_PATH] = {};
        if (s_dir[0]) return s_dir;
        if (g_configOverride[0])
        {
            strncpy_s(s_dir, sizeof(s_dir), g_configOverride, _TRUNCATE);
            return s_dir;
        }

        wchar_t wdir[MAX_PATH] = {};
        if (GetEnvironmentVariableW(L"LOCALAPPDATA", wdir, MAX_PATH))
        {
            std::wstring path = std::wstring(wdir) + L"\\ScriptHookVI";
            CreateDirectoryW(path.c_str(), nullptr);
            WideCharToMultiByte(CP_UTF8, 0, path.c_str(), -1, s_dir, sizeof(s_dir), nullptr, nullptr);
            if (s_dir[0]) return s_dir;
        }
        if (g_selfModule && GetModuleFileNameW(g_selfModule, wdir, MAX_PATH))
        {
            if (wchar_t* slash = wcsrchr(wdir, L'\\')) *slash = L'\0';
            WideCharToMultiByte(CP_UTF8, 0, wdir, -1, s_dir, sizeof(s_dir), nullptr, nullptr);
        }
        return s_dir;
    }

    void AttachWindow(HWND hwnd)
    {
        if (!hwnd || g_hwnd.load(std::memory_order_acquire) == hwnd) return;
        DetachWindow();
        g_origWndProc = reinterpret_cast<WNDPROC>(
            SetWindowLongPtrW(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&SubclassWndProc)));
        if (g_origWndProc)
            g_hwnd.store(hwnd, std::memory_order_release);
    }

    void DetachWindow()
    {
        HWND h = g_hwnd.exchange(nullptr, std::memory_order_acq_rel);
        if (h && g_origWndProc && IsWindow(h))
            SetWindowLongPtrW(h, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(g_origWndProc));
        for (int i = 0; i < 200 && g_inWndProc.load(std::memory_order_acquire) > 0; ++i)
            Sleep(1);
        g_origWndProc = nullptr;
    }

    void SetMenuCaptured(int mode)
    {
        const bool open = (mode != 0);
        const bool lock = (mode == 1);
        g_menuCaptured.store(open, std::memory_order_release);
        g_lockGameInput.store(lock, std::memory_order_release);
        if (auto hook = g_menuCursorHook.load(std::memory_order_acquire)) hook(open ? 1 : 0);
        if (open && lock)
        {
            ClipCursor(nullptr);
        }
        else if (!open)
        {
            g_lmbDown.store(false, std::memory_order_relaxed);
            g_lmbEdgeDown.store(false, std::memory_order_relaxed);
            g_lmbEdgeUp.store(false, std::memory_order_relaxed);
        }
    }

    void SetMenuCursorHook(void (*hook)(int)) { g_menuCursorHook.store(hook, std::memory_order_release); }

    bool IsMenuCaptured()          { return g_menuCaptured.load(std::memory_order_acquire); }
    void SetCustomToggleVk(uint32_t vk) { g_customToggleVk.store(vk, std::memory_order_release); }
    bool IsUnloadRequested()       { return g_unloadReq.load(std::memory_order_acquire); }
    void RequestUnloadNow()        { g_unloadReq.store(true, std::memory_order_release); }
    void RequestReloadPluginsNow() { g_reloadReq.store(true, std::memory_order_release); }
    bool ConsumeReloadPluginsRequest() { return g_reloadReq.exchange(false, std::memory_order_acq_rel); }

    void PollInput(NodInput& out, float screenW, float screenH, const char* hostName)
    {
        std::memset(&out, 0, sizeof(out));
        const uint64_t nowMs = shvi::platform::GetTimeMs();
        static const double kInvQpf = []() {
            LARGE_INTEGER f{};
            QueryPerformanceFrequency(&f);
            return f.QuadPart ? (1.0 / static_cast<double>(f.QuadPart)) : 0.0;
        }();
        LARGE_INTEGER qNow{};
        QueryPerformanceCounter(&qNow);
        const float dt = (g_lastInputQpc && kInvQpf > 0.0)
            ? std::clamp(static_cast<float>((qNow.QuadPart - g_lastInputQpc) * kInvQpf), 0.0001f, 0.1f)
            : (1.0f / 60.0f);
        g_lastInputQpc = qNow.QuadPart;

        out.screenW  = screenW;
        out.screenH  = screenH;
        out.dt       = dt;
        out.dpiScale = std::clamp(screenH / 1080.0f, 0.85f, 2.25f);
        out.hostName = hostName ? hostName : g_hostName;

        HWND hwnd = g_hwnd.load(std::memory_order_acquire);
        const bool focused = (!hwnd) || (GetForegroundWindow() == hwnd);
        const bool menuOpen = g_menuCaptured.load(std::memory_order_acquire);

        if (!focused)
        {
            out.gamepadConnected = g_padConnected ? 1 : 0;
            return;
        }

        if (menuOpen && g_lockGameInput.load(std::memory_order_acquire))
            ClipCursor(nullptr);

        PollXInput(nowMs);
        out.gamepadConnected = g_padConnected ? 1 : 0;

        const WORD padBtns = g_padConnected ? g_lastPadState.Gamepad.wButtons : 0;

#if !defined(VODKARUS_EMBED)
        if (EdgePress(KeyDown(VK_END), g_prevEnd))
            RequestUnloadNow();
#endif

        const uint32_t customVk = g_customToggleVk.load(std::memory_order_acquire);
        const bool kbToggle = KeyDown(VK_INSERT) || (!g_isLeonidaHost && KeyDown(VK_F4)) || KeyDown(VK_F8) || KeyDown(VK_MULTIPLY)
            || (customVk != 0 && KeyDown(static_cast<int>(customVk)));
        const bool padToggle = g_padConnected
            && (padBtns & XINPUT_GAMEPAD_RIGHT_SHOULDER)
            && (padBtns & XINPUT_GAMEPAD_DPAD_LEFT);
        out.toggleMenu = EdgePress(kbToggle || padToggle, g_prevToggle) ? 1 : 0;

        if (!menuOpen && !out.toggleMenu)
            return;

        if (hwnd)
        {
            POINT pt{};
            if (GetCursorPos(&pt) && ScreenToClient(hwnd, &pt))
            {
                RECT rc{};
                GetClientRect(hwnd, &rc);
                const float cw = static_cast<float>((std::max)(1L, rc.right - rc.left));
                const float ch = static_cast<float>((std::max)(1L, rc.bottom - rc.top));
                out.mouseX = static_cast<float>(pt.x) * (screenW / cw);
                out.mouseY = static_cast<float>(pt.y) * (screenH / ch);
            }
        }

        bool lmbDown = g_lmbDown.load(std::memory_order_relaxed);
        bool lmbUp   = g_lmbEdgeUp.exchange(false, std::memory_order_relaxed);
        if (lmbDown && !KeyDown(VK_LBUTTON))
        {
            g_lmbDown.store(false, std::memory_order_relaxed);
            lmbDown = false;
            lmbUp   = true;
        }
        out.mouseDown     = lmbDown ? 1 : 0;
        out.mousePressed  = g_lmbEdgeDown.exchange(false, std::memory_order_relaxed) ? 1 : 0;
        out.mouseReleased = lmbUp ? 1 : 0;
        out.mouseWheel    = static_cast<float>(g_wheelAccum.exchange(0, std::memory_order_relaxed)) / 120.0f;
        out.hasPointer    = g_mouseMoved.load(std::memory_order_relaxed) ? 1 : 0;

        const bool padRt = g_padConnected && (g_lastPadState.Gamepad.bRightTrigger > 80);

        const bool upRaw    = KeyDown(VK_UP)    || KeyDown(VK_NUMPAD8) || ((padBtns & XINPUT_GAMEPAD_DPAD_UP) != 0);
        const bool downRaw  = KeyDown(VK_DOWN)  || KeyDown(VK_NUMPAD2) || ((padBtns & XINPUT_GAMEPAD_DPAD_DOWN) != 0);
        const bool leftRaw  = KeyDown(VK_LEFT)  || KeyDown(VK_NUMPAD4) || (((padBtns & XINPUT_GAMEPAD_DPAD_LEFT) != 0) && !(padBtns & XINPUT_GAMEPAD_RIGHT_SHOULDER));
        const bool rightRaw = KeyDown(VK_RIGHT) || KeyDown(VK_NUMPAD6) || ((padBtns & XINPUT_GAMEPAD_DPAD_RIGHT) != 0);

        const bool acceptRaw = KeyDown(VK_RETURN) || KeyDown(VK_SPACE) || KeyDown(VK_NUMPAD5) || ((padBtns & XINPUT_GAMEPAD_A) != 0);
        const bool backRaw   = KeyDown(VK_BACK)   || KeyDown(VK_ESCAPE)|| KeyDown(VK_NUMPAD0) || ((padBtns & XINPUT_GAMEPAD_B) != 0);

        const bool shiftHeld = KeyDown(VK_SHIFT);
        const bool tabPrevRaw = (shiftHeld && KeyDown(VK_TAB)) || KeyDown(VK_NUMPAD7) || ((padBtns & XINPUT_GAMEPAD_LEFT_SHOULDER) != 0);
        const bool tabNextRaw = (!shiftHeld && KeyDown(VK_TAB)) || KeyDown(VK_NUMPAD9)
            || (((padBtns & XINPUT_GAMEPAD_RIGHT_SHOULDER) != 0) && !(padBtns & XINPUT_GAMEPAD_DPAD_LEFT));

        out.navUp     = RepeatPress(upRaw,    g_repUp,    nowMs) ? 1 : 0;
        out.navDown   = RepeatPress(downRaw,  g_repDown,  nowMs) ? 1 : 0;
        out.navLeft   = RepeatPress(leftRaw,  g_repLeft,  nowMs) ? 1 : 0;
        out.navRight  = RepeatPress(rightRaw, g_repRight, nowMs) ? 1 : 0;
        out.navAccept = EdgePress(acceptRaw,  g_prevAccept)  ? 1 : 0;
        out.navBack   = EdgePress(backRaw,    g_prevBack)    ? 1 : 0;
        out.tabPrev   = EdgePress(tabPrevRaw, g_prevTabPrev) ? 1 : 0;
        out.tabNext   = EdgePress(tabNextRaw, g_prevTabNext) ? 1 : 0;
        out.navFast   = (shiftHeld || padRt) ? 1 : 0;

        if (KeyDown(VK_PRIOR)) out.mouseWheel += 0.35f;
        if (KeyDown(VK_NEXT))  out.mouseWheel -= 0.35f;
        {
            const SHORT rx = g_padConnected ? g_lastPadState.Gamepad.sThumbRX : 0;
            out.cardPrev = EdgePress(rx < -20000, g_prevCardPrev) ? 1 : 0;
            out.cardNext = EdgePress(rx >  20000, g_prevCardNext) ? 1 : 0;
        }
        if (g_padConnected)
        {
            const SHORT ry = g_lastPadState.Gamepad.sThumbRY;
            if (ry > 9000 || ry < -9000)
                out.mouseWheel += (static_cast<float>(ry) / 32767.0f) * 0.45f;
        }
    }

    DetourSite* InstallDetour(uintptr_t target, size_t stealLen, void* replacement, void** trampolineOut)
    {
        if (!target || stealLen < 5 || stealLen > 24 || !replacement)
            return nullptr;

        uint8_t orig[32] = {};
        if (!SafeReadImpl(target, orig, stealLen))
            return nullptr;

        uint8_t* cave = AllocNear(target, 64);
        if (!cave)
            return nullptr;

        uint8_t* relay = cave;
        relay[0] = 0xFF; relay[1] = 0x25;
        std::memset(relay + 2, 0, 4);
        uint64_t repAddr = reinterpret_cast<uint64_t>(replacement);
        std::memcpy(relay + 6, &repAddr, 8);

        uint8_t* tramp = cave + 16;
        std::memcpy(tramp, orig, stealLen);
        tramp[stealLen + 0] = 0xFF;
        tramp[stealLen + 1] = 0x25;
        std::memset(tramp + stealLen + 2, 0, 4);
        uint64_t retAddr = static_cast<uint64_t>(target + stealLen);
        std::memcpy(tramp + stealLen + 6, &retAddr, 8);

        FlushInstructionCache(GetCurrentProcess(), cave, 64);

        if (trampolineOut)
            *trampolineOut = tramp;

        uint8_t patch[32] = {};
        std::memset(patch, 0x90, stealLen);
        patch[0] = 0xE9;
        const int64_t rel = reinterpret_cast<intptr_t>(relay) - static_cast<intptr_t>(target + 5);
        if (rel < INT32_MIN || rel > INT32_MAX)
        {
            VirtualFree(cave, 0, MEM_RELEASE);
            return nullptr;
        }
        const int32_t rel32 = static_cast<int32_t>(rel);
        std::memcpy(patch + 1, &rel32, 4);

        if (!SafeWriteCode(target, patch, stealLen))
        {
            VirtualFree(cave, 0, MEM_RELEASE);
            return nullptr;
        }

        auto* site = new DetourSite();
        site->addr = target;
        site->len  = stealLen;
        std::memcpy(site->orig, orig, stealLen);
        site->cave = cave;
        return site;
    }

    void RestoreDetour(DetourSite*& site)
    {
        if (!site) return;
        SafeWriteCode(site->addr, site->orig, site->len);
        if (site->cave)
        {
            std::lock_guard<std::mutex> lock(g_retiredMutex);
            g_retiredCaves.push_back(site->cave);
        }
        delete site;
        site = nullptr;
    }

    void FreeRetiredCaves()
    {
        std::vector<uint8_t*> caves;
        {
            std::lock_guard<std::mutex> lock(g_retiredMutex);
            caves.swap(g_retiredCaves);
        }
        for (uint8_t* c : caves)
            if (c) VirtualFree(c, 0, MEM_RELEASE);
    }
}

namespace shvi::platform
{
    static void CallWithFinallyInner(void (*fn)(void*), void (*finallyFn)(void*), void* arg)
    {
        __try
        {
            fn(arg);
        }
        __finally
        {
            if (finallyFn) finallyFn(arg);
        }
    }

    bool CallProtected(void (*fn)(void*), void* arg)
    {
        if (!fn) return false;
        __try
        {
            fn(arg);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    bool CallProtectedWithFinally(void (*fn)(void*), void (*finallyFn)(void*), void* arg)
    {
        if (!fn) return false;
        __try
        {
            CallWithFinallyInner(fn, finallyFn, arg);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    bool SafeRead(uintptr_t addr, void* dst, size_t len)
    {
        return shvi::win32::SafeReadImpl(addr, dst, len);
    }

    uint64_t GetTimeMs()
    {
        return GetTickCount64();
    }

    void SleepMs(uint32_t ms)
    {
        Sleep(ms);
    }

    void LogLine(const char* text)
    {
        if (!text) return;
        std::lock_guard<std::mutex> lock(shvi::win32::g_logMutex);
        shvi::win32::EnsureLogOpen();
        if (!shvi::win32::g_logFile) return;

        SYSTEMTIME st{};
        GetLocalTime(&st);
        std::fprintf(shvi::win32::g_logFile, "[%02u:%02u:%02u.%03u] %s\n",
            st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, text);
        std::fflush(shvi::win32::g_logFile);
    }

    bool LocateGameImage(ImageInfo& out)
    {
        out = {};
        shvi::win32::DetectHostLabel(shvi::win32::g_hostName, sizeof(shvi::win32::g_hostName));

        ImageInfo bestFallback{};

        HMODULE mods[1024] = {};
        DWORD needed = 0;
        if (EnumProcessModules(GetCurrentProcess(), mods, sizeof(mods), &needed))
        {
            const DWORD count = (std::min<DWORD>)(needed / sizeof(HMODULE), 1024);
            for (DWORD i = 0; i < count; ++i)
            {
                ImageInfo cand{};
                bool strong = false, scarlett = false;
                if (shvi::win32::ParseGuestPe(reinterpret_cast<uintptr_t>(mods[i]), cand, strong, scarlett))
                {
                    if (strong)
                    {
                        std::snprintf(cand.hostName, sizeof(cand.hostName), "%s", shvi::win32::g_hostName);
                        out = cand;
                        return true;
                    }
                    if (scarlett && cand.size > bestFallback.size)
                        bestFallback = cand;
                }
            }
        }

        uintptr_t addr = 0x10000ull;
        MEMORY_BASIC_INFORMATION mbi{};
        while (VirtualQuery(reinterpret_cast<LPCVOID>(addr), &mbi, sizeof(mbi)) == sizeof(mbi))
        {
            const uintptr_t base = reinterpret_cast<uintptr_t>(mbi.BaseAddress);
            if (mbi.State == MEM_COMMIT && base == reinterpret_cast<uintptr_t>(mbi.AllocationBase)
                && !(mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
            {
                ImageInfo cand{};
                bool strong = false, scarlett = false;
                if (shvi::win32::ParseGuestPe(base, cand, strong, scarlett))
                {
                    if (strong)
                    {
                        std::snprintf(cand.hostName, sizeof(cand.hostName), "%s", shvi::win32::g_hostName);
                        out = cand;
                        return true;
                    }
                    if (scarlett && cand.size > bestFallback.size)
                        bestFallback = cand;
                }
            }
            const uintptr_t next = base + mbi.RegionSize;
            if (next <= addr) break;
            addr = next;
        }

        if (bestFallback.base)
        {
            std::snprintf(bestFallback.hostName, sizeof(bestFallback.hostName), "%s", shvi::win32::g_hostName);
            out = bestFallback;
            return true;
        }
        return false;
    }

    bool HookUpdateAll(const ImageInfo& img, UpdateAllFn detour, UpdateAllFn* origOut)
    {
        if (!img.base || !img.textBase || !detour || !origOut) return false;

        uintptr_t target = shvi::win32::FindPattern(
            img.textBase, img.textSize, shvi::win32::kUpdateAllSig, sizeof(shvi::win32::kUpdateAllSig));

        if (target)
        {
            void* tramp = nullptr;
            shvi::win32::g_updateSite = shvi::win32::InstallDetour(
                target, shvi::win32::kUpdateAllStealLen, reinterpret_cast<void*>(detour), &tramp);
            if (shvi::win32::g_updateSite && tramp)
            {
                *origOut = reinterpret_cast<UpdateAllFn>(tramp);
                LogLine("shvi: hooked scrThread::UpdateAll via signature");
                return true;
            }
            return false;
        }

        const uintptr_t fallback = img.base + shvi::win32::kUpdateAllFallbackRva;
        size_t jmpLen = 0;
        const uintptr_t chainedTarget = shvi::win32::DecodeJumpTarget(fallback, jmpLen);
        if (chainedTarget && jmpLen >= 5)
        {
            *origOut = reinterpret_cast<UpdateAllFn>(chainedTarget);
            void* unusedTramp = nullptr;
            shvi::win32::g_updateSite = shvi::win32::InstallDetour(
                fallback, jmpLen, reinterpret_cast<void*>(detour), &unusedTramp);
            if (shvi::win32::g_updateSite)
            {
                LogLine("shvi: hooked scrThread::UpdateAll (chained after runtime jump)");
                return true;
            }
            *origOut = nullptr;
        }

        return false;
    }

    void UnhookUpdateAll()
    {
        shvi::win32::RestoreDetour(shvi::win32::g_updateSite);
    }

    void ReleaseDetourMemory()
    {
        shvi::win32::FreeRetiredCaves();
    }

    void* ConvertCurrentThreadToFiber()
    {
        return IsThreadAFiber() ? GetCurrentFiber() : ConvertThreadToFiber(nullptr);
    }

    void* CreateFiberHandle(size_t stackBytes, FiberFn fn, void* arg)
    {
        return CreateFiber(stackBytes, reinterpret_cast<LPFIBER_START_ROUTINE>(fn), arg);
    }

    void SwitchFiber(void* fiber)
    {
        if (fiber) SwitchToFiber(fiber);
    }

    void DeleteFiberHandle(void* fiber)
    {
        if (fiber) DeleteFiber(fiber);
    }

    static void ScanPluginDir(const std::wstring& dir)
    {
        const std::wstring query = dir + L"\\*.asi";
        WIN32_FIND_DATAW fd{};
        HANDLE h = FindFirstFileW(query.c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) return;

        do
        {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            const std::wstring full = dir + L"\\" + fd.cFileName;
            if (GetModuleHandleW(full.c_str()) || GetModuleHandleW(fd.cFileName)) continue;

            char name8[MAX_PATH] = {};
            WideCharToMultiByte(CP_UTF8, 0, fd.cFileName, -1, name8, sizeof(name8), nullptr, nullptr);

            if (HMODULE mod = LoadLibraryW(full.c_str()))
            {
                std::lock_guard<std::mutex> lock(shvi::win32::g_pluginMutex);
                shvi::win32::g_loadedPlugins.push_back(mod);

                char msg[320];
                std::snprintf(msg, sizeof(msg), "shvi: loaded plugin '%s'", name8);
                LogLine(msg);
            }
            else
            {
                char msg[320];
                std::snprintf(msg, sizeof(msg), "shvi: failed to load plugin '%s' (err=%lu)", name8, GetLastError());
                LogLine(msg);
            }
        } while (FindNextFileW(h, &fd));

        FindClose(h);
    }

    void LoadPlugins(const char* overrideDir)
    {
#if defined(VODKARUS_EMBED)
        (void)overrideDir;
        return;
#endif
        std::vector<std::wstring> dirs;

        if (overrideDir && overrideDir[0])
        {
            wchar_t wbuf[MAX_PATH] = {};
            MultiByteToWideChar(CP_UTF8, 0, overrideDir, -1, wbuf, MAX_PATH);
            dirs.emplace_back(wbuf);
        }

        auto addRelative = [&](HMODULE mod) {
            wchar_t p[MAX_PATH] = {};
            if (GetModuleFileNameW(mod, p, MAX_PATH))
            {
                if (wchar_t* slash = wcsrchr(p, L'\\'))
                {
                    *slash = L'\0';
                    dirs.push_back(std::wstring(p) + L"\\scripts");
                    dirs.push_back(std::wstring(p) + L"\\asi");
                    dirs.push_back(std::wstring(p));
                }
            }
        };

        if (shvi::win32::g_selfModule) addRelative(shvi::win32::g_selfModule);
        addRelative(nullptr);

        for (const auto& d : dirs)
            ScanPluginDir(d);
    }

    void UnloadPlugins()
    {
        std::vector<HMODULE> mods;
        {
            std::lock_guard<std::mutex> lock(shvi::win32::g_pluginMutex);
            mods.swap(shvi::win32::g_loadedPlugins);
        }
        for (auto it = mods.rbegin(); it != mods.rend(); ++it)
        {
            if (*it) FreeLibrary(*it);
        }
    }

    void RequestReloadPlugins()
    {
        shvi::win32::RequestReloadPluginsNow();
    }

    void SuspendUiCallbacks()
    {
        shvi::dx12::SuspendUiCallbacks();
    }

    void ResumeUiCallbacks()
    {
        shvi::dx12::ResumeUiCallbacks();
    }

    const NodHostBridge* GetHostBridge()
    {
        return shvi::dx12::GetHostBridge();
    }

    void RequestUnload()
    {
        shvi::win32::RequestUnloadNow();
    }
}
