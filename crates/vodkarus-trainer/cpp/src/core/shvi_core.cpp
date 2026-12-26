#include "shvi_core.h"
#include "shvi_platform.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <vector>
#if defined(_MSC_VER)
#include <intrin.h>
#endif

namespace shvi::core
{
    namespace
    {

        struct alignas(16) NativeCallCtx
        {
            uint64_t* args      = nullptr;
            void*     ret       = nullptr;
            int32_t   argCount  = 0;
            uint32_t  reserved  = 0;
            uint64_t  padAlign  = 0;

            alignas(16) uint64_t argStack[32] = {};
            alignas(16) uint64_t retStack[4]  = {};

            uint64_t pendingHash = 0;
            uint64_t pendingPad  = 0;

            void reset(uint64_t hash) noexcept
            {
                if (argCount > 0)
                    std::memset(argStack, 0, static_cast<size_t>(argCount) * sizeof(uint64_t));
                args        = argStack;
                ret         = retStack;
                argCount    = 0;
                reserved    = 0;
                pendingHash = hash;
                std::memset(retStack, 0, sizeof(retStack));
            }

            void push64(uint64_t v) noexcept
            {
                if (argCount < 32)
                    argStack[argCount++] = v;
            }
        };

        using NativeHandler      = void (*)(NativeCallCtx*);
        using NativeLockFn       = void (*)(void*);
        using EntityGuidFn       = uint64_t (*)(uintptr_t entity, void* out16, int mode);
        using DisableAllInputsFn = int64_t (*)(uintptr_t ctrl, int32_t durationMs, uint32_t flags);
        using GetFinalCamMatFn   = void (*)(float* outMat4x4);
        using GetFinalCamFovFn   = float (*)();
        using SetEntityMaskLutFn = void (*)(void* mgr, uint32_t channel, const float* rgbaAligned16, float intensity, float weight);

        struct WorldPoolState
        {
            bool         ready      = false;
            uintptr_t    typePools  = 0;
            uintptr_t    lockObj    = 0;
            NativeLockFn lockFn     = nullptr;
            NativeLockFn unlockFn   = nullptr;
            EntityGuidFn guidFn     = nullptr;
        };

        struct ControlLockState
        {
            bool               ready            = false;
            uintptr_t          mainCtrl         = 0;
            uintptr_t          emptyCtrl        = 0;
            uintptr_t          defaultFlagsAddr = 0;
            DisableAllInputsFn disableAllFn     = nullptr;
        };

        struct EntityMaskLutState
        {
            bool               ready      = false;
            uintptr_t          mgrPtrAddr = 0;
            SetEntityMaskLutFn setColorFn = nullptr;
        };

        struct RenderCamState
        {
            bool             vpReady      = false;
            bool             frameReady   = false;
            uintptr_t        vpIdxBase    = 0;
            uintptr_t        vpArray      = 0;
            uint32_t         vpStride     = 0x730u;
            GetFinalCamMatFn getCamMatFn  = nullptr;
            GetFinalCamFovFn getCamFovFn  = nullptr;
        };

        struct ScriptEntry
        {
            shvi_module_t    module   = nullptr;
            ShviScriptMainFn entry    = nullptr;
            void*            fiber    = nullptr;
            uint64_t         wakeAtMs = 0;
            bool             dead     = false;
            bool             terminated = false;
        };

        struct NativeSlot
        {
            uint64_t      hash = 0;
            NativeHandler fn   = nullptr;
        };

        constexpr uint32_t kFlatTableSize = 16384u;
        constexpr uint32_t kFlatTableMask = kFlatTableSize - 1u;

        inline uint32_t HashMix(uint64_t h) noexcept
        {
            h ^= h >> 33;
            h *= 0xFF51AFD7ED558CCDull;
            h ^= h >> 33;
            return static_cast<uint32_t>(h) & kFlatTableMask;
        }

        NativeSlot g_flatHandlers[kFlatTableSize]{};
        size_t     g_handlerCount = 0;

        void ClearFlatHandlers() noexcept
        {
            std::memset(g_flatHandlers, 0, sizeof(g_flatHandlers));
            g_handlerCount = 0;
        }

        void InsertFlatHandler(uint64_t hash, NativeHandler fn) noexcept
        {
            if (!hash || !fn) return;
            uint32_t idx = HashMix(hash);
            for (uint32_t step = 0; step < kFlatTableSize; ++step)
            {
                auto& s = g_flatHandlers[idx];
                if (s.hash == 0)
                {
                    s.hash = hash;
                    s.fn   = fn;
                    ++g_handlerCount;
                    return;
                }
                if (s.hash == hash)
                    return;
                idx = (idx + 1u) & kFlatTableMask;
            }
        }

        NativeHandler FindFlatHandler(uint64_t hash) noexcept
        {
            if (!hash || g_handlerCount == 0) return nullptr;
            uint32_t idx = HashMix(hash);
            for (uint32_t step = 0; step < kFlatTableSize; ++step)
            {
                const auto& s = g_flatHandlers[idx];
                if (s.hash == hash) return s.fn;
                if (s.hash == 0)    return nullptr;
                idx = (idx + 1u) & kFlatTableMask;
            }
            return nullptr;
        }

        std::mutex g_scriptMutex;
        std::mutex g_tickMutex;
        std::vector<std::unique_ptr<ScriptEntry>> g_scripts;
        std::vector<ScriptEntry*> g_activeScratch;

        std::mutex g_cbMutex;
        std::vector<ShviKeyboardHandler> g_keyHandlers;
        std::vector<ShviPresentCallback> g_presentCallbacks;
        std::atomic<uint32_t> g_keyHandlerCount{ 0 };
        std::atomic<uint32_t> g_presentCallbackCount{ 0 };

        platform::ImageInfo g_image{};
        platform::UpdateAllFn g_origUpdateAll = nullptr;
        WorldPoolState g_worldPools{};
        ControlLockState g_ctrlLock{};
        EntityMaskLutState g_maskLut{};
        RenderCamState g_renderCam{};

        std::atomic<bool>     g_initialized{ false };
        std::atomic<bool>     g_draining{ false };
        std::atomic<bool>     g_shuttingDown{ false };
        std::atomic<bool>     g_embedded{ false };
        std::atomic<uint64_t> g_ticks{ 0 };
        std::atomic<uint32_t> g_frameTag{ 0 };
        std::atomic<int32_t>  g_inFlight{ 0 };
        std::atomic<int32_t>  g_inCb{ 0 };
        std::atomic<uint32_t> g_nativeFaultLogCount{ 0 };
        int32_t               g_lastD10 = -1;
        uint32_t              g_subTickInFrame = 0;

        thread_local void*        tl_mainFiber     = nullptr;
        thread_local ScriptEntry* tl_currentScript = nullptr;
        thread_local NativeCallCtx tl_nativeCtx{};

        struct PeRuntimeFunc { uint32_t beginAddr; uint32_t endAddr; uint32_t unwindAddr; };

        bool ExtractStubHash(const uint8_t* fn, uint32_t scanLen, const uint8_t* textLo, const uint8_t* textHi, uint64_t& outHash)
        {
            if (!fn || fn < textLo || fn + scanLen > textHi || scanLen < 12)
                return false;

            for (uint32_t i = 0; i + 10 < scanLen; ++i)
            {
                if (fn[i] != 0x83 || fn[i + 1] != 0x79 || fn[i + 2] != 0x10 || fn[i + 3] != 0x00)
                    continue;

                const uint8_t* branch = nullptr;
                const uint32_t lim = (scanLen < i + 18) ? scanLen : (i + 18);
                for (uint32_t k = i + 4; k + 2 <= lim; ++k)
                {
                    if (fn[k] == 0x78)
                    {
                        branch = fn + k + 2 + static_cast<int8_t>(fn[k + 1]);
                        break;
                    }
                    if (k + 6 <= scanLen && fn[k] == 0x0F && fn[k + 1] == 0x88)
                    {
                        int32_t rel = 0;
                        std::memcpy(&rel, fn + k + 2, sizeof(rel));
                        branch = fn + k + 6 + rel;
                        break;
                    }
                }

                if (!branch || branch < textLo || branch + 26 > textHi)
                    return false;

                for (uint32_t m = 0; m < 24 && (branch + m + 10) <= textHi; ++m)
                {
                    if ((branch[m] == 0x48 || branch[m] == 0x49) && branch[m + 1] >= 0xB8 && branch[m + 1] <= 0xBF)
                    {
                        uint64_t h = 0;
                        std::memcpy(&h, branch + m + 2, sizeof(h));
                        if (h != 0)
                        {
                            outHash = h;
                            return true;
                        }
                    }
                }
                return false;
            }
            return false;
        }

        struct ResolveArgs { const platform::ImageInfo* img; size_t count; };

        void FillPeBoundsIfMissing(platform::ImageInfo& img)
        {
            if (!img.base || (img.textBase && img.pdataBase)) return;
            uint16_t mz = 0;
            int32_t lfanew = 0;
            if (!platform::SafeRead(img.base, &mz, 2) || mz != 0x5A4Du) return;
            if (!platform::SafeRead(img.base + 0x3Cu, &lfanew, 4) || lfanew <= 0 || lfanew > 0x1000) return;

            uint32_t peSig = 0;
            uint16_t numSec = 0, optSize = 0, optMagic = 0;
            const uintptr_t nt = img.base + static_cast<uintptr_t>(lfanew);
            if (!platform::SafeRead(nt, &peSig, 4) || peSig != 0x00004550u) return;
            if (!platform::SafeRead(nt + 6, &numSec, 2) || !platform::SafeRead(nt + 20, &optSize, 2)) return;
            if (!platform::SafeRead(nt + 24, &optMagic, 2) || optMagic != 0x020Bu) return;

            if (!img.pdataBase)
            {

                uint32_t excRva = 0, excSize = 0;
                if (platform::SafeRead(nt + 0xA0u, &excRva, 4) && platform::SafeRead(nt + 0xA4u, &excSize, 4)
                    && excRva && excSize)
                {
                    img.pdataBase = img.base + excRva;
                    img.pdataSize = excSize;
                }
            }

            if (!img.textBase)
            {
                const uintptr_t secBase = nt + 24u + optSize;
                for (uint16_t i = 0; i < numSec && i < 64; ++i)
                {
                    uint8_t sh[40] = {};
                    if (!platform::SafeRead(secBase + i * 40u, sh, sizeof(sh))) break;
                    uint32_t vsize = 0, rva = 0, rsize = 0, chars = 0;
                    std::memcpy(&vsize, sh + 8, 4);
                    std::memcpy(&rva,   sh + 12, 4);
                    std::memcpy(&rsize, sh + 16, 4);
                    std::memcpy(&chars, sh + 36, 4);
                    if (std::memcmp(sh, ".text", 5) == 0 || (chars & 0x20000000u))
                    {
                        img.textBase = img.base + rva;
                        img.textSize = vsize ? vsize : rsize;
                        break;
                    }
                }
            }
        }

        void ResolveNativeHandlersBody(void* arg)
        {
            auto* a = static_cast<ResolveArgs*>(arg);
            const platform::ImageInfo& img = *a->img;
            ClearFlatHandlers();
            if (!img.base || !img.textBase || !img.textSize)
                return;

            const auto* textLo = reinterpret_cast<const uint8_t*>(img.textBase);
            const auto* textHi = textLo + img.textSize;

            if (img.pdataBase && img.pdataSize >= sizeof(PeRuntimeFunc))
            {
                const auto* funcs = reinterpret_cast<const PeRuntimeFunc*>(img.pdataBase);
                const size_t count = img.pdataSize / sizeof(PeRuntimeFunc);
                for (size_t i = 0; i < count; ++i)
                {
                    const auto& rf = funcs[i];
                    if (rf.endAddr <= rf.beginAddr)
                        continue;
                    const auto* fn = reinterpret_cast<const uint8_t*>(img.base + rf.beginAddr);
                    const uint32_t fnSize = rf.endAddr - rf.beginAddr;
                    const uint32_t scanLen = fnSize < 64u ? fnSize : 64u;
                    uint64_t hash = 0;
                    if (ExtractStubHash(fn, scanLen, textLo, textHi, hash))
                        InsertFlatHandler(hash, reinterpret_cast<NativeHandler>(const_cast<uint8_t*>(fn)));
                }
            }

            for (const uint8_t* p = textLo; p + 16 <= textHi; p += 16)
            {
                if (p[0] == 0x83 && p[1] == 0x79 && p[2] == 0x10 && p[3] == 0x00)
                {
                    uint64_t hash = 0;
                    if (ExtractStubHash(p, 16, textLo, textHi, hash))
                        InsertFlatHandler(hash, reinterpret_cast<NativeHandler>(const_cast<uint8_t*>(p)));
                }
            }

            a->count = g_handlerCount;
        }

        size_t ResolveNativeHandlers(const platform::ImageInfo& img)
        {
            ResolveArgs args{ &img, 0 };
            platform::CallProtected(&ResolveNativeHandlersBody, &args);
            return args.count;
        }

        void FiberTrampoline(void* arg)
        {
            auto* s = static_cast<ScriptEntry*>(arg);
            if (s && s->entry)
                s->entry();

            if (s)
                s->terminated = true;

            for (;;)
            {
                if (tl_mainFiber)
                    platform::SwitchFiber(tl_mainFiber);
            }
        }

        void SwitchToFiberThunk(void* fiber)
        {
            platform::SwitchFiber(fiber);
        }

        void TickScript(ScriptEntry& s, uint64_t nowMs)
        {
            if (s.dead || s.terminated)
                return;
            if (s.wakeAtMs != 0 && nowMs < s.wakeAtMs && !g_draining.load(std::memory_order_acquire))
                return;

            if (!tl_mainFiber)
                tl_mainFiber = platform::ConvertCurrentThreadToFiber();
            if (!tl_mainFiber)
                return;

            if (!s.fiber)
            {
                s.fiber = platform::CreateFiberHandle(0, &FiberTrampoline, &s);
                if (!s.fiber)
                    return;
            }

            tl_currentScript = &s;
            if (!platform::CallProtected(&SwitchToFiberThunk, s.fiber))
            {
                platform::LogLine("shvi: plugin script faulted during tick and was paused");
                s.terminated = true;
            }
            tl_currentScript = nullptr;
        }

        void AdvanceFrameTag()
        {
            if (g_renderCam.vpReady && g_renderCam.vpIdxBase)
            {
                int32_t d10 = -1;
                if (platform::SafeRead(g_renderCam.vpIdxBase + 0x58u, &d10, sizeof(d10)) && (d10 == 0 || d10 == 1))
                {
                    if (g_lastD10 < 0)
                    {
                        g_lastD10 = d10;
                        g_subTickInFrame = 0;
                        g_frameTag.fetch_add(1, std::memory_order_release);
                    }
                    else if (d10 != g_lastD10)
                    {
                        if (g_subTickInFrame == 0)
                            g_frameTag.fetch_add(1, std::memory_order_release);
                        g_lastD10 = d10;
                        g_subTickInFrame = 0;
                    }
                    else
                    {
                        ++g_subTickInFrame;
                        if (g_subTickInFrame == 1)
                            g_frameTag.fetch_add(1, std::memory_order_release);
                    }
                    return;
                }
            }
            const uint64_t t = g_ticks.load(std::memory_order_relaxed);
            if ((t & 1ull) == 0ull)
                g_frameTag.fetch_add(1, std::memory_order_release);
        }

        void HookedUpdateAll(void* collection)
        {
            g_inFlight.fetch_add(1, std::memory_order_acquire);
            if (g_origUpdateAll)
                g_origUpdateAll(collection);

            if (g_initialized.load(std::memory_order_acquire) && !g_shuttingDown.load(std::memory_order_acquire))
            {
                AdvanceFrameTag();
                OnScriptTick();
            }

            g_inFlight.fetch_sub(1, std::memory_order_release);
        }

        bool MatchBytes(uintptr_t addr, const int16_t* pat, size_t len)
        {
            uint8_t buf[140] = {};
            if (!addr || len == 0 || len > sizeof(buf) || !platform::SafeRead(addr, buf, len))
                return false;
            for (size_t i = 0; i < len; ++i)
            {
                if (pat[i] >= 0 && buf[i] != static_cast<uint8_t>(pat[i]))
                    return false;
            }
            return true;
        }

        uintptr_t ReadRel32Target(uintptr_t insn, size_t dispOff, size_t insnLen)
        {
            int32_t rel = 0;
            if (!insn || !platform::SafeRead(insn + dispOff, &rel, sizeof(rel)))
                return 0;
            return insn + insnLen + static_cast<intptr_t>(rel);
        }

        bool InImageData(const platform::ImageInfo& img, uintptr_t a)
        {
            if (!img.base || !img.size) return false;
            const bool inImg  = (a >= img.base && a < img.base + img.size);
            const bool inText = (img.textBase && a >= img.textBase && a < img.textBase + img.textSize);
            return inImg && !inText;
        }

        bool InImageText(const platform::ImageInfo& img, uintptr_t a)
        {
            return img.textBase && a >= img.textBase && a < img.textBase + img.textSize;
        }

        uintptr_t DiscoverTypePoolsTable(const platform::ImageInfo& img)
        {
            if (!img.textBase || img.textSize < 32) return 0;
            const auto* p = reinterpret_cast<const uint8_t*>(img.textBase);
            const size_t n = img.textSize;

            for (size_t i = 0; i + 20 <= n; ++i)
            {
                if (p[i] == 0xB8 && p[i + 1] == 0x11 && p[i + 2] == 0x05 && p[i + 3] == 0x00 && p[i + 4] == 0x00 &&
                    p[i + 5] == 0x48 && p[i + 6] == 0x8D && p[i + 7] == 0x0D &&
                    p[i + 12] == 0xC4 && p[i + 13] == 0xE2 && p[i + 14] == 0x78 && p[i + 15] == 0xF7 && p[i + 16] == 0xC7 &&
                    p[i + 17] == 0x48 && p[i + 18] == 0x8B && p[i + 19] == 0x04)
                {
                    const uintptr_t tgt = ReadRel32Target(img.textBase + i + 5, 3, 7);
                    if (InImageData(img, tgt)) return tgt;
                }
            }

            for (size_t i = 0; i + 16 <= n; ++i)
            {
                if (p[i] == 0x0F && p[i + 1] == 0xB6 && p[i + 2] == 0x48 && p[i + 3] == 0x30 &&
                    p[i + 4] == 0x48 && p[i + 5] == 0x8D && p[i + 6] == 0x15 &&
                    p[i + 11] == 0x4C && p[i + 12] == 0x8B && p[i + 13] == 0x04 && p[i + 14] == 0xCA)
                {
                    const uintptr_t tgt = ReadRel32Target(img.textBase + i + 4, 3, 7);
                    if (InImageData(img, tgt)) return tgt;
                }
            }
            return 0;
        }

        void DiscoverWorldPools(const platform::ImageInfo& img)
        {
            g_worldPools = {};

            const uintptr_t typePools = DiscoverTypePoolsTable(img);
            if (!typePools) return;

            const NativeHandler fnPed  = FindFlatHandler(0x2DFE46C8D8A0DAA1ull);
            const NativeHandler fnSeat = FindFlatHandler(0x011502588BA7C4E6ull);
            if (!fnPed || !fnSeat)
                return;

            const uintptr_t hPed  = reinterpret_cast<uintptr_t>(fnPed);
            const uintptr_t hSeat = reinterpret_cast<uintptr_t>(fnSeat);

            static constexpr int16_t kPedPat[] = {
                0x56,0x57,0x53,0x48,0x83,0xEC,0x30,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,-1,
                0x48,0x8D,0x3D,-1,-1,-1,-1,0x48,0x89,0xF9,0xE8,-1,-1,-1,-1
            };
            static constexpr int16_t kSeatHPat[] = {
                0x56,0x57,0x53,0x48,0x83,0xEC,0x40,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,-1,
                0x48,0x8D,0x3D,-1,-1,-1,-1,0x48,0x89,0xF9,0xE8,-1,-1,-1,-1,
                0x48,0x8B,0x06,0x48,0x8D,0x5C,0x24,0x30,0x48,0x8D,0x54,0x24,0x20,0x48,0x89,0xD9,
                0xC5,0xF8,0x10,0x00,0x44,0x8B,0x40,0x10,0xC5,0xF8,0x29,0x02,0xE8,-1,-1,-1,-1,
                0xC5,0xF8,0x10,0x03,0x48,0x8B,0x46,0x08,0x48,0x89,0xF9,0xC5,0xF8,0x11,0x00,
                0x48,0x83,0xC4,0x40,0x5B,0x5F,0x5E,0xE9,-1,-1,-1,-1
            };
            static constexpr int16_t kSeatWPat[] = {
                0x56,0x57,0x48,0x83,0xEC,0x38,0x48,0x89,0xCE,0x48,0x8B,0x02,0x48,0x8B,0x4A,0x08,
                0x48,0x89,0x44,0x24,0x28,0x48,0x89,0x4C,0x24,0x30,0x48,0x85,0xC0,0x74,-1,
                0x48,0x8D,0x4C,0x24,0x28,0x44,0x89,0xC7,0xE8,-1,-1,-1,-1,0x48,0x85,0xC0,0xC5,0xF8,0x57,0xC0,
                0x0F,0x94,0xC1,0x83,0xFF,0xFF,0xC5,0xF8,0x11,0x06,0x0F,0x9C,0xC2,0x08,0xCA,0x75,-1,
                0x8B,0x88,0x9C,0x00,0x00,0x00,0xE8,-1,-1,-1,-1,0x48,0x85,0xC0,0x74,-1,
                0xFF,0xC7,0x48,0x83,0xC0,0x40,0x48,0x89,0xC1,0x89,0xFA,0xE8,-1,-1,-1,-1,
                0x48,0x85,0xC0,0x74,-1,0x48,0x89,0xC1,0x48,0x89,0xF2,0x41,0xB8,0x02,0x00,0x00,0x00,
                0x48,0x83,0xC4,0x38,0x5F,0x5E,0xE9,-1,-1,-1,-1
            };
            static constexpr int16_t kBuilderPat[] = {
                0x41,0x56,0x56,0x57,0x53,0x48,0x83,0xEC,0x38,0xC5,0xF8,0x57,0xC0,
                0x48,0x89,0xD6,0x48,0x89,0xCF,0xC5,0xF8,0x29,0x44,0x24,0x20,
                0x41,0x83,0xF8,0x02,0x74,-1,0x41,0x83,0xF8,0x01,0x75,-1
            };
            static constexpr int16_t kLockPat[]   = { 0x41,0x57,0x41,0x56,0x56,0x57,0x55,0x53,0x48,0x83,0xEC,0x28,0x8B,0x69,0x1C };
            static constexpr int16_t kUnlockPat[] = { 0x48,0x8B,0x01,0xFF,0x49,0x10,0x75,-1 };

            if (!MatchBytes(hPed, kPedPat, sizeof(kPedPat) / sizeof(kPedPat[0])) ||
                !MatchBytes(hSeat, kSeatHPat, sizeof(kSeatHPat) / sizeof(kSeatHPat[0])))
                return;

            const uintptr_t lockObj = ReadRel32Target(hPed + 16, 3, 7);
            const uintptr_t seatObj = ReadRel32Target(hSeat + 16, 3, 7);
            const uintptr_t lockFn  = ReadRel32Target(hSeat + 26, 1, 5);
            const uintptr_t pedLock = ReadRel32Target(hPed + 26, 1, 5);
            const uintptr_t unlockFn = ReadRel32Target(hSeat + 86, 1, 5);
            const uintptr_t seatW   = ReadRel32Target(hSeat + 59, 1, 5);

            if (!InImageData(img, lockObj) || seatObj != lockObj || lockFn != pedLock)
                return;
            if (!InImageText(img, lockFn) || !InImageText(img, unlockFn) || !InImageText(img, seatW))
                return;
            // Coroq puts its own lock in place of the title's: the same rules, another start.
            static constexpr int16_t kJumpPat[]     = { 0xE9 };
            static constexpr int16_t kJumpFarPat[]  = { 0xFF,0x25,0x00,0x00,0x00,0x00 };
            static constexpr int16_t kJumpRaxPat[]  = { 0x48,0xB8,-1,-1,-1,-1,-1,-1,-1,-1,0xFF,0xE0 };
            const bool lockKnown =
                MatchBytes(lockFn, kLockPat, sizeof(kLockPat) / sizeof(kLockPat[0])) ||
                MatchBytes(lockFn, kJumpPat, sizeof(kJumpPat) / sizeof(kJumpPat[0])) ||
                MatchBytes(lockFn, kJumpFarPat, sizeof(kJumpFarPat) / sizeof(kJumpFarPat[0])) ||
                MatchBytes(lockFn, kJumpRaxPat, sizeof(kJumpRaxPat) / sizeof(kJumpRaxPat[0]));
            if (!lockKnown ||
                !MatchBytes(unlockFn, kUnlockPat, sizeof(kUnlockPat) / sizeof(kUnlockPat[0])) ||
                !MatchBytes(seatW, kSeatWPat, sizeof(kSeatWPat) / sizeof(kSeatWPat[0])))
                return;

            const uintptr_t builderFn = ReadRel32Target(seatW + 123, 1, 5);
            if (!InImageText(img, builderFn) ||
                !MatchBytes(builderFn, kBuilderPat, sizeof(kBuilderPat) / sizeof(kBuilderPat[0])))
                return;

            g_worldPools.typePools = typePools;
            g_worldPools.lockObj   = lockObj;
            g_worldPools.lockFn    = reinterpret_cast<NativeLockFn>(lockFn);
            g_worldPools.unlockFn  = reinterpret_cast<NativeLockFn>(unlockFn);
            g_worldPools.guidFn    = reinterpret_cast<EntityGuidFn>(builderFn);
            g_worldPools.ready     = true;
        }

        void DiscoverControlLock(const platform::ImageInfo& img)
        {
            g_ctrlLock = {};
            if (!img.textBase || img.textSize < 64) return;
            static constexpr uint8_t kAnchor[12] = {
                0xBA, 0xF4, 0x01, 0x00, 0x00, 0x83, 0xCE, 0x46, 0x41, 0x89, 0xF0, 0xE8
            };
            const auto* p = reinterpret_cast<const uint8_t*>(img.textBase);
            const size_t n = img.textSize;
            for (size_t i = 16; i + 32 <= n; ++i)
            {
                if (p[i] != kAnchor[0] || std::memcmp(p + i, kAnchor, sizeof(kAnchor)) != 0)
                    continue;
                if (p[i - 13] != 0x8B || p[i - 12] != 0x35) continue;
                if (p[i - 7] != 0x48 || p[i - 6] != 0x8D || p[i - 5] != 0x0D) continue;
                if (p[i + 16] != 0x48 || p[i + 17] != 0x8D || p[i + 18] != 0x0D) continue;

                const uintptr_t anchor = img.textBase + i;
                const uintptr_t pFlags = ReadRel32Target(anchor - 13, 2, 6);
                const uintptr_t mainC  = ReadRel32Target(anchor - 7, 3, 7);
                const uintptr_t fn     = ReadRel32Target(anchor + 11, 1, 5);
                const uintptr_t emptyC = ReadRel32Target(anchor + 16, 3, 7);

                if (!InImageData(img, mainC) || !InImageText(img, fn)) continue;
                g_ctrlLock.mainCtrl         = mainC;
                g_ctrlLock.emptyCtrl        = InImageData(img, emptyC) ? emptyC : 0;
                g_ctrlLock.defaultFlagsAddr = InImageData(img, pFlags) ? pFlags : 0;
                g_ctrlLock.disableAllFn     = reinterpret_cast<DisableAllInputsFn>(fn);
                g_ctrlLock.ready            = true;
                return;
            }
        }

        struct CtrlLockCallArgs { uint32_t durationMs; };

        void DisableAllControlsThunk(void* arg)
        {
            const auto* a = static_cast<const CtrlLockCallArgs*>(arg);
            uint32_t flags = 0xFFFFFFFFu;
            if (g_ctrlLock.defaultFlagsAddr)
            {
                uint32_t raw = 0;
                if (platform::SafeRead(g_ctrlLock.defaultFlagsAddr, &raw, sizeof(raw)))
                    flags = raw | 0x46u;
            }
            const int32_t ms = static_cast<int32_t>(a->durationMs);
            g_ctrlLock.disableAllFn(g_ctrlLock.mainCtrl, ms, flags);
            if (g_ctrlLock.emptyCtrl)
                g_ctrlLock.disableAllFn(g_ctrlLock.emptyCtrl, ms, flags);
        }

        void ClearControlLocksThunk(void*)
        {
            if (g_ctrlLock.mainCtrl)
                *reinterpret_cast<uint32_t*>(g_ctrlLock.mainCtrl + 0x381Cu) = 0u;
            if (g_ctrlLock.emptyCtrl)
                *reinterpret_cast<uint32_t*>(g_ctrlLock.emptyCtrl + 0x381Cu) = 0u;
        }

        uintptr_t FindNthCallInText(const platform::ImageInfo& img, uintptr_t fn, size_t maxBytes, int nth)
        {
            if (!fn || !InImageText(img, fn) || nth <= 0) return 0;
            uint8_t buf[160] = {};
            const size_t len = (std::min)(maxBytes, sizeof(buf));
            if (!platform::SafeRead(fn, buf, len)) return 0;
            int seen = 0;
            for (size_t i = 0; i + 5 <= len; ++i)
            {
                if (buf[i] == 0xE8)
                {
                    const uintptr_t tgt = ReadRel32Target(fn + i, 1, 5);
                    if (InImageText(img, tgt))
                    {
                        if (++seen == nth)
                            return tgt;
                    }
                }
            }
            return 0;
        }

        void DiscoverEntityMaskLut(const platform::ImageInfo& img)
        {
            g_maskLut = {};
            if (!img.textBase || img.textSize < 64) return;
            static constexpr uint8_t kAnchor[32] = {
                0x4C, 0x8D, 0x44, 0x24, 0x60, 0xBF, 0x00, 0x00, 0x80, 0x3F,
                0xBA, 0x02, 0x00, 0x00, 0x00, 0x89, 0x7C, 0x24, 0x20, 0x48,
                0x89, 0xF1, 0xC5, 0xF8, 0x28, 0xDE, 0xC4, 0xC1, 0x78, 0x29, 0x00, 0xE8
            };
            static constexpr int16_t kFnPat[10] = {
                0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x83, 0xFA, 0x09, 0x77
            };
            const auto* p = reinterpret_cast<const uint8_t*>(img.textBase);
            const size_t n = img.textSize;
            for (size_t i = 8; i + 40 <= n; ++i)
            {
                if (p[i] != kAnchor[0] || std::memcmp(p + i, kAnchor, sizeof(kAnchor)) != 0)
                    continue;
                if (p[i - 7] != 0x48 || p[i - 6] != 0x8B || p[i - 5] != 0x35)
                    continue;
                const uintptr_t anchor  = img.textBase + i;
                const uintptr_t mgrAddr = ReadRel32Target(anchor - 7, 3, 7);
                const uintptr_t fnAddr  = ReadRel32Target(anchor + 31, 1, 5);
                if (!InImageData(img, mgrAddr) || !InImageText(img, fnAddr))
                    continue;
                if (!MatchBytes(fnAddr, kFnPat, sizeof(kFnPat) / sizeof(kFnPat[0])))
                    continue;
                g_maskLut.mgrPtrAddr = mgrAddr;
                g_maskLut.setColorFn = reinterpret_cast<SetEntityMaskLutFn>(fnAddr);
                g_maskLut.ready      = true;
                return;
            }
        }

        struct MaskLutCallArgs
        {
            uint32_t channel;
            alignas(16) float rgba[4];
            float    intensity;
            float    weight;
            bool     ok;
        };

        void SetEntityMaskLutThunk(void* arg)
        {
            auto* a = static_cast<MaskLutCallArgs*>(arg);
            a->ok = false;
            uintptr_t mgr = 0;
            std::memcpy(&mgr, reinterpret_cast<const void*>(g_maskLut.mgrPtrAddr), sizeof(mgr));
            if (mgr < 0x10000ull || mgr >= 0x7FFFFFFFFFFFull) return;
            g_maskLut.setColorFn(reinterpret_cast<void*>(mgr), a->channel, a->rgba, a->intensity, a->weight);
            a->ok = true;
        }

        void DiscoverRenderCamera(const platform::ImageInfo& img)
        {
            g_renderCam = {};
            if (!img.textBase || img.textSize < 64) return;

            if (const NativeHandler fnRot = FindFlatHandler(0x7A22D9359FD97A42ull))
            {
                const uintptr_t rotInner = FindNthCallInText(img, reinterpret_cast<uintptr_t>(fnRot), 80, 2);
                const uintptr_t matFn    = FindNthCallInText(img, rotInner, 48, 1);
                if (matFn)
                    g_renderCam.getCamMatFn = reinterpret_cast<GetFinalCamMatFn>(matFn);
            }
            if (const NativeHandler fnFov = FindFlatHandler(0xE1AF7095FB508868ull))
            {
                const uintptr_t fovInner = FindNthCallInText(img, reinterpret_cast<uintptr_t>(fnFov), 64, 2);
                if (fovInner)
                    g_renderCam.getCamFovFn = reinterpret_cast<GetFinalCamFovFn>(fovInner);
            }
            g_renderCam.frameReady = (g_renderCam.getCamMatFn != nullptr && g_renderCam.getCamFovFn != nullptr);

            if (const NativeHandler fnW2s = FindFlatHandler(0x3374F13934AF2850ull))
            {
                const uintptr_t w1 = FindNthCallInText(img, reinterpret_cast<uintptr_t>(fnW2s), 96, 2);
                uintptr_t w2 = 0;
                if (w1)
                {
                    uint8_t b1[40] = {};
                    if (platform::SafeRead(w1, b1, sizeof(b1)))
                    {
                        for (size_t i = 0; i + 5 <= sizeof(b1); ++i)
                        {
                            if (b1[i] == 0xE9 || b1[i] == 0xE8)
                            {
                                const uintptr_t t = ReadRel32Target(w1 + i, 1, 5);
                                if (InImageText(img, t)) { w2 = t; break; }
                            }
                        }
                    }
                }
                if (w2)
                {
                    uint8_t b2[220] = {};
                    if (platform::SafeRead(w2, b2, sizeof(b2)))
                    {
                        uintptr_t idxBase = 0, vpArr = 0;
                        uint32_t  stride  = 0x730u;
                        for (size_t i = 0; i + 14 <= sizeof(b2); ++i)
                        {
                            if (!idxBase && b2[i] == 0x48 && b2[i + 1] == 0x8D && b2[i + 2] == 0x05)
                            {
                                const uintptr_t t = ReadRel32Target(w2 + i, 3, 7);
                                if (InImageData(img, t)) idxBase = t;
                            }
                            if (!vpArr && b2[i] == 0x48 && b2[i + 1] == 0x8D && b2[i + 2] == 0x0D &&
                                b2[i + 7] == 0x48 && b2[i + 8] == 0x69 && b2[i + 9] == 0xC0)
                            {
                                const uintptr_t t = ReadRel32Target(w2 + i, 3, 7);
                                uint32_t s = 0;
                                std::memcpy(&s, b2 + i + 10, sizeof(s));
                                if (InImageData(img, t) && s >= 0x200u && s <= 0x2000u)
                                {
                                    vpArr  = t;
                                    stride = s;
                                }
                            }
                        }
                        if (idxBase && vpArr)
                        {
                            g_renderCam.vpIdxBase = idxBase;
                            g_renderCam.vpArray   = vpArr;
                            g_renderCam.vpStride  = stride;
                            g_renderCam.vpReady   = true;
                        }
                    }
                }
            }
        }

        struct RenderVpArgs
        {
            float* outMat;
            bool   ok;
        };

        void ReadRenderViewProjThunk(void* arg)
        {
            auto* a = static_cast<RenderVpArgs*>(arg);
            a->ok = false;
            int32_t rIdx = 0;
            std::memcpy(&rIdx, reinterpret_cast<const void*>(g_renderCam.vpIdxBase + 0x5Cu), sizeof(rIdx));
            if (rIdx < 0 || rIdx > 3)
            {
                std::memcpy(&rIdx, reinterpret_cast<const void*>(g_renderCam.vpIdxBase + 0x58u), sizeof(rIdx));
                if (rIdx < 0 || rIdx > 3) return;
            }
            const uintptr_t vp = g_renderCam.vpArray + static_cast<uintptr_t>(rIdx) * g_renderCam.vpStride;
            float v[16]{}, p[16]{};
            std::memcpy(v, reinterpret_cast<const void*>(vp + 0x40u), sizeof(v));
            std::memcpy(p, reinterpret_cast<const void*>(vp + 0x80u), sizeof(p));
            for (int row = 0; row < 4; ++row)
            {
                for (int col = 0; col < 4; ++col)
                {
                    const float val =
                        v[row * 4 + 0] * p[0 * 4 + col] +
                        v[row * 4 + 1] * p[1 * 4 + col] +
                        v[row * 4 + 2] * p[2 * 4 + col] +
                        v[row * 4 + 3] * p[3 * 4 + col];
                    if (!std::isfinite(val)) return;
                    a->outMat[row * 4 + col] = val;
                }
            }
            a->ok = true;
        }

        struct RenderCamFrameArgs
        {
            float* outMat;
            float* outFov;
            bool   ok;
        };

        void ReadRenderCamFrameThunk(void* arg)
        {
            auto* a = static_cast<RenderCamFrameArgs*>(arg);
            a->ok = false;
            alignas(16) float mat[16]{};
            g_renderCam.getCamMatFn(mat);
            const float fov = g_renderCam.getCamFovFn();
            if (!std::isfinite(fov) || fov < 2.0f || fov > 160.0f) return;
            for (int i = 0; i < 16; ++i)
                if (!std::isfinite(mat[i])) return;
            std::memcpy(a->outMat, mat, sizeof(mat));
            if (a->outFov) *a->outFov = fov;
            a->ok = true;
        }

        struct PoolEnumArgs
        {
            uint32_t  entityType;
            ShviGuid* outArr;
            int32_t   maxCount;
            int32_t   written;
        };

        struct CachedPoolMeta
        {
            uint64_t hdr     = 0;
            uint64_t elems   = 0;
            uint64_t slots   = 0;
            uint32_t stride  = 0;
            uint32_t cap     = 0;
            uint32_t tagMask = 0;
        };
        CachedPoolMeta g_poolCache[32]{};

        struct PoolLoopArgs
        {
            PoolEnumArgs*   out;
            const uint32_t* slotArr;
            uint64_t        elems;
            uint32_t        stride;
            uint32_t        cap;
            uint32_t        tagMask;
            uint32_t        maxLive;
        };

        void EnumPoolLoopBody(void* arg)
        {
            auto* b = static_cast<PoolLoopArgs*>(arg);
            uint32_t seenLive = 0u;
            for (uint32_t i = 0; i < b->cap && b->out->written < b->out->maxCount && seenLive < b->maxLive; ++i)
            {
                const uint32_t w = b->slotArr[i];
                if ((w & b->tagMask) != b->tagMask) continue;
                ++seenLive;

                const uintptr_t ent = static_cast<uintptr_t>(b->elems + static_cast<uint64_t>(i) * b->stride);
                alignas(16) ShviGuid guid{ 0, 0 };
                g_worldPools.guidFn(ent, &guid, 2);
                if (guid.lo || guid.hi)
                    b->out->outArr[b->out->written++] = guid;
            }
        }

        void EnumPoolLoopUnlock(void*)
        {
            g_worldPools.unlockFn(reinterpret_cast<void*>(g_worldPools.lockObj));
        }

        void EnumPoolProtected(void* arg)
        {
            auto* a = static_cast<PoolEnumArgs*>(arg);
            a->written = 0;

            const uint64_t hdr = *reinterpret_cast<const uint64_t*>(g_worldPools.typePools + 8ull * a->entityType);
            if (hdr < 0x10000ull || hdr >= 0x7FFFFFFFFFFFull || (hdr & 7ull)) return;

            const auto* hdrPtr = reinterpret_cast<const uint8_t*>(hdr);
            uint64_t elems = 0, slots = 0;
            uint32_t stride = 0, cap = 0, live = 0, tagMask = 0;
            std::memcpy(&elems,   hdrPtr + 0x00, sizeof(elems));
            std::memcpy(&stride,  hdrPtr + 0x08, sizeof(stride));
            std::memcpy(&cap,     hdrPtr + 0x0C, sizeof(cap));
            std::memcpy(&live,    hdrPtr + 0x10, sizeof(live));
            std::memcpy(&slots,   hdrPtr + 0x28, sizeof(slots));
            std::memcpy(&tagMask, hdrPtr + 0x30, sizeof(tagMask));

            if (elems < 0x10000ull || elems >= 0x7FFFFFFFFFFFull || (elems & 3ull)) return;
            if (slots < 0x10000ull || slots >= 0x7FFFFFFFFFFFull || (slots & 3ull)) return;
            if (stride < 0x80u || stride > 0x20000u || cap == 0 || cap > 0x40000u || live > cap || tagMask == 0)
                return;
            if (live == 0u) return;

            CachedPoolMeta& cm = g_poolCache[a->entityType & 31u];
            if (cm.hdr != hdr || cm.elems != elems || cm.slots != slots || cm.stride != stride || cm.cap != cap || cm.tagMask != tagMask)
            {
                uint32_t probe = 0;
                if (!platform::SafeRead(slots, &probe, sizeof(probe))) return;
                if (cap > 1u && !platform::SafeRead(slots + 4ull * (cap - 1u), &probe, sizeof(probe))) return;
                if (!platform::SafeRead(elems, &probe, sizeof(probe))) return;
                if (cap > 1u && !platform::SafeRead(elems + static_cast<uint64_t>(cap - 1u) * stride, &probe, sizeof(probe))) return;
                cm = { hdr, elems, slots, stride, cap, tagMask };
            }

            PoolLoopArgs loopArgs{};
            loopArgs.out     = a;
            loopArgs.slotArr = reinterpret_cast<const uint32_t*>(slots);
            loopArgs.elems   = elems;
            loopArgs.stride  = stride;
            loopArgs.cap     = cap;
            loopArgs.tagMask = tagMask;
            loopArgs.maxLive = (live > 0u && live <= cap) ? live : cap;

            g_worldPools.lockFn(reinterpret_cast<void*>(g_worldPools.lockObj));
            platform::CallProtectedWithFinally(&EnumPoolLoopBody, &EnumPoolLoopUnlock, &loopArgs);
        }

        bool HasRunningScripts()
        {
            std::lock_guard<std::mutex> lock(g_scriptMutex);
            for (const auto& s : g_scripts)
            {
                if (s && !s->dead && !s->terminated)
                    return true;
            }
            return false;
        }

        void DrainScriptsBeforeUnload()
        {
            g_draining.store(true, std::memory_order_release);
            if (g_embedded.load(std::memory_order_acquire) || !g_initialized.load(std::memory_order_acquire))
                return;
            const uint64_t deadline = platform::GetTimeMs() + 300;
            while (HasRunningScripts() && platform::GetTimeMs() < deadline)
                platform::SleepMs(1);
        }

        void ClearAndDrainCallbacks()
        {
            {
                std::lock_guard<std::mutex> cbLock(g_cbMutex);
                g_keyHandlers.clear();
                g_presentCallbacks.clear();
                g_keyHandlerCount.store(0, std::memory_order_release);
                g_presentCallbackCount.store(0, std::memory_order_release);
            }
            const uint64_t deadline = platform::GetTimeMs() + 300;
            while (g_inCb.load(std::memory_order_acquire) > 0 && platform::GetTimeMs() < deadline)
                platform::SleepMs(1);
        }
    }

    bool Initialize(const ShviEmbedConfig* embedCfg)
    {
        if (g_initialized.load(std::memory_order_acquire))
            return true;

        g_draining.store(false, std::memory_order_release);
        g_shuttingDown.store(false, std::memory_order_release);
        g_ticks.store(0, std::memory_order_relaxed);
        g_frameTag.store(0, std::memory_order_relaxed);
        g_nativeFaultLogCount.store(0, std::memory_order_relaxed);
        g_lastD10 = -1;
        g_subTickInFrame = 0;
        g_image = {};
        std::memset(g_poolCache, 0, sizeof(g_poolCache));

        if (embedCfg && embedCfg->imageBase != 0)
        {
            g_embedded.store(true, std::memory_order_release);
            g_image.base     = embedCfg->imageBase;
            g_image.size     = embedCfg->imageSize;
            g_image.textBase = embedCfg->textBase;
            g_image.textSize = embedCfg->textSize;
            if (embedCfg->hostName && embedCfg->hostName[0])
                std::snprintf(g_image.hostName, sizeof(g_image.hostName), "%s", embedCfg->hostName);

            FillPeBoundsIfMissing(g_image);

            if (!g_image.textBase || !g_image.pdataBase)
            {
                platform::ImageInfo probed{};
                if (platform::LocateGameImage(probed) && probed.base == g_image.base)
                {
                    if (!g_image.textBase)  { g_image.textBase  = probed.textBase;  g_image.textSize  = probed.textSize; }
                    if (!g_image.pdataBase) { g_image.pdataBase = probed.pdataBase; g_image.pdataSize = probed.pdataSize; }
                }
            }
        }
        else
        {
            g_embedded.store(false, std::memory_order_release);
            if (!platform::LocateGameImage(g_image))
            {
                platform::LogLine("shvi: game image not found");
                return false;
            }
        }

        const size_t n = ResolveNativeHandlers(g_image);
        DiscoverWorldPools(g_image);
        DiscoverControlLock(g_image);
        DiscoverEntityMaskLut(g_image);
        DiscoverRenderCamera(g_image);
        char msg[320];
        std::snprintf(msg, sizeof(msg), "shvi: ScriptHookVI (Made by Travers) | host=%s | resolved %zu native handlers | pools=%s | ctrlLock=%s | chams=%s | cam=%s",
            g_image.hostName, n,
            g_worldPools.ready ? "ready" : "off",
            g_ctrlLock.ready ? "ready" : "off",
            g_maskLut.ready ? "ready" : "off",
            (g_renderCam.vpReady || g_renderCam.frameReady) ? "ready" : "off");
        platform::LogLine(msg);

        if (n == 0)
            return false;

        if (!g_embedded.load(std::memory_order_acquire))
        {
            if (!platform::HookUpdateAll(g_image, &HookedUpdateAll, &g_origUpdateAll))
            {
                platform::LogLine("shvi: failed to hook scrThread::UpdateAll");
                return false;
            }
        }

        g_initialized.store(true, std::memory_order_release);
        platform::LoadPlugins(embedCfg ? embedCfg->pluginsDir : nullptr);
        return true;
    }

    void Shutdown()
    {
        if (g_shuttingDown.load(std::memory_order_acquire))
            return;

        DrainScriptsBeforeUnload();

        if (g_shuttingDown.exchange(true, std::memory_order_acq_rel))
            return;

        g_initialized.store(false, std::memory_order_release);

        if (!g_embedded.load(std::memory_order_acquire))
            platform::UnhookUpdateAll();

        const uint64_t deadline = platform::GetTimeMs() + 1500;
        while (g_inFlight.load(std::memory_order_acquire) > 0 && platform::GetTimeMs() < deadline)
            platform::SleepMs(1);

        if (!g_embedded.load(std::memory_order_acquire) && g_inFlight.load(std::memory_order_acquire) == 0)
            platform::ReleaseDetourMemory();

        platform::SuspendUiCallbacks();
        ClearAndDrainCallbacks();

        platform::UnloadPlugins();

        {
            std::lock_guard<std::mutex> tickLock(g_tickMutex);
            std::lock_guard<std::mutex> lock(g_scriptMutex);
            for (auto& s : g_scripts)
            {
                if (s && s->fiber)
                {
                    platform::DeleteFiberHandle(s->fiber);
                    s->fiber = nullptr;
                }
            }
            g_scripts.clear();
        }

        g_activeScratch.clear();
        ClearFlatHandlers();
        if (g_ctrlLock.ready)
            platform::CallProtected(&ClearControlLocksThunk, nullptr);
        g_worldPools    = {};
        g_ctrlLock      = {};
        g_maskLut       = {};
        g_renderCam     = {};
        g_origUpdateAll = nullptr;
    }

    void ReloadPluginsNow()
    {
        if (!g_initialized.load(std::memory_order_acquire) || g_shuttingDown.load(std::memory_order_acquire))
            return;

        DrainScriptsBeforeUnload();
        g_initialized.store(false, std::memory_order_release);

        const uint64_t deadline = platform::GetTimeMs() + 500;
        while (g_inFlight.load(std::memory_order_acquire) > 0 && platform::GetTimeMs() < deadline)
            platform::SleepMs(1);

        platform::SuspendUiCallbacks();
        ClearAndDrainCallbacks();

        platform::UnloadPlugins();

        {
            std::lock_guard<std::mutex> tickLock(g_tickMutex);
            std::lock_guard<std::mutex> lock(g_scriptMutex);
            for (auto& s : g_scripts)
            {
                if (s && s->fiber)
                {
                    platform::DeleteFiberHandle(s->fiber);
                    s->fiber = nullptr;
                }
            }
            g_scripts.clear();
        }

        g_draining.store(false, std::memory_order_release);
        platform::ResumeUiCallbacks();
        g_initialized.store(true, std::memory_order_release);
        platform::LoadPlugins(nullptr);
    }

    void OnScriptTick()
    {
        if (g_shuttingDown.load(std::memory_order_acquire))
            return;

        g_ticks.fetch_add(1, std::memory_order_relaxed);

        std::lock_guard<std::mutex> tickLock(g_tickMutex);
        const uint64_t nowMs = platform::GetTimeMs();

        g_activeScratch.clear();
        bool hasDead = false;
        {
            std::lock_guard<std::mutex> lock(g_scriptMutex);
            for (auto& s : g_scripts)
            {
                if (!s) continue;
                if (s->dead) { hasDead = true; continue; }
                if (!s->terminated)
                    g_activeScratch.push_back(s.get());
            }
        }

        for (ScriptEntry* s : g_activeScratch)
        {
            if (g_shuttingDown.load(std::memory_order_acquire))
                break;
            TickScript(*s, nowMs);
        }

        if (hasDead)
        {
            std::lock_guard<std::mutex> lock(g_scriptMutex);
            g_scripts.erase(
                std::remove_if(g_scripts.begin(), g_scripts.end(), [](const std::unique_ptr<ScriptEntry>& s) {
                    if (!s || !s->dead) return false;
                    if (s->fiber)
                    {
                        platform::DeleteFiberHandle(s->fiber);
                        s->fiber = nullptr;
                    }
                    return true;
                }),
                g_scripts.end());
        }
    }

    void OnPresent(void* ctx)
    {
        if (!g_initialized.load(std::memory_order_acquire) || g_shuttingDown.load(std::memory_order_acquire))
            return;
        if (g_presentCallbackCount.load(std::memory_order_acquire) == 0)
            return;

        g_inCb.fetch_add(1, std::memory_order_acquire);
        ShviPresentCallback stackCbs[16]{};
        size_t count = 0;
        std::vector<ShviPresentCallback> heapCbs;
        {
            std::lock_guard<std::mutex> lock(g_cbMutex);
            count = g_presentCallbacks.size();
            if (count <= 16)
            {
                for (size_t i = 0; i < count; ++i) stackCbs[i] = g_presentCallbacks[i];
            }
            else
            {
                heapCbs = g_presentCallbacks;
            }
        }
        const ShviPresentCallback* ptr = (count <= 16) ? stackCbs : heapCbs.data();
        for (size_t i = 0; i < count; ++i)
        {
            if (ptr[i]) ptr[i](ctx);
        }
        g_inCb.fetch_sub(1, std::memory_order_release);
    }

    void OnKeyboardEvent(
        shvi_dword_t key, shvi_word_t repeats, shvi_byte_t scanCode,
        shvi_bool_t isExtended, shvi_bool_t isWithAlt, shvi_bool_t wasDownBefore, shvi_bool_t isUpNow)
    {
        if (!g_initialized.load(std::memory_order_acquire) || g_shuttingDown.load(std::memory_order_acquire))
            return;
        if (g_keyHandlerCount.load(std::memory_order_acquire) == 0)
            return;

        g_inCb.fetch_add(1, std::memory_order_acquire);
        ShviKeyboardHandler stackH[16]{};
        size_t count = 0;
        std::vector<ShviKeyboardHandler> heapH;
        {
            std::lock_guard<std::mutex> lock(g_cbMutex);
            count = g_keyHandlers.size();
            if (count <= 16)
            {
                for (size_t i = 0; i < count; ++i) stackH[i] = g_keyHandlers[i];
            }
            else
            {
                heapH = g_keyHandlers;
            }
        }
        const ShviKeyboardHandler* ptr = (count <= 16) ? stackH : heapH.data();
        for (size_t i = 0; i < count; ++i)
        {
            if (ptr[i]) ptr[i](key, repeats, scanCode, isExtended, isWithAlt, wasDownBefore, isUpNow);
        }
        g_inCb.fetch_sub(1, std::memory_order_release);
    }

    bool     IsReady()          { return g_initialized.load(std::memory_order_acquire) && g_handlerCount > 0; }
    bool     IsShuttingDown()   { return g_draining.load(std::memory_order_acquire) || g_shuttingDown.load(std::memory_order_acquire); }
    uint32_t NativeCount()      { return static_cast<uint32_t>(g_handlerCount); }
    uint64_t TickCount()        { return g_ticks.load(std::memory_order_relaxed); }
    uint32_t FrameTag()         { return g_frameTag.load(std::memory_order_acquire); }
    bool     IsWorldPoolReady() { return g_worldPools.ready; }

    int32_t GetPoolLiveCount(uint32_t entityType)
    {
        if (!g_initialized.load(std::memory_order_acquire) || !g_worldPools.ready || entityType >= 32u)
            return 0;
        uint64_t hdr = 0;
        if (!platform::SafeRead(g_worldPools.typePools + 8ull * entityType, &hdr, sizeof(hdr)))
            return 0;
        if (hdr < 0x10000ull || hdr >= 0x7FFFFFFFFFFFull || (hdr & 7ull))
            return 0;
        uint32_t cap = 0, live = 0;
        if (!platform::SafeRead(static_cast<uintptr_t>(hdr) + 0x0Cu, &cap, sizeof(cap))) return 0;
        if (!platform::SafeRead(static_cast<uintptr_t>(hdr) + 0x10u, &live, sizeof(live))) return 0;
        if (cap == 0u || cap > 0x40000u || live > cap) return 0;
        return static_cast<int32_t>(live);
    }

    bool SetEntityMaskLayerColor(int32_t layer, float r, float g, float b, float a, float intensity, float weight)
    {
        if (!g_initialized.load(std::memory_order_acquire) || !g_maskLut.ready || layer < 0 || layer > 5)
            return false;
        MaskLutCallArgs args{};
        args.channel   = static_cast<uint32_t>(2 + layer);
        args.rgba[0]   = r;
        args.rgba[1]   = g;
        args.rgba[2]   = b;
        args.rgba[3]   = a;
        args.intensity = intensity;
        args.weight    = weight;
        args.ok        = false;
        return platform::CallProtected(&SetEntityMaskLutThunk, &args) && args.ok;
    }

    void DisableAllControls(uint32_t durationMs)
    {
        if (!g_initialized.load(std::memory_order_acquire) || !g_ctrlLock.ready || !g_ctrlLock.disableAllFn)
            return;
        CtrlLockCallArgs args{ durationMs };
        platform::CallProtected(&DisableAllControlsThunk, &args);
    }

    void ClearAllControlLocks()
    {
        if (!g_ctrlLock.ready)
            return;
        platform::CallProtected(&ClearControlLocksThunk, nullptr);
    }

    bool GetRenderViewProj(float outMat4x4[16])
    {
        if (!outMat4x4 || !g_initialized.load(std::memory_order_acquire) || !g_renderCam.vpReady)
            return false;
        RenderVpArgs args{ outMat4x4, false };
        return platform::CallProtected(&ReadRenderViewProjThunk, &args) && args.ok;
    }

    bool GetRenderCamFrame(float outMat4x4[16], float* outFovDeg)
    {
        if (!outMat4x4 || !g_initialized.load(std::memory_order_acquire) || !g_renderCam.frameReady)
            return false;
        RenderCamFrameArgs args{ outMat4x4, outFovDeg, false };
        return platform::CallProtected(&ReadRenderCamFrameThunk, &args) && args.ok;
    }

    int32_t EnumWorldEntities(uint32_t entityType, ShviGuid* outArr, int32_t maxCount)
    {
        if (!g_initialized.load(std::memory_order_acquire) || !g_worldPools.ready || !outArr || maxCount <= 0 || entityType >= 32)
            return 0;
        PoolEnumArgs args{ entityType, outArr, maxCount, 0 };
        if (!platform::CallProtected(&EnumPoolProtected, &args))
            return 0;
        return args.written;
    }

    void RegisterScript(shvi_module_t module, ShviScriptMainFn fn)
    {
        if (!fn) return;
        std::lock_guard<std::mutex> lock(g_scriptMutex);
        auto entry = std::make_unique<ScriptEntry>();
        entry->module = module;
        entry->entry  = fn;
        g_scripts.push_back(std::move(entry));
    }

    void UnregisterScript(shvi_module_t module)
    {
        std::lock_guard<std::mutex> lock(g_scriptMutex);
        for (auto& s : g_scripts)
        {
            if (s && s->module == module)
                s->dead = true;
        }
    }

    void WaitCurrentScript(shvi_dword_t timeMs)
    {
        if (!tl_currentScript || !tl_mainFiber)
            return;

        if (timeMs == 0xFFFFFFFFu)
            tl_currentScript->terminated = true;
        else if (timeMs == 0u)
            tl_currentScript->wakeAtMs = 0;
        else
            tl_currentScript->wakeAtMs = platform::GetTimeMs() + static_cast<uint64_t>(timeMs);

        platform::SwitchFiber(tl_mainFiber);
    }

    void NativeInitCall(uint64_t hash) noexcept
    {
        tl_nativeCtx.reset(hash);
    }

    void NativePush64Call(uint64_t val) noexcept
    {
        tl_nativeCtx.push64(val);
    }

    struct NativeCallThunkArgs
    {
        NativeHandler  fn;
        NativeCallCtx* ctx;
    };

    static void NativeCallThunk(void* p)
    {
        auto* a = static_cast<NativeCallThunkArgs*>(p);
        a->fn(a->ctx);
    }

    struct LockRecoverArgs
    {
        uint32_t depthBefore;
        uint32_t recovered;
    };

    static void RecoverNativeLockThunk(void* p)
    {
        auto* r = static_cast<LockRecoverArgs*>(p);
        r->recovered = 0;
        for (int guard = 0; guard < 64; ++guard)
        {
            const uint32_t cur = *reinterpret_cast<const volatile uint32_t*>(g_worldPools.lockObj + 0x10u);
            if (cur <= r->depthBefore)
                break;
            g_worldPools.unlockFn(reinterpret_cast<void*>(g_worldPools.lockObj));
            ++r->recovered;
        }
    }

    uint64_t* NativeInvokeCall() noexcept
    {
        if (g_initialized.load(std::memory_order_acquire))
        {
            if (const NativeHandler fn = FindFlatHandler(tl_nativeCtx.pendingHash))
            {
                const bool trackLock = g_worldPools.ready && g_worldPools.lockObj && g_worldPools.unlockFn;
                uint32_t depthBefore = 0;
                if (trackLock)
                    platform::SafeRead(g_worldPools.lockObj + 0x10u, &depthBefore, sizeof(depthBefore));

                NativeCallThunkArgs a{ fn, &tl_nativeCtx };
                if (!platform::CallProtected(&NativeCallThunk, &a))
                {
                    LockRecoverArgs rec{ depthBefore, 0 };
                    if (trackLock)
                        platform::CallProtected(&RecoverNativeLockThunk, &rec);
                    if (g_nativeFaultLogCount.fetch_add(1, std::memory_order_relaxed) < 32u)
                    {
                        char msg[160];
                        std::snprintf(msg, sizeof(msg), "shvi: native 0x%016llX faulted (unlocks recovered=%u)",
                            static_cast<unsigned long long>(tl_nativeCtx.pendingHash), rec.recovered);
                        platform::LogLine(msg);
                    }
                }
            }
        }
        return tl_nativeCtx.retStack;
    }

    bool IsNativeAvailableCall(uint64_t hash) noexcept
    {
        if (!g_initialized.load(std::memory_order_acquire)) return false;
        return FindFlatHandler(hash) != nullptr;
    }

    void AddKeyHandler(ShviKeyboardHandler h)
    {
        if (!h) return;
        std::lock_guard<std::mutex> lock(g_cbMutex);
        if (std::find(g_keyHandlers.begin(), g_keyHandlers.end(), h) == g_keyHandlers.end())
        {
            g_keyHandlers.push_back(h);
            g_keyHandlerCount.store(static_cast<uint32_t>(g_keyHandlers.size()), std::memory_order_release);
        }
    }

    void RemoveKeyHandler(ShviKeyboardHandler h)
    {
        std::lock_guard<std::mutex> lock(g_cbMutex);
        g_keyHandlers.erase(std::remove(g_keyHandlers.begin(), g_keyHandlers.end(), h), g_keyHandlers.end());
        g_keyHandlerCount.store(static_cast<uint32_t>(g_keyHandlers.size()), std::memory_order_release);
    }

    void AddPresentCallback(ShviPresentCallback cb)
    {
        if (!cb) return;
        std::lock_guard<std::mutex> lock(g_cbMutex);
        if (std::find(g_presentCallbacks.begin(), g_presentCallbacks.end(), cb) == g_presentCallbacks.end())
        {
            g_presentCallbacks.push_back(cb);
            g_presentCallbackCount.store(static_cast<uint32_t>(g_presentCallbacks.size()), std::memory_order_release);
        }
    }

    void RemovePresentCallback(ShviPresentCallback cb)
    {
        std::lock_guard<std::mutex> lock(g_cbMutex);
        g_presentCallbacks.erase(std::remove(g_presentCallbacks.begin(), g_presentCallbacks.end(), cb), g_presentCallbacks.end());
        g_presentCallbackCount.store(static_cast<uint32_t>(g_presentCallbacks.size()), std::memory_order_release);
    }
}

extern "C"
{
    SHVI_API void scriptRegister(shvi_module_t module, ShviScriptMainFn scriptMain)
    {
        shvi::core::RegisterScript(module, scriptMain);
    }

    SHVI_API void scriptRegisterAdditionalThread(shvi_module_t module, ShviScriptMainFn scriptMain)
    {
        shvi::core::RegisterScript(module, scriptMain);
    }

    SHVI_API void scriptUnregister(shvi_module_t module)
    {
        shvi::core::UnregisterScript(module);
    }

    SHVI_API void scriptWait(shvi_dword_t timeMs)
    {
        shvi::core::WaitCurrentScript(timeMs);
    }

    SHVI_API void nativeInit(uint64_t hash)
    {
        shvi::core::NativeInitCall(hash);
    }

    SHVI_API void nativePush64(uint64_t val)
    {
        shvi::core::NativePush64Call(val);
    }

    SHVI_API uint64_t* nativeCall(void)
    {
        return shvi::core::NativeInvokeCall();
    }

    SHVI_API void keyboardHandlerRegister(ShviKeyboardHandler handler)
    {
        shvi::core::AddKeyHandler(handler);
    }

    SHVI_API void keyboardHandlerUnregister(ShviKeyboardHandler handler)
    {
        shvi::core::RemoveKeyHandler(handler);
    }

    SHVI_API void presentCallbackRegister(ShviPresentCallback cb)
    {
        shvi::core::AddPresentCallback(cb);
    }

    SHVI_API void presentCallbackUnregister(ShviPresentCallback cb)
    {
        shvi::core::RemovePresentCallback(cb);
    }

    SHVI_API const struct NodHostBridge* shviGetHostBridge(void)
    {
        return shvi::platform::GetHostBridge();
    }

    SHVI_API int32_t worldGetAllVehicles(ShviGuid* arr, int32_t arrSize)
    {
        return shvi::core::EnumWorldEntities(2u, arr, arrSize);
    }

    SHVI_API int32_t worldGetAllPeds(ShviGuid* arr, int32_t arrSize)
    {
        return shvi::core::EnumWorldEntities(3u, arr, arrSize);
    }

    SHVI_API int32_t worldGetAllObjects(ShviGuid* arr, int32_t arrSize)
    {
        return shvi::core::EnumWorldEntities(4u, arr, arrSize);
    }

    SHVI_API int32_t shviGetPoolLiveCount(uint32_t entityType)
    {
        return shvi::core::GetPoolLiveCount(entityType);
    }

    SHVI_API shvi_bool_t shviIsWorldPoolReady(void)
    {
        return shvi::core::IsWorldPoolReady() ? 1 : 0;
    }

    SHVI_API uint32_t shviGetApiVersion(void) { return SHVI_API_VERSION; }
    SHVI_API uint32_t shviGetNativeCount(void) { return shvi::core::NativeCount(); }
    SHVI_API shvi_bool_t shviIsNativeAvailable(uint64_t hash) { return shvi::core::IsNativeAvailableCall(hash) ? 1 : 0; }
    SHVI_API uint64_t shviGetTickCount(void)   { return shvi::core::TickCount(); }
    SHVI_API uint32_t shviGetFrameTag(void)    { return shvi::core::FrameTag(); }
    SHVI_API shvi_bool_t shviIsReady(void)     { return shvi::core::IsReady() ? 1 : 0; }
    SHVI_API shvi_bool_t shviIsShuttingDown(void) { return shvi::core::IsShuttingDown() ? 1 : 0; }

    SHVI_API void shviReloadPlugins(void)
    {
        shvi::platform::RequestReloadPlugins();
    }

    SHVI_API void shviRequestUnload(void)
    {
        shvi::platform::RequestUnload();
    }

    SHVI_API void shviDisableAllControls(uint32_t durationMs)
    {
        shvi::core::DisableAllControls(durationMs);
    }

    SHVI_API void shviClearAllControlLocks(void)
    {
        shvi::core::ClearAllControlLocks();
    }

    SHVI_API shvi_bool_t shviGetRenderViewProj(float outMat4x4[16])
    {
        return shvi::core::GetRenderViewProj(outMat4x4) ? 1 : 0;
    }

    SHVI_API shvi_bool_t shviGetRenderCamFrame(float outMat4x4[16], float* outFovDeg)
    {
        return shvi::core::GetRenderCamFrame(outMat4x4, outFovDeg) ? 1 : 0;
    }

    SHVI_API shvi_bool_t shviSetEntityMaskLayerColor(int32_t layer, float r, float g, float b, float a, float intensity, float weight)
    {
        return shvi::core::SetEntityMaskLayerColor(layer, r, g, b, a, intensity, weight) ? 1 : 0;
    }

    SHVI_API void shviLog(const char* text)
    {
        if (text) shvi::platform::LogLine(text);
    }

    SHVI_API shvi_bool_t shviEmbedInit(const ShviEmbedConfig* cfg)
    {
        return shvi::core::Initialize(cfg) ? 1 : 0;
    }

    SHVI_API void shviEmbedTick(void)
    {
        shvi::core::OnScriptTick();
    }

    SHVI_API void shviEmbedPresent(void* ctx)
    {
        shvi::core::OnPresent(ctx);
    }

    SHVI_API void shviEmbedShutdown(void)
    {
        shvi::core::Shutdown();
    }
}
