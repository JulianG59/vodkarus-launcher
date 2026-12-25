#pragma once

#include "../../sdk/nod_renderer.h"

#include <cstdint>

// Immediate-mode menu in the Icarus look (the Rob Run / Apex renderer of the
// Icarus Enma scripts): dark rounded window, icon sidebar with accent tabs,
// titled cards in two columns, animated switches, thin accent sliders,
// dropdowns and hover tooltips. Same calls as the original Nod UI, so the
// trainer code is unchanged.
namespace nod::ui
{
    // One cool grey ramp, surfaces lighter as they sit higher, text in three levels.
    struct IcarusPalette
    {
        NodColor base   = { 12 / 255.0f, 13 / 255.0f, 15 / 255.0f, 1.0f };
        NodColor side   = { 15 / 255.0f, 16 / 255.0f, 19 / 255.0f, 1.0f };
        NodColor card   = { 19 / 255.0f, 20 / 255.0f, 24 / 255.0f, 1.0f };
        NodColor ctrl   = { 25 / 255.0f, 27 / 255.0f, 31 / 255.0f, 1.0f };
        NodColor hover  = { 32 / 255.0f, 34 / 255.0f, 39 / 255.0f, 1.0f };
        NodColor line   = { 34 / 255.0f, 36 / 255.0f, 42 / 255.0f, 1.0f };
        NodColor line2  = { 50 / 255.0f, 53 / 255.0f, 60 / 255.0f, 1.0f };
        NodColor lo     = { 100 / 255.0f, 104 / 255.0f, 114 / 255.0f, 1.0f };
        NodColor mid    = { 160 / 255.0f, 164 / 255.0f, 172 / 255.0f, 1.0f };
        NodColor hi     = { 230 / 255.0f, 231 / 255.0f, 235 / 255.0f, 1.0f };
        NodColor accent = { 130 / 255.0f, 100 / 255.0f, 255 / 255.0f, 1.0f };
        NodColor knob   = { 240 / 255.0f, 241 / 255.0f, 244 / 255.0f, 1.0f };
        NodColor shadow = { 0.0f, 0.0f, 0.0f, 0.45f };

        float rWin  = 6.0f;
        float rCard = 5.0f;
        float rCtl  = 3.0f;
    };

    struct Context
    {
        static constexpr int kMaxTabs  = 16;
        static constexpr int kMaxRows  = 768;
        static constexpr int kMaxCards = 64;

        bool  open        = false;
        int   activeTab   = 0;
        int   tabCount    = 0;
        int   focusRow    = 0;
        int   rowCounter  = 0;
        int   prevRowCount = 0;
        int   cardStart[kMaxCards]     = {};
        int   prevCardStart[kMaxCards] = {};
        int   prevCardCount = 0;
        bool  jumpFocus    = false;
        float scrollY     = 0.0f;
        float scrollTo    = 0.0f;
        float contentH    = 0.0f;
        int   tabFocusRow[kMaxTabs]     = {};
        int   tabPrevRowCount[kMaxTabs] = {};
        float tabScrollY[kMaxTabs]      = {};
        float tabContentH[kMaxTabs]     = {};
        float userScale   = 1.0f;
        char  statusToast[128] = "";
        float toastTimer  = 0.0f;
        const char* activeHint = nullptr;
        const char* hoverHint  = nullptr;

        const NodDrawApi* draw  = nullptr;
        const NodInput*   input = nullptr;
        IcarusPalette     pal{};

        float scale    = 1.0f;
        float posNormX = 0.5f, posNormY = 0.5f;
        bool  dragging = false;
        float dragOffX = 0.0f, dragOffY = 0.0f;
        float winX     = 0.0f, winY = 0.0f, winW = 0.0f, winH = 0.0f;
        float railW    = 0.0f;
        float bodyX    = 0.0f, bodyY = 0.0f, bodyW = 0.0f, bodyH = 0.0f;
        float cursorY  = 0.0f;
        bool  inCard   = false;
        float cardTopY = 0.0f;
        int   activeSliderRow = -1;

        // Icarus layout state.
        float alpha     = 0.0f;
        float colX[2]   = {};
        float colY[2]   = {};
        float colW      = 0.0f;
        int   cardCol   = 0;
        int   cardIndex = 0;
        float cardH[kMaxTabs][kMaxCards] = {};
        float rowAnim[kMaxRows]  = {};
        float rowHover[kMaxRows] = {};
        float tabHover[kMaxTabs] = {};
        bool  keyboardNav = false;
        bool  clickTaken  = false;
        bool  pointerBlocked = false;
        float hintTimer   = 0.0f;
        const char* lastHoverHint = nullptr;
        float lastMouseX = 0.0f, lastMouseY = 0.0f;

        // Dropdown popup of a Choice row.
        int   popupRow   = -1;
        int   popupPick  = -1;
        bool  popJustOpened = false;
        float popX = 0.0f, popY = 0.0f, popW = 0.0f, popH = 0.0f;
        const char* const* popItems = nullptr;
        int   popCount   = 0;
        int   popIndex   = 0;
        bool  popSeen    = false;

        const char* brand    = "ICARUS";
        const char* subtitle = "GTA VI";
        const char* badge    = nullptr;

        void Notify(const char* text, float seconds = 2.4f);
    };

    struct TabDef
    {
        const char* label;
        NodSprite   icon;
    };

    bool BeginFrame(Context& ctx, const NodDrawApi* draw, const NodInput* input,
                    const char* title, const char* subtitle,
                    const TabDef* tabs, int tabCount,
                    const char* rightBadge = "Made by Travers");
    void EndFrame(Context& ctx);

    void BeginCard(Context& ctx, const char* title, NodSprite icon = { 0, 0, NOD_ICON_NONE });
    void EndCard(Context& ctx);

    bool Toggle(Context& ctx, const char* label, bool& value, const char* hint = nullptr);
    bool Button(Context& ctx, const char* label, const char* actionText = "Run", const char* hint = nullptr);
    bool SliderFloat(Context& ctx, const char* label, float& value, float lo, float hi, float step, const char* fmt = "%.2f", const char* hint = nullptr);
    bool SliderInt(Context& ctx, const char* label, int& value, int lo, int hi, int step = 1, const char* suffix = "", const char* hint = nullptr);
    bool Choice(Context& ctx, const char* label, int& index, const char* const* items, int count, const char* hint = nullptr);
    void InfoRow(Context& ctx, const char* label, const char* value);
}
