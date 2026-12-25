#pragma once

#include "../../sdk/scripthook_vi.h"
#include "shvi_platform.h"

namespace shvi::core
{
    bool     Initialize(const ShviEmbedConfig* embedCfg = nullptr);
    void     Shutdown();
    void     ReloadPluginsNow();

    void OnScriptTick();
    void OnPresent(void* ctx);
    void OnKeyboardEvent(
        shvi_dword_t key,
        shvi_word_t  repeats,
        shvi_byte_t  scanCode,
        shvi_bool_t  isExtended,
        shvi_bool_t  isWithAlt,
        shvi_bool_t  wasDownBefore,
        shvi_bool_t  isUpNow);

    bool     IsReady();
    uint32_t NativeCount();
    uint64_t TickCount();
    uint32_t FrameTag();
    bool     IsWorldPoolReady();
    int32_t  EnumWorldEntities(uint32_t entityType, ShviGuid* outArr, int32_t maxCount);
    int32_t  GetPoolLiveCount(uint32_t entityType);
    bool     SetEntityMaskLayerColor(int32_t layer, float r, float g, float b, float a, float intensity, float weight);
}
