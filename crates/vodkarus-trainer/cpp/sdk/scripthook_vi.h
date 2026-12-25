#pragma once

#include <stdint.h>
#include <stddef.h>

#if defined(_WIN32)
    #if defined(SHVI_BUILD_DLL)
        #define SHVI_API __declspec(dllexport)
    #elif defined(SHVI_STATIC)
        #define SHVI_API
    #else
        #define SHVI_API __declspec(dllimport)
    #endif
    typedef void* shvi_module_t;
    typedef uint32_t shvi_dword_t;
    typedef uint16_t shvi_word_t;
    typedef uint8_t  shvi_byte_t;
    typedef int32_t  shvi_bool_t;
#else
    #if defined(SHVI_BUILD_DLL)
        #define SHVI_API __attribute__((visibility("default")))
    #else
        #define SHVI_API
    #endif
    typedef void*    shvi_module_t;
    typedef uint32_t shvi_dword_t;
    typedef uint16_t shvi_word_t;
    typedef uint8_t  shvi_byte_t;
    typedef int32_t  shvi_bool_t;
#endif

#define SHVI_API_VERSION 0x00010000u

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ShviGuid {
    uint64_t lo;
    uint64_t hi;
} ShviGuid;

typedef struct ShviVec3 {
    float x;
    float y;
    float z;
    float pad;
} ShviVec3;

typedef void (*ShviScriptMainFn)(void);
typedef void (*ShviPresentCallback)(void* swapChainOrContext);
typedef void (*ShviKeyboardHandler)(
    shvi_dword_t key,
    shvi_word_t  repeats,
    shvi_byte_t  scanCode,
    shvi_bool_t  isExtended,
    shvi_bool_t  isWithAlt,
    shvi_bool_t  wasDownBefore,
    shvi_bool_t  isUpNow);

SHVI_API void      scriptRegister(shvi_module_t module, ShviScriptMainFn scriptMain);
SHVI_API void      scriptRegisterAdditionalThread(shvi_module_t module, ShviScriptMainFn scriptMain);
SHVI_API void      scriptUnregister(shvi_module_t module);
SHVI_API void      scriptWait(shvi_dword_t timeMs);

SHVI_API void      nativeInit(uint64_t hash);
SHVI_API void      nativePush64(uint64_t val);
SHVI_API uint64_t* nativeCall(void);

SHVI_API void      keyboardHandlerRegister(ShviKeyboardHandler handler);
SHVI_API void      keyboardHandlerUnregister(ShviKeyboardHandler handler);

SHVI_API void      presentCallbackRegister(ShviPresentCallback cb);
SHVI_API void      presentCallbackUnregister(ShviPresentCallback cb);

struct NodHostBridge;
SHVI_API const struct NodHostBridge* shviGetHostBridge(void);

SHVI_API int32_t     worldGetAllVehicles(ShviGuid* arr, int32_t arrSize);
SHVI_API int32_t     worldGetAllPeds(ShviGuid* arr, int32_t arrSize);
SHVI_API int32_t     worldGetAllObjects(ShviGuid* arr, int32_t arrSize);
SHVI_API int32_t     shviGetPoolLiveCount(uint32_t entityType);
SHVI_API shvi_bool_t shviIsWorldPoolReady(void);

SHVI_API uint32_t    shviGetApiVersion(void);
SHVI_API uint32_t    shviGetNativeCount(void);
SHVI_API shvi_bool_t shviIsNativeAvailable(uint64_t hash);
SHVI_API uint64_t    shviGetTickCount(void);
SHVI_API uint32_t    shviGetFrameTag(void);
SHVI_API shvi_bool_t shviIsReady(void);
SHVI_API shvi_bool_t shviIsShuttingDown(void);
SHVI_API void      shviReloadPlugins(void);
SHVI_API void      shviRequestUnload(void);
SHVI_API void      shviDisableAllControls(uint32_t durationMs);
SHVI_API void      shviClearAllControlLocks(void);
SHVI_API shvi_bool_t shviGetRenderViewProj(float outMat4x4[16]);
SHVI_API shvi_bool_t shviGetRenderCamFrame(float outMat4x4[16], float* outFovDeg);
SHVI_API shvi_bool_t shviSetEntityMaskLayerColor(int32_t layer, float r, float g, float b, float a, float intensity, float weight);
SHVI_API void      shviLog(const char* text);

typedef struct ShviEmbedConfig {
    uintptr_t   imageBase;
    size_t      imageSize;
    uintptr_t   textBase;
    size_t      textSize;
    const char* pluginsDir;
    const char* hostName;
} ShviEmbedConfig;

SHVI_API shvi_bool_t shviEmbedInit(const ShviEmbedConfig* cfg);
SHVI_API void        shviEmbedTick(void);
SHVI_API void        shviEmbedPresent(void* ctx);
SHVI_API void        shviEmbedShutdown(void);

#ifdef __cplusplus
}

static inline void WAIT(shvi_dword_t ms) { scriptWait(ms); }
static inline void TERMINATE() { scriptWait(0xFFFFFFFFu); }

#endif
