#pragma once

#include "../../sdk/nod_renderer.h"

namespace nod::menu
{
    void Initialize(const NodHostBridge* bridge);
    void Shutdown();

    void ScriptMain();

    void OnRenderUi(const NodDrawApi* draw, const NodInput* input, void* user);
}
