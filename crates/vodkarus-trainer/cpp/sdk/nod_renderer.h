#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct NodColor {
    float r, g, b, a;
} NodColor;

enum NodIconId {
    NOD_ICON_NONE = 0,
    NOD_ICON_HEART,
    NOD_ICON_WAYPOINT,
    NOD_ICON_GUN,
    NOD_ICON_CAR,
    NOD_ICON_WORLD,
    NOD_ICON_WEATHER,
    NOD_ICON_RADIO,
    NOD_ICON_SETTINGS,
    NOD_ICON_STAR,
    NOD_ICON_HOUSE,
    NOD_ICON_WRENCH,
    NOD_ICON_BOLT,
    NOD_ICON_COUNT
};

typedef struct NodSprite {
    uint64_t txdHash;
    uint32_t spriteHash;
    uint32_t iconId;
} NodSprite;

typedef struct NodInput {
    float   screenW;
    float   screenH;
    float   dt;
    float   dpiScale;

    float   mouseX;
    float   mouseY;
    float   mouseWheel;
    uint8_t mouseDown;
    uint8_t mousePressed;
    uint8_t mouseReleased;
    uint8_t hasPointer;

    uint8_t toggleMenu;
    uint8_t navUp;
    uint8_t navDown;
    uint8_t navLeft;
    uint8_t navRight;
    uint8_t navAccept;
    uint8_t navBack;
    uint8_t tabPrev;
    uint8_t tabNext;
    uint8_t navFast;

    uint8_t gamepadConnected;
    uint8_t cardPrev;
    uint8_t cardNext;
    uint8_t reserved[1];
    const char* hostName;
} NodInput;

typedef struct NodDrawApi {
    void* user;
    void  (*fillRect)(void* user, float x, float y, float w, float h, NodColor col, float rounding);
    void  (*strokeRect)(void* user, float x, float y, float w, float h, NodColor col, float thickness, float rounding);
    void  (*drawText)(void* user, float x, float y, float sizePx, NodColor col, const char* text);
    float (*measureText)(void* user, float sizePx, const char* text);
    void  (*pushClip)(void* user, float x, float y, float w, float h);
    void  (*popClip)(void* user);
    void  (*drawIcon)(void* user, NodSprite sprite, float x, float y, float sizePx, NodColor col);
    void  (*drawLine)(void* user, float x0, float y0, float x1, float y1, float thickness, NodColor col);
} NodDrawApi;

typedef void (*NodFrameCallback)(const NodDrawApi* draw, const NodInput* input, void* user);

typedef struct NodHostBridge {
    uint32_t version;
    void (*registerUiCallback)(NodFrameCallback cb, void* user);
    void (*unregisterUiCallback)(NodFrameCallback cb);
    void (*setMenuOpen)(int open);
    void (*setToggleKeyVk)(uint32_t vk);
    void (*getPerfStats)(float* outOverlayMs, uint32_t* outWidth, uint32_t* outHeight);
    const char* (*getConfigDir)(void);
} NodHostBridge;

#ifdef __cplusplus
}
#endif
