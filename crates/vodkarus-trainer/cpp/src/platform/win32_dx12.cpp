#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <d3dcompiler.h>

#include "win32_dx12.h"
#include "win32_host.h"
#include "../core/shvi_core.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>
#include <vector>

#pragma comment(lib, "d3d12.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "gdi32.lib")

namespace shvi::dx12
{
    namespace
    {
        constexpr UINT kRingSlots     = 16;
        constexpr UINT kMaxVerts      = 32768;
        constexpr UINT kAtlasSize     = 512;
        constexpr int  kFirstChar     = 32;
        constexpr int  kLastChar      = 126;
        constexpr int  kGlyphCount    = kLastChar - kFirstChar + 1;

        struct Vertex
        {
            float x, y;
            float u, v;
            float r, g, b, a;
            // Rounded box (Icarus look): local position from the box centre,
            // half size, corner radius and stroke width. bw == 0 samples the atlas.
            float bx = 0, by = 0, bw = 0, bh = 0;
            float br = 0, bt = 0;
        };

        struct DrawCmd
        {
            UINT startVertex = 0;
            UINT vertexCount = 0;
            D3D12_RECT clip{};
        };

        struct GlyphInfo
        {
            float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
            float w = 0, h = 0, advance = 0;
        };

        struct RingSlot
        {
            ID3D12CommandAllocator* alloc    = nullptr;
            ID3D12Resource*         vb       = nullptr;
            Vertex*                 vbMapped = nullptr;
            UINT64                  fenceVal = 0;
        };

        struct UiEntry
        {
            NodFrameCallback cb   = nullptr;
            void*            user = nullptr;
        };

        const char kVsSrc[] =
            "cbuffer ScreenCB : register(b0) { float2 invSize; float2 pad; };"
            "struct VSIn { float2 pos : POSITION; float2 uv : TEXCOORD0; float4 col : COLOR0; float4 box : TEXCOORD1; float2 rt : TEXCOORD2; };"
            "struct PSIn { float4 pos : SV_POSITION; float2 uv : TEXCOORD0; float4 col : COLOR0; float4 box : TEXCOORD1; float2 rt : TEXCOORD2; };"
            "PSIn main(VSIn i) {"
            "  PSIn o;"
            "  o.pos = float4(i.pos.x * invSize.x * 2.0 - 1.0, 1.0 - i.pos.y * invSize.y * 2.0, 0.0, 1.0);"
            "  o.uv  = i.uv;"
            "  o.col = i.col;"
            "  o.box = i.box;"
            "  o.rt  = i.rt;"
            "  return o;"
            "}";

        const char kPsSrc[] =
            "Texture2D atlas : register(t0);"
            "SamplerState samp : register(s0);"
            "struct PSIn { float4 pos : SV_POSITION; float2 uv : TEXCOORD0; float4 col : COLOR0; float4 box : TEXCOORD1; float2 rt : TEXCOORD2; };"
            "float4 main(PSIn i) : SV_Target {"
            "  if (i.box.z <= 0.0) {"
            "    float a = atlas.Sample(samp, i.uv).a;"
            "    return float4(i.col.rgb, i.col.a * a);"
            "  }"
            "  float r = min(i.rt.x, min(i.box.z, i.box.w));"
            "  float2 q = abs(i.box.xy) - i.box.zw + r;"
            "  float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;"
            "  float a = saturate(0.5 - d);"
            "  if (i.rt.y > 0.0) a *= saturate(0.5 + d + i.rt.y);"
            "  return float4(i.col.rgb, i.col.a * a);"
            "}";

        using PresentFn        = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);
        using Present1Fn       = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain1*, UINT, UINT, const DXGI_PRESENT_PARAMETERS*);
        using ResizeFn         = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT, UINT, DXGI_FORMAT, UINT);
        using Resize1Fn        = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain3*, UINT, UINT, UINT, DXGI_FORMAT, UINT, const UINT*, IUnknown* const*);
        using ExecListsFn      = void(STDMETHODCALLTYPE*)(ID3D12CommandQueue*, UINT, ID3D12CommandList* const*);

        PresentFn   g_origPresent   = nullptr;
        Present1Fn  g_origPresent1  = nullptr;
        ResizeFn    g_origResize    = nullptr;
        Resize1Fn   g_origResize1   = nullptr;
        ExecListsFn g_origExecLists = nullptr;

        void**      g_scVtable      = nullptr;
        void**      g_qVtable       = nullptr;
        bool        g_hookedPresent1 = false;
        bool        g_hookedResize1  = false;

        bool PatchVtableSlot(void** vtable, int index, void* replacement, void** origOut)
        {
            if (!vtable || !replacement) return false;
            DWORD oldProt = 0;
            if (!VirtualProtect(&vtable[index], sizeof(void*), PAGE_READWRITE, &oldProt))
                return false;
            void* prev = InterlockedExchangePointer(&vtable[index], replacement);
            DWORD dummy = 0;
            VirtualProtect(&vtable[index], sizeof(void*), oldProt, &dummy);
            if (origOut) *origOut = prev;
            return prev != nullptr;
        }

        void RestoreVtableSlot(void** vtable, int index, void* original)
        {
            if (!vtable || !original) return;
            DWORD oldProt = 0;
            if (VirtualProtect(&vtable[index], sizeof(void*), PAGE_READWRITE, &oldProt))
            {
                InterlockedExchangePointer(&vtable[index], original);
                DWORD dummy = 0;
                VirtualProtect(&vtable[index], sizeof(void*), oldProt, &dummy);
            }
        }

        std::atomic<bool>    g_active{ false };
        std::atomic<bool>    g_uiSuspended{ false };
        std::atomic<int32_t> g_inHook{ 0 };
        std::atomic<int32_t> g_inUiCall{ 0 };
        std::mutex           g_renderMutex;

        IDXGISwapChain*      g_cachedDescSc = nullptr;
        DXGI_SWAP_CHAIN_DESC1 g_cachedDesc1{};
        bool                 g_cachedDescValid = false;

        ID3D12Device*              g_device    = nullptr;
        ID3D12CommandQueue*        g_queue     = nullptr;
        std::atomic<bool>          g_queueBound{ false };
        std::mutex                 g_queueCacheMutex;
        constexpr UINT             kMaxSeenQueues = 32;
        ID3D12CommandQueue*        g_seenQueues[kMaxSeenQueues]{};
        UINT                       g_seenQueueCount = 0;
        thread_local int           tl_presentDepth  = 0;
        IDXGISwapChain3*           g_swapChain = nullptr;
        ID3D12RootSignature*       g_rootSig   = nullptr;
        ID3D12PipelineState*       g_pso       = nullptr;
        DXGI_FORMAT                g_psoFormat = DXGI_FORMAT_UNKNOWN;
        ID3D12DescriptorHeap*      g_rtvHeap   = nullptr;
        ID3D12DescriptorHeap*      g_srvHeap   = nullptr;
        ID3D12GraphicsCommandList* g_cmdList   = nullptr;
        ID3D12Fence*               g_fence     = nullptr;
        HANDLE                     g_fenceEvt  = nullptr;
        UINT64                     g_nextFence = 1;
        UINT                       g_ringIdx   = 0;
        UINT                       g_rtvStep   = 0;
        ID3D12Resource*            g_cachedRtvPtr[8]{};
        DXGI_FORMAT                g_cachedRtvFmt[8]{};
        RingSlot                   g_ring[kRingSlots]{};

        ID3D12Resource* g_atlasTex     = nullptr;
        GlyphInfo       g_glyphs[kGlyphCount]{};
        GlyphInfo       g_icons[NOD_ICON_COUNT]{};
        float           g_atlasFontPx  = 30.0f;
        float           g_whiteU       = 0.5f / kAtlasSize;
        float           g_whiteV       = 0.5f / kAtlasSize;
        bool            g_atlasReady   = false;
        std::vector<uint8_t> g_atlasUploadBytes;

        std::vector<Vertex>     g_frameVerts;
        std::vector<DrawCmd>    g_frameCmds;
        std::vector<D3D12_RECT> g_clipStack;
        UINT                    g_screenW = 1920;
        UINT                    g_screenH = 1080;

        std::atomic<float>    g_lastOverlayMs{ 0.0f };
        std::atomic<uint32_t> g_lastW{ 0 };
        std::atomic<uint32_t> g_lastH{ 0 };

        std::mutex           g_uiMutex;
        std::vector<UiEntry> g_uiCallbacks;

        std::atomic<HWND> g_detectedHwnd{ nullptr };

        template <typename T>
        void SafeRelease(T*& p)
        {
            if (p) { p->Release(); p = nullptr; }
        }

        DXGI_FORMAT MakeRtvFormat(DXGI_FORMAT fmt)
        {
            switch (fmt)
            {
            case DXGI_FORMAT_R8G8B8A8_TYPELESS:    return DXGI_FORMAT_R8G8B8A8_UNORM;
            case DXGI_FORMAT_B8G8R8A8_TYPELESS:    return DXGI_FORMAT_B8G8R8A8_UNORM;
            case DXGI_FORMAT_R10G10B10A2_TYPELESS: return DXGI_FORMAT_R10G10B10A2_UNORM;
            case DXGI_FORMAT_R16G16B16A16_TYPELESS:return DXGI_FORMAT_R16G16B16A16_FLOAT;
            default:                               return fmt;
            }
        }

        void BakeFontAtlasPixels(float fontPx)
        {
            g_atlasFontPx = fontPx;
            g_atlasUploadBytes.assign(kAtlasSize * kAtlasSize * 4, 0);

            for (int y = 0; y < 4; ++y)
                for (int x = 0; x < 4; ++x)
                {
                    const size_t off = (static_cast<size_t>(y) * kAtlasSize + x) * 4;
                    g_atlasUploadBytes[off + 0] = 255;
                    g_atlasUploadBytes[off + 1] = 255;
                    g_atlasUploadBytes[off + 2] = 255;
                    g_atlasUploadBytes[off + 3] = 255;
                }
            g_whiteU = 1.5f / static_cast<float>(kAtlasSize);
            g_whiteV = 1.5f / static_cast<float>(kAtlasSize);

            BITMAPINFO bi{};
            bi.bmiHeader.biSize        = sizeof(bi.bmiHeader);
            bi.bmiHeader.biWidth       = kAtlasSize;
            bi.bmiHeader.biHeight      = -static_cast<LONG>(kAtlasSize);
            bi.bmiHeader.biPlanes      = 1;
            bi.bmiHeader.biBitCount    = 32;
            bi.bmiHeader.biCompression = BI_RGB;

            void* bits = nullptr;
            HDC dc = CreateCompatibleDC(nullptr);
            HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
            HGDIOBJ oldBmp = SelectObject(dc, bmp);

            HFONT font = CreateFontW(
                -static_cast<int>(fontPx + 0.5f), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
            HGDIOBJ oldFont = SelectObject(dc, font);

            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(255, 255, 255));
            std::memset(bits, 0, kAtlasSize * kAtlasSize * 4);

            TEXTMETRICW tm{};
            GetTextMetricsW(dc, &tm);
            const int lineH = (std::max)(8L, tm.tmHeight);

            int penX = 8;
            int penY = 8;
            for (int c = kFirstChar; c <= kLastChar; ++c)
            {
                const wchar_t wc = static_cast<wchar_t>(c);
                SIZE sz{};
                GetTextExtentPoint32W(dc, &wc, 1, &sz);
                const int gw = (std::max)(2L, sz.cx);
                const int gh = lineH;

                if (penX + gw + 4 >= static_cast<int>(kAtlasSize))
                {
                    penX = 4;
                    penY += lineH + 4;
                }
                if (penY + gh + 2 >= static_cast<int>(kAtlasSize))
                    break;

                TextOutW(dc, penX, penY, &wc, 1);

                GlyphInfo& gi = g_glyphs[c - kFirstChar];
                gi.u0 = static_cast<float>(penX) / kAtlasSize;
                gi.v0 = static_cast<float>(penY) / kAtlasSize;
                gi.u1 = static_cast<float>(penX + gw) / kAtlasSize;
                gi.v1 = static_cast<float>(penY + gh) / kAtlasSize;
                gi.w  = static_cast<float>(gw);
                gi.h  = static_cast<float>(gh);
                gi.advance = static_cast<float>(gw);

                penX += gw + 4;
            }

            HBRUSH whiteBr = CreateSolidBrush(RGB(255, 255, 255));
            HBRUSH blackBr = CreateSolidBrush(RGB(0, 0, 0));
            HPEN   whitePn = CreatePen(PS_SOLID, 2, RGB(255, 255, 255));
            HPEN   nullPn  = static_cast<HPEN>(GetStockObject(NULL_PEN));
            HGDIOBJ oldBr  = SelectObject(dc, whiteBr);
            HGDIOBJ oldPn  = SelectObject(dc, nullPn);

            constexpr int kIconSz = 32;
            const int iconBaseY   = 320;
            for (int id = 1; id < NOD_ICON_COUNT; ++id)
            {
                const int ox = 8 + (id - 1) * (kIconSz + 6);
                const int oy = iconBaseY;
                SelectObject(dc, whiteBr);
                SelectObject(dc, nullPn);

                auto pt = [&](int dx, int dy) -> POINT { return { ox + dx, oy + dy }; };
                switch (id)
                {
                case NOD_ICON_HEART:
                {
                    Ellipse(dc, ox + 4, oy + 6, ox + 17, oy + 19);
                    Ellipse(dc, ox + 15, oy + 6, ox + 28, oy + 19);
                    POINT tri[] = { pt(5, 14), pt(27, 14), pt(16, 28) };
                    Polygon(dc, tri, 3);
                    break;
                }
                case NOD_ICON_WAYPOINT:
                {
                    Ellipse(dc, ox + 7, oy + 3, ox + 25, oy + 21);
                    POINT tip[] = { pt(8, 15), pt(24, 15), pt(16, 30) };
                    Polygon(dc, tip, 3);
                    SelectObject(dc, blackBr);
                    Ellipse(dc, ox + 12, oy + 8, ox + 20, oy + 16);
                    break;
                }
                case NOD_ICON_GUN:
                {

                    POINT body[] = {
                        pt(4, 9), pt(27, 9), pt(27, 14), pt(29, 14), pt(29, 16),
                        pt(16, 16), pt(13, 27), pt(6, 27), pt(9, 16), pt(4, 15)
                    };
                    Polygon(dc, body, 10);
                    SelectObject(dc, whitePn);
                    SelectObject(dc, GetStockObject(NULL_BRUSH));
                    Rectangle(dc, ox + 13, oy + 15, ox + 20, oy + 21);
                    break;
                }
                case NOD_ICON_CAR:
                {
                    POINT cabin[] = { pt(8, 14), pt(11, 8), pt(21, 8), pt(24, 14) };
                    Polygon(dc, cabin, 4);
                    RoundRect(dc, ox + 4, oy + 13, ox + 28, oy + 22, 4, 4);
                    Ellipse(dc, ox + 6, oy + 19, ox + 13, oy + 26);
                    Ellipse(dc, ox + 19, oy + 19, ox + 26, oy + 26);
                    SelectObject(dc, blackBr);
                    Rectangle(dc, ox + 11, oy + 10, ox + 21, oy + 14);
                    break;
                }
                case NOD_ICON_WORLD:
                {
                    SelectObject(dc, whitePn);
                    SelectObject(dc, GetStockObject(NULL_BRUSH));
                    Ellipse(dc, ox + 4, oy + 4, ox + 28, oy + 28);
                    Ellipse(dc, ox + 11, oy + 4, ox + 21, oy + 28);
                    MoveToEx(dc, ox + 5, oy + 16, nullptr); LineTo(dc, ox + 27, oy + 16);
                    MoveToEx(dc, ox + 7, oy + 10, nullptr); LineTo(dc, ox + 25, oy + 10);
                    MoveToEx(dc, ox + 7, oy + 22, nullptr); LineTo(dc, ox + 25, oy + 22);
                    break;
                }
                case NOD_ICON_WEATHER:
                {
                    Ellipse(dc, ox + 6, oy + 13, ox + 18, oy + 25);
                    Ellipse(dc, ox + 12, oy + 8, ox + 24, oy + 21);
                    Ellipse(dc, ox + 18, oy + 13, ox + 28, oy + 24);
                    Rectangle(dc, ox + 10, oy + 18, ox + 24, oy + 25);
                    break;
                }
                case NOD_ICON_RADIO:
                {
                    Ellipse(dc, ox + 6, oy + 20, ox + 14, oy + 27);
                    Ellipse(dc, ox + 18, oy + 18, ox + 26, oy + 25);
                    Rectangle(dc, ox + 12, oy + 7, ox + 15, oy + 23);
                    Rectangle(dc, ox + 24, oy + 5, ox + 27, oy + 21);
                    POINT beam[] = { pt(12, 7), pt(27, 5), pt(27, 10), pt(12, 12) };
                    Polygon(dc, beam, 4);
                    break;
                }
                case NOD_ICON_SETTINGS:
                {
                    Ellipse(dc, ox + 7, oy + 7, ox + 25, oy + 25);
                    Rectangle(dc, ox + 14, oy + 3, ox + 18, oy + 29);
                    Rectangle(dc, ox + 3, oy + 14, ox + 29, oy + 18);
                    POINT d1[] = { pt(6, 9), pt(9, 6), pt(26, 23), pt(23, 26) };
                    POINT d2[] = { pt(23, 6), pt(26, 9), pt(9, 26), pt(6, 23) };
                    Polygon(dc, d1, 4);
                    Polygon(dc, d2, 4);
                    SelectObject(dc, blackBr);
                    Ellipse(dc, ox + 12, oy + 12, ox + 20, oy + 20);
                    break;
                }
                case NOD_ICON_STAR:
                {
                    POINT star[10];
                    for (int k = 0; k < 10; ++k)
                    {
                        const double ang = -1.57079632679 + k * 0.62831853071;
                        const double rad = (k % 2 == 0) ? 12.5 : 5.2;
                        star[k] = pt(static_cast<int>(16.0 + std::cos(ang) * rad),
                                     static_cast<int>(16.0 + std::sin(ang) * rad));
                    }
                    Polygon(dc, star, 10);
                    break;
                }
                case NOD_ICON_HOUSE:
                {
                    POINT roof[] = { pt(3, 15), pt(16, 4), pt(29, 15) };
                    Polygon(dc, roof, 3);
                    Rectangle(dc, ox + 7, oy + 15, ox + 25, oy + 28);
                    SelectObject(dc, blackBr);
                    Rectangle(dc, ox + 13, oy + 19, ox + 19, oy + 28);
                    break;
                }
                case NOD_ICON_WRENCH:
                {
                    POINT shaft[] = { pt(7, 23), pt(21, 9), pt(25, 13), pt(11, 27) };
                    Polygon(dc, shaft, 4);
                    Ellipse(dc, ox + 17, oy + 4, ox + 29, oy + 16);
                    SelectObject(dc, blackBr);
                    POINT notch[] = { pt(22, 4), pt(29, 4), pt(29, 11), pt(23, 11) };
                    Polygon(dc, notch, 4);
                    break;
                }
                case NOD_ICON_BOLT:
                {
                    POINT bolt[] = { pt(18, 3), pt(7, 17), pt(15, 17), pt(13, 29), pt(25, 14), pt(17, 14) };
                    Polygon(dc, bolt, 6);
                    break;
                }
                default:
                    break;
                }

                GlyphInfo& gi = g_icons[id];
                gi.u0 = static_cast<float>(ox) / kAtlasSize;
                gi.v0 = static_cast<float>(oy) / kAtlasSize;
                gi.u1 = static_cast<float>(ox + kIconSz) / kAtlasSize;
                gi.v1 = static_cast<float>(oy + kIconSz) / kAtlasSize;
                gi.w  = static_cast<float>(kIconSz);
                gi.h  = static_cast<float>(kIconSz);
            }

            SelectObject(dc, oldBr);
            SelectObject(dc, oldPn);
            DeleteObject(whiteBr);
            DeleteObject(blackBr);
            DeleteObject(whitePn);

            GdiFlush();

            const auto* src = static_cast<const uint8_t*>(bits);
            for (UINT y = 4; y < kAtlasSize; ++y)
            {
                for (UINT x = 0; x < kAtlasSize; ++x)
                {
                    const size_t off = (static_cast<size_t>(y) * kAtlasSize + x) * 4;
                    const uint8_t cov = src[off + 1];
                    g_atlasUploadBytes[off + 0] = 255;
                    g_atlasUploadBytes[off + 1] = 255;
                    g_atlasUploadBytes[off + 2] = 255;
                    g_atlasUploadBytes[off + 3] = cov;
                }
            }

            SelectObject(dc, oldFont);
            SelectObject(dc, oldBmp);
            DeleteObject(font);
            DeleteObject(bmp);
            DeleteDC(dc);
        }

        void PushClipCmd(const D3D12_RECT& r)
        {
            if (g_frameCmds.empty() ||
                std::memcmp(&g_frameCmds.back().clip, &r, sizeof(r)) != 0)
            {
                DrawCmd cmd{};
                cmd.startVertex = static_cast<UINT>(g_frameVerts.size());
                cmd.vertexCount = 0;
                cmd.clip        = r;
                g_frameCmds.push_back(cmd);
            }
        }

        void EmitQuad(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, NodColor c)
        {
            if (g_frameVerts.size() + 6 > kMaxVerts || c.a <= 0.001f)
                return;
            if (g_frameCmds.empty())
                PushClipCmd({ 0, 0, static_cast<LONG>(g_screenW), static_cast<LONG>(g_screenH) });

            g_frameVerts.push_back({ x0, y0, u0, v0, c.r, c.g, c.b, c.a });
            g_frameVerts.push_back({ x1, y0, u1, v0, c.r, c.g, c.b, c.a });
            g_frameVerts.push_back({ x1, y1, u1, v1, c.r, c.g, c.b, c.a });
            g_frameVerts.push_back({ x0, y0, u0, v0, c.r, c.g, c.b, c.a });
            g_frameVerts.push_back({ x1, y1, u1, v1, c.r, c.g, c.b, c.a });
            g_frameVerts.push_back({ x0, y1, u0, v1, c.r, c.g, c.b, c.a });
            g_frameCmds.back().vertexCount += 6;
        }

        // Anti-aliased rounded box (fill when stroke == 0), one quad grown by
        // a pixel so the edge can fade out. A radius of half the short side is a pill or circle.
        void EmitBox(float x, float y, float w, float h, float radius, float stroke, NodColor c)
        {
            if (g_frameVerts.size() + 6 > kMaxVerts || c.a <= 0.001f)
                return;
            if (g_frameCmds.empty())
                PushClipCmd({ 0, 0, static_cast<LONG>(g_screenW), static_cast<LONG>(g_screenH) });
            const float hx = w * 0.5f, hy = h * 0.5f;
            const float x0 = x - 1.0f, y0 = y - 1.0f, x1 = x + w + 1.0f, y1 = y + h + 1.0f;
            const float lx0 = -hx - 1.0f, ly0 = -hy - 1.0f, lx1 = hx + 1.0f, ly1 = hy + 1.0f;
            auto v = [&](float px, float py, float lx, float ly) {
                Vertex o{ px, py, g_whiteU, g_whiteV, c.r, c.g, c.b, c.a };
                o.bx = lx; o.by = ly; o.bw = hx; o.bh = hy; o.br = radius; o.bt = stroke;
                return o;
            };
            g_frameVerts.push_back(v(x0, y0, lx0, ly0));
            g_frameVerts.push_back(v(x1, y0, lx1, ly0));
            g_frameVerts.push_back(v(x1, y1, lx1, ly1));
            g_frameVerts.push_back(v(x0, y0, lx0, ly0));
            g_frameVerts.push_back(v(x1, y1, lx1, ly1));
            g_frameVerts.push_back(v(x0, y1, lx0, ly1));
            g_frameCmds.back().vertexCount += 6;
        }

        void ApiFillRect(void*, float x, float y, float w, float h, NodColor col, float rounding)
        {
            if (w <= 0.0f || h <= 0.0f) return;
            if (rounding > 0.25f)
            {
                EmitBox(x, y, w, h, rounding, 0.0f, col);
                return;
            }
            EmitQuad(x, y, x + w, y + h, g_whiteU, g_whiteV, g_whiteU, g_whiteV, col);
        }

        void ApiStrokeRect(void*, float x, float y, float w, float h, NodColor col, float t, float rounding)
        {
            if (w <= 0.0f || h <= 0.0f || t <= 0.0f) return;
            if (rounding > 0.25f)
            {
                EmitBox(x, y, w, h, rounding, t, col);
                return;
            }
            EmitQuad(x, y, x + w, y + t, g_whiteU, g_whiteV, g_whiteU, g_whiteV, col);
            EmitQuad(x, y + h - t, x + w, y + h, g_whiteU, g_whiteV, g_whiteU, g_whiteV, col);
            EmitQuad(x, y + t, x + t, y + h - t, g_whiteU, g_whiteV, g_whiteU, g_whiteV, col);
            EmitQuad(x + w - t, y + t, x + w, y + h - t, g_whiteU, g_whiteV, g_whiteU, g_whiteV, col);
        }

        void ApiDrawText(void*, float x, float y, float sizePx, NodColor col, const char* text)
        {
            if (!text || !*text || g_atlasFontPx <= 1.0f || col.a <= 0.001f) return;
            const float scale = sizePx / g_atlasFontPx;
            float cx = std::floor(x + 0.5f);
            const float cy = std::floor(y + 0.5f);

            for (const unsigned char* p = reinterpret_cast<const unsigned char*>(text); *p; ++p)
            {
                const int ch = *p;
                if (ch < kFirstChar || ch > kLastChar)
                {
                    cx += sizePx * 0.45f;
                    continue;
                }
                const GlyphInfo& g = g_glyphs[ch - kFirstChar];
                if (ch != ' ')
                    EmitQuad(cx, cy, cx + g.w * scale, cy + g.h * scale, g.u0, g.v0, g.u1, g.v1, col);
                cx += g.advance * scale;
            }
        }

        float ApiMeasureText(void*, float sizePx, const char* text)
        {
            if (!text || !*text || g_atlasFontPx <= 1.0f) return 0.0f;
            const float scale = sizePx / g_atlasFontPx;
            float w = 0.0f;
            for (const unsigned char* p = reinterpret_cast<const unsigned char*>(text); *p; ++p)
            {
                const int ch = *p;
                if (ch < kFirstChar || ch > kLastChar) w += sizePx * 0.45f;
                else w += g_glyphs[ch - kFirstChar].advance * scale;
            }
            return w;
        }

        void ApiPushClip(void*, float x, float y, float w, float h)
        {
            D3D12_RECT r{
                static_cast<LONG>((std::max)(0.0f, x)),
                static_cast<LONG>((std::max)(0.0f, y)),
                static_cast<LONG>((std::min)(static_cast<float>(g_screenW), x + w)),
                static_cast<LONG>((std::min)(static_cast<float>(g_screenH), y + h))
            };
            if (!g_clipStack.empty())
            {
                const D3D12_RECT& top = g_clipStack.back();
                r.left   = (std::max)(r.left, top.left);
                r.top    = (std::max)(r.top, top.top);
                r.right  = (std::min)(r.right, top.right);
                r.bottom = (std::min)(r.bottom, top.bottom);
            }
            if (r.right < r.left) r.right = r.left;
            if (r.bottom < r.top) r.bottom = r.top;
            g_clipStack.push_back(r);
            PushClipCmd(r);
        }

        void ApiPopClip(void*)
        {
            if (!g_clipStack.empty()) g_clipStack.pop_back();
            D3D12_RECT r = g_clipStack.empty()
                ? D3D12_RECT{ 0, 0, static_cast<LONG>(g_screenW), static_cast<LONG>(g_screenH) }
                : g_clipStack.back();
            PushClipCmd(r);
        }

        void ApiDrawIcon(void*, NodSprite sprite, float x, float y, float sizePx, NodColor col)
        {
            if (sprite.iconId == NOD_ICON_NONE || sprite.iconId >= NOD_ICON_COUNT || sizePx <= 0.0f)
                return;
            const GlyphInfo& g = g_icons[sprite.iconId];
            if (g.w <= 0.0f) return;
            const float px = std::floor(x + 0.5f);
            const float py = std::floor(y + 0.5f);
            EmitQuad(px, py, px + sizePx, py + sizePx, g.u0, g.v0, g.u1, g.v1, col);
        }

        void ApiDrawLine(void*, float x0, float y0, float x1, float y1, float thickness, NodColor c)
        {
            if (g_frameVerts.size() + 6 > kMaxVerts || c.a <= 0.001f || thickness <= 0.0f)
                return;
            const float dx = x1 - x0;
            const float dy = y1 - y0;
            const float len = std::sqrt(dx * dx + dy * dy);
            if (len < 0.5f) return;
            if (g_frameCmds.empty())
                PushClipCmd({ 0, 0, static_cast<LONG>(g_screenW), static_cast<LONG>(g_screenH) });

            const float halfT = thickness * 0.5f;
            const float nx = (-dy / len) * halfT;
            const float ny = ( dx / len) * halfT;

            const Vertex v0{ x0 + nx, y0 + ny, g_whiteU, g_whiteV, c.r, c.g, c.b, c.a };
            const Vertex v1{ x1 + nx, y1 + ny, g_whiteU, g_whiteV, c.r, c.g, c.b, c.a };
            const Vertex v2{ x1 - nx, y1 - ny, g_whiteU, g_whiteV, c.r, c.g, c.b, c.a };
            const Vertex v3{ x0 - nx, y0 - ny, g_whiteU, g_whiteV, c.r, c.g, c.b, c.a };

            g_frameVerts.push_back(v0);
            g_frameVerts.push_back(v1);
            g_frameVerts.push_back(v2);
            g_frameVerts.push_back(v0);
            g_frameVerts.push_back(v2);
            g_frameVerts.push_back(v3);
            g_frameCmds.back().vertexCount += 6;
        }

        void WaitAllGpu()
        {
            if (!g_queue || !g_fence || !g_fenceEvt) return;
            const UINT64 v = g_nextFence++;
            if (SUCCEEDED(g_queue->Signal(g_fence, v)) && g_fence->GetCompletedValue() < v)
            {
                g_fence->SetEventOnCompletion(v, g_fenceEvt);
                WaitForSingleObject(g_fenceEvt, 250);
            }
        }

        void DestroyGpuResources()
        {
            WaitAllGpu();
            for (auto& s : g_ring)
            {
                if (s.vb && s.vbMapped) { s.vb->Unmap(0, nullptr); s.vbMapped = nullptr; }
                SafeRelease(s.vb);
                SafeRelease(s.alloc);
                s.fenceVal = 0;
            }
            SafeRelease(g_atlasTex);
            g_atlasReady = false;
            g_cachedDescValid = false;
            g_cachedDescSc = nullptr;
            std::memset(g_cachedRtvPtr, 0, sizeof(g_cachedRtvPtr));
            std::memset(g_cachedRtvFmt, 0, sizeof(g_cachedRtvFmt));
            SafeRelease(g_cmdList);
            SafeRelease(g_pso);
            g_psoFormat = DXGI_FORMAT_UNKNOWN;
            SafeRelease(g_rootSig);
            SafeRelease(g_rtvHeap);
            SafeRelease(g_srvHeap);
            SafeRelease(g_fence);
            if (g_fenceEvt) { CloseHandle(g_fenceEvt); g_fenceEvt = nullptr; }
            SafeRelease(g_device);
        }

        bool UploadFontAtlas(ID3D12GraphicsCommandList* cmd, ID3D12Resource*& tempUploadOut)
        {
            tempUploadOut = nullptr;
            if (g_atlasUploadBytes.empty())
                BakeFontAtlasPixels(30.0f);

            D3D12_RESOURCE_DESC texDesc{};
            texDesc.Dimension        = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
            texDesc.Width            = kAtlasSize;
            texDesc.Height           = kAtlasSize;
            texDesc.DepthOrArraySize = 1;
            texDesc.MipLevels        = 1;
            texDesc.Format           = DXGI_FORMAT_R8G8B8A8_UNORM;
            texDesc.SampleDesc.Count = 1;
            texDesc.Layout           = D3D12_TEXTURE_LAYOUT_UNKNOWN;

            D3D12_HEAP_PROPERTIES defHeap{ D3D12_HEAP_TYPE_DEFAULT };
            if (FAILED(g_device->CreateCommittedResource(&defHeap, D3D12_HEAP_FLAG_NONE, &texDesc,
                D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&g_atlasTex))))
                return false;

            const UINT rowPitch = kAtlasSize * 4;
            const UINT totalBytes = rowPitch * kAtlasSize;

            D3D12_HEAP_PROPERTIES upHeap{ D3D12_HEAP_TYPE_UPLOAD };
            D3D12_RESOURCE_DESC upDesc{};
            upDesc.Dimension        = D3D12_RESOURCE_DIMENSION_BUFFER;
            upDesc.Width            = totalBytes;
            upDesc.Height           = 1;
            upDesc.DepthOrArraySize = 1;
            upDesc.MipLevels        = 1;
            upDesc.SampleDesc.Count = 1;
            upDesc.Layout           = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

            if (FAILED(g_device->CreateCommittedResource(&upHeap, D3D12_HEAP_FLAG_NONE, &upDesc,
                D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&tempUploadOut))))
                return false;

            void* mapped = nullptr;
            if (SUCCEEDED(tempUploadOut->Map(0, nullptr, &mapped)))
            {
                std::memcpy(mapped, g_atlasUploadBytes.data(), totalBytes);
                tempUploadOut->Unmap(0, nullptr);
            }

            D3D12_TEXTURE_COPY_LOCATION dstLoc{};
            dstLoc.pResource        = g_atlasTex;
            dstLoc.Type             = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
            dstLoc.SubresourceIndex = 0;

            D3D12_TEXTURE_COPY_LOCATION srcLoc{};
            srcLoc.pResource                            = tempUploadOut;
            srcLoc.Type                                 = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
            srcLoc.PlacedFootprint.Offset               = 0;
            srcLoc.PlacedFootprint.Footprint.Format     = DXGI_FORMAT_R8G8B8A8_UNORM;
            srcLoc.PlacedFootprint.Footprint.Width      = kAtlasSize;
            srcLoc.PlacedFootprint.Footprint.Height     = kAtlasSize;
            srcLoc.PlacedFootprint.Footprint.Depth      = 1;
            srcLoc.PlacedFootprint.Footprint.RowPitch   = rowPitch;

            cmd->CopyTextureRegion(&dstLoc, 0, 0, 0, &srcLoc, nullptr);

            D3D12_RESOURCE_BARRIER bar{};
            bar.Type                   = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            bar.Transition.pResource   = g_atlasTex;
            bar.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            bar.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
            bar.Transition.StateAfter  = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            cmd->ResourceBarrier(1, &bar);

            D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
            srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            srv.Format                  = DXGI_FORMAT_R8G8B8A8_UNORM;
            srv.ViewDimension           = D3D12_SRV_DIMENSION_TEXTURE2D;
            srv.Texture2D.MipLevels     = 1;
            g_device->CreateShaderResourceView(g_atlasTex, &srv, g_srvHeap->GetCPUDescriptorHandleForHeapStart());
            return true;
        }

        bool EnsureGpuResources(IDXGISwapChain3* sc, DXGI_FORMAT backFmt)
        {
            const DXGI_FORMAT wantFmt = MakeRtvFormat(backFmt);
            if (g_pso && g_psoFormat != wantFmt)
            {
                WaitAllGpu();
                SafeRelease(g_pso);
                g_psoFormat = DXGI_FORMAT_UNKNOWN;
            }
            if (g_device && g_pso && g_cmdList && g_atlasReady)
                return true;

            if (!g_device)
            {
                if (FAILED(sc->GetDevice(IID_PPV_ARGS(&g_device))))
                    return false;
            }

            if (!g_rtvHeap)
            {
                D3D12_DESCRIPTOR_HEAP_DESC d{};
                d.Type           = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
                d.NumDescriptors = 8;
                if (FAILED(g_device->CreateDescriptorHeap(&d, IID_PPV_ARGS(&g_rtvHeap))))
                    return false;
                g_rtvStep = g_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
            }

            if (!g_srvHeap)
            {
                D3D12_DESCRIPTOR_HEAP_DESC d{};
                d.Type           = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
                d.NumDescriptors = 1;
                d.Flags          = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
                if (FAILED(g_device->CreateDescriptorHeap(&d, IID_PPV_ARGS(&g_srvHeap))))
                    return false;
            }

            if (!g_rootSig)
            {
                D3D12_DESCRIPTOR_RANGE range{};
                range.RangeType                         = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
                range.NumDescriptors                    = 1;
                range.BaseShaderRegister                = 0;
                range.OffsetInDescriptorsFromTableStart = 0;

                D3D12_ROOT_PARAMETER params[2]{};
                params[0].ParameterType            = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
                params[0].Constants.ShaderRegister = 0;
                params[0].Constants.Num32BitValues = 4;
                params[0].ShaderVisibility         = D3D12_SHADER_VISIBILITY_VERTEX;

                params[1].ParameterType                       = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
                params[1].DescriptorTable.NumDescriptorRanges = 1;
                params[1].DescriptorTable.pDescriptorRanges   = &range;
                params[1].ShaderVisibility                    = D3D12_SHADER_VISIBILITY_PIXEL;

                D3D12_STATIC_SAMPLER_DESC samp{};
                samp.Filter           = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
                samp.AddressU         = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
                samp.AddressV         = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
                samp.AddressW         = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
                samp.ComparisonFunc   = D3D12_COMPARISON_FUNC_ALWAYS;
                samp.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

                D3D12_ROOT_SIGNATURE_DESC rsd{};
                rsd.NumParameters     = 2;
                rsd.pParameters       = params;
                rsd.NumStaticSamplers = 1;
                rsd.pStaticSamplers   = &samp;
                rsd.Flags             = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

                ID3DBlob* blob = nullptr;
                ID3DBlob* err  = nullptr;
                const HRESULT hr = D3D12SerializeRootSignature(&rsd, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &err);
                SafeRelease(err);
                if (FAILED(hr) || !blob) { SafeRelease(blob); return false; }
                const HRESULT hr2 = g_device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&g_rootSig));
                SafeRelease(blob);
                if (FAILED(hr2)) return false;
            }

            if (!g_pso)
            {
                ID3DBlob* vs = nullptr;
                ID3DBlob* ps = nullptr;
                ID3DBlob* err = nullptr;
                HRESULT hvs = D3DCompile(kVsSrc, sizeof(kVsSrc) - 1, nullptr, nullptr, nullptr, "main", "vs_5_0", 0, 0, &vs, &err);
                SafeRelease(err);
                HRESULT hps = D3DCompile(kPsSrc, sizeof(kPsSrc) - 1, nullptr, nullptr, nullptr, "main", "ps_5_0", 0, 0, &ps, &err);
                SafeRelease(err);
                if (FAILED(hvs) || FAILED(hps) || !vs || !ps)
                {
                    SafeRelease(vs); SafeRelease(ps);
                    return false;
                }

                D3D12_INPUT_ELEMENT_DESC layout[] = {
                    { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT,       0, offsetof(Vertex, x), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
                    { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, offsetof(Vertex, u), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
                    { "COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(Vertex, r), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
                    { "TEXCOORD", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(Vertex, bx), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
                    { "TEXCOORD", 2, DXGI_FORMAT_R32G32_FLOAT,       0, offsetof(Vertex, br), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
                };

                D3D12_GRAPHICS_PIPELINE_STATE_DESC p{};
                p.pRootSignature        = g_rootSig;
                p.VS                    = { vs->GetBufferPointer(), vs->GetBufferSize() };
                p.PS                    = { ps->GetBufferPointer(), ps->GetBufferSize() };
                p.InputLayout           = { layout, _countof(layout) };
                p.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
                p.NumRenderTargets      = 1;
                p.RTVFormats[0]         = MakeRtvFormat(backFmt);
                p.SampleDesc.Count      = 1;
                p.SampleMask            = UINT_MAX;
                p.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
                p.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
                p.BlendState.RenderTarget[0].BlendEnable           = TRUE;
                p.BlendState.RenderTarget[0].SrcBlend              = D3D12_BLEND_SRC_ALPHA;
                p.BlendState.RenderTarget[0].DestBlend             = D3D12_BLEND_INV_SRC_ALPHA;
                p.BlendState.RenderTarget[0].BlendOp               = D3D12_BLEND_OP_ADD;
                p.BlendState.RenderTarget[0].SrcBlendAlpha         = D3D12_BLEND_ONE;
                p.BlendState.RenderTarget[0].DestBlendAlpha        = D3D12_BLEND_INV_SRC_ALPHA;
                p.BlendState.RenderTarget[0].BlendOpAlpha          = D3D12_BLEND_OP_ADD;
                p.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;

                const HRESULT hr = g_device->CreateGraphicsPipelineState(&p, IID_PPV_ARGS(&g_pso));
                SafeRelease(vs);
                SafeRelease(ps);
                if (FAILED(hr)) return false;
                g_psoFormat = wantFmt;
            }

            if (!g_fence)
            {
                if (FAILED(g_device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&g_fence))))
                    return false;
                g_fenceEvt = CreateEventW(nullptr, FALSE, FALSE, nullptr);
            }

            for (UINT i = 0; i < kRingSlots; ++i)
            {
                if (!g_ring[i].alloc)
                {
                    if (FAILED(g_device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&g_ring[i].alloc))))
                        return false;
                }
                if (!g_ring[i].vb)
                {
                    D3D12_HEAP_PROPERTIES hp{ D3D12_HEAP_TYPE_UPLOAD };
                    D3D12_RESOURCE_DESC rd{};
                    rd.Dimension        = D3D12_RESOURCE_DIMENSION_BUFFER;
                    rd.Width            = kMaxVerts * sizeof(Vertex);
                    rd.Height           = 1;
                    rd.DepthOrArraySize = 1;
                    rd.MipLevels        = 1;
                    rd.SampleDesc.Count = 1;
                    rd.Layout           = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
                    if (FAILED(g_device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
                        D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&g_ring[i].vb))))
                        return false;
                    void* ptr = nullptr;
                    if (FAILED(g_ring[i].vb->Map(0, nullptr, &ptr)))
                        return false;
                    g_ring[i].vbMapped = static_cast<Vertex*>(ptr);
                }
            }

            if (!g_cmdList)
            {
                if (FAILED(g_device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, g_ring[0].alloc, g_pso, IID_PPV_ARGS(&g_cmdList))))
                    return false;
                g_cmdList->Close();
            }

            if (!g_atlasReady && g_queue)
            {
                ID3D12Resource* uploadBuf = nullptr;
                g_ring[0].alloc->Reset();
                g_cmdList->Reset(g_ring[0].alloc, nullptr);
                if (UploadFontAtlas(g_cmdList, uploadBuf))
                {
                    g_cmdList->Close();
                    ID3D12CommandList* lists[] = { g_cmdList };
                    g_origExecLists ? g_origExecLists(g_queue, 1, lists) : g_queue->ExecuteCommandLists(1, lists);
                    WaitAllGpu();
                    g_atlasReady = true;
                }
                SafeRelease(uploadBuf);
            }

            return g_atlasReady;
        }

        ID3D12CommandQueue* ResolveQueueForDevice(ID3D12Device* dev)
        {
            if (!dev) return nullptr;
            if (g_queue && g_queueBound.load(std::memory_order_acquire) && dev == g_device)
                return g_queue;
            auto matches = [dev](ID3D12CommandQueue* q) -> bool {
                if (!q) return false;
                ID3D12Device* qDev = nullptr;
                const bool ok = SUCCEEDED(q->GetDevice(IID_PPV_ARGS(&qDev))) && (qDev == dev);
                if (qDev) qDev->Release();
                return ok;
            };
            if (matches(g_queue))
            {
                g_queueBound.store(true, std::memory_order_release);
                return g_queue;
            }

            std::lock_guard<std::mutex> ql(g_queueCacheMutex);
            for (UINT i = 0; i < g_seenQueueCount; ++i)
            {
                if (matches(g_seenQueues[i]))
                {
                    g_queue = g_seenQueues[i];
                    g_queueBound.store(true, std::memory_order_release);
                    return g_queue;
                }
            }
            g_queueBound.store(false, std::memory_order_release);
            return nullptr;
        }

        void RenderOverlay(IDXGISwapChain* scBase)
        {
            if (!g_active.load(std::memory_order_acquire) || !scBase)
                return;

            std::unique_lock<std::mutex> lock(g_renderMutex, std::try_to_lock);
            if (!lock.owns_lock()) return;

            LARGE_INTEGER q0{}, q1{};
            QueryPerformanceCounter(&q0);

            IDXGISwapChain3* sc = nullptr;
            if (FAILED(scBase->QueryInterface(IID_PPV_ARGS(&sc))) || !sc)
                return;

            ID3D12Device* scDev = nullptr;
            if (FAILED(sc->GetDevice(IID_PPV_ARGS(&scDev))) || !scDev)
            {
                sc->Release();
                return;
            }
            if (g_device && g_device != scDev)
            {
                DestroyGpuResources();
                g_queueBound.store(false, std::memory_order_release);
            }
            ID3D12CommandQueue* activeQueue = ResolveQueueForDevice(scDev);
            scDev->Release();
            if (!activeQueue)
            {
                sc->Release();
                return;
            }

            DXGI_SWAP_CHAIN_DESC1 desc{};
            if (g_cachedDescValid && g_cachedDescSc == scBase)
            {
                desc = g_cachedDesc1;
            }
            else
            {
                DXGI_SWAP_CHAIN_DESC desc0{};
                sc->GetDesc1(&desc);
                sc->GetDesc(&desc0);
                if (desc0.OutputWindow)
                    g_detectedHwnd.store(desc0.OutputWindow, std::memory_order_release);
                g_cachedDescSc    = scBase;
                g_cachedDesc1     = desc;
                g_cachedDescValid = true;
            }

            g_swapChain = sc;
            g_screenW   = desc.Width ? desc.Width : 1920;
            g_screenH   = desc.Height ? desc.Height : 1080;
            g_lastW.store(g_screenW, std::memory_order_relaxed);
            g_lastH.store(g_screenH, std::memory_order_relaxed);

            shvi::core::OnPresent(scBase);

            if (g_uiSuspended.load(std::memory_order_acquire))
            {
                sc->Release();
                return;
            }

            g_inUiCall.fetch_add(1, std::memory_order_acquire);
            if (g_uiSuspended.load(std::memory_order_acquire))
            {
                g_inUiCall.fetch_sub(1, std::memory_order_release);
                sc->Release();
                return;
            }

            static std::vector<UiEntry> s_cbs;
            s_cbs.clear();
            {
                std::lock_guard<std::mutex> ul(g_uiMutex);
                s_cbs.insert(s_cbs.end(), g_uiCallbacks.begin(), g_uiCallbacks.end());
            }
            if (s_cbs.empty())
            {
                g_inUiCall.fetch_sub(1, std::memory_order_release);
                sc->Release();
                return;
            }

            if (!EnsureGpuResources(sc, desc.Format))
            {
                g_inUiCall.fetch_sub(1, std::memory_order_release);
                sc->Release();
                return;
            }

            if (g_frameVerts.capacity() < 16384) g_frameVerts.reserve(16384);
            if (g_frameCmds.capacity() < 64)     g_frameCmds.reserve(64);
            g_frameVerts.clear();
            g_frameCmds.clear();
            g_clipStack.clear();

            NodInput input{};
            win32::PollInput(input, static_cast<float>(g_screenW), static_cast<float>(g_screenH), win32::HostName());

            const NodDrawApi api{
                nullptr,
                &ApiFillRect,
                &ApiStrokeRect,
                &ApiDrawText,
                &ApiMeasureText,
                &ApiPushClip,
                &ApiPopClip,
                &ApiDrawIcon,
                &ApiDrawLine
            };

            for (const auto& e : s_cbs)
            {
                if (e.cb) e.cb(&api, &input, e.user);
            }
            g_inUiCall.fetch_sub(1, std::memory_order_release);

            if (g_frameVerts.empty())
            {
                sc->Release();
                return;
            }

            RingSlot& slot = g_ring[g_ringIdx];
            g_ringIdx = (g_ringIdx + 1) % kRingSlots;
            if (slot.fenceVal && g_fence->GetCompletedValue() < slot.fenceVal)
            {
                g_fence->SetEventOnCompletion(slot.fenceVal, g_fenceEvt);
                if (WaitForSingleObject(g_fenceEvt, 4) != WAIT_OBJECT_0)
                {
                    sc->Release();
                    return;
                }
            }

            const UINT backIdx = sc->GetCurrentBackBufferIndex();
            ID3D12Resource* backBuf = nullptr;
            if (FAILED(sc->GetBuffer(backIdx, IID_PPV_ARGS(&backBuf))) || !backBuf)
            {
                sc->Release();
                return;
            }

            std::memcpy(slot.vbMapped, g_frameVerts.data(), g_frameVerts.size() * sizeof(Vertex));

            const UINT rtvSlot = backIdx & 7u;
            const DXGI_FORMAT rtvFmt = MakeRtvFormat(desc.Format);
            D3D12_CPU_DESCRIPTOR_HANDLE rtv = g_rtvHeap->GetCPUDescriptorHandleForHeapStart();
            rtv.ptr += static_cast<SIZE_T>(rtvSlot) * g_rtvStep;
            if (g_cachedRtvPtr[rtvSlot] != backBuf || g_cachedRtvFmt[rtvSlot] != rtvFmt)
            {
                D3D12_RENDER_TARGET_VIEW_DESC rtvDesc{};
                rtvDesc.Format        = rtvFmt;
                rtvDesc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
                g_device->CreateRenderTargetView(backBuf, &rtvDesc, rtv);
                g_cachedRtvPtr[rtvSlot] = backBuf;
                g_cachedRtvFmt[rtvSlot] = rtvFmt;
            }

            slot.alloc->Reset();
            g_cmdList->Reset(slot.alloc, g_pso);

            D3D12_RESOURCE_BARRIER bToRt{};
            bToRt.Type                   = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            bToRt.Transition.pResource   = backBuf;
            bToRt.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            bToRt.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
            bToRt.Transition.StateAfter  = D3D12_RESOURCE_STATE_RENDER_TARGET;
            g_cmdList->ResourceBarrier(1, &bToRt);

            g_cmdList->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
            D3D12_VIEWPORT vp{ 0.0f, 0.0f, static_cast<float>(g_screenW), static_cast<float>(g_screenH), 0.0f, 1.0f };
            g_cmdList->RSSetViewports(1, &vp);

            ID3D12DescriptorHeap* heaps[] = { g_srvHeap };
            g_cmdList->SetDescriptorHeaps(1, heaps);
            g_cmdList->SetGraphicsRootSignature(g_rootSig);
            const float cb[4] = { 1.0f / static_cast<float>(g_screenW), 1.0f / static_cast<float>(g_screenH), 0.0f, 0.0f };
            g_cmdList->SetGraphicsRoot32BitConstants(0, 4, cb, 0);
            g_cmdList->SetGraphicsRootDescriptorTable(1, g_srvHeap->GetGPUDescriptorHandleForHeapStart());

            D3D12_VERTEX_BUFFER_VIEW vbv{};
            vbv.BufferLocation = slot.vb->GetGPUVirtualAddress();
            vbv.SizeInBytes    = static_cast<UINT>(g_frameVerts.size() * sizeof(Vertex));
            vbv.StrideInBytes  = sizeof(Vertex);
            g_cmdList->IASetVertexBuffers(0, 1, &vbv);
            g_cmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

            for (const auto& cmd : g_frameCmds)
            {
                if (!cmd.vertexCount) continue;
                g_cmdList->RSSetScissorRects(1, &cmd.clip);
                g_cmdList->DrawInstanced(cmd.vertexCount, 1, cmd.startVertex, 0);
            }

            D3D12_RESOURCE_BARRIER bToPres = bToRt;
            bToPres.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
            bToPres.Transition.StateAfter  = D3D12_RESOURCE_STATE_PRESENT;
            g_cmdList->ResourceBarrier(1, &bToPres);

            g_cmdList->Close();
            ID3D12CommandList* lists[] = { g_cmdList };
            g_origExecLists ? g_origExecLists(activeQueue, 1, lists) : activeQueue->ExecuteCommandLists(1, lists);

            slot.fenceVal = g_nextFence++;
            activeQueue->Signal(g_fence, slot.fenceVal);

            backBuf->Release();
            sc->Release();

            QueryPerformanceCounter(&q1);
            static const double kInvQpfMs = []() {
                LARGE_INTEGER f{};
                QueryPerformanceFrequency(&f);
                return f.QuadPart ? (1000.0 / static_cast<double>(f.QuadPart)) : 0.0;
            }();
            const float ms = static_cast<float>((q1.QuadPart - q0.QuadPart) * kInvQpfMs);
            g_lastOverlayMs.store(ms, std::memory_order_relaxed);
        }

        HRESULT STDMETHODCALLTYPE HookPresent(IDXGISwapChain* sc, UINT sync, UINT flags)
        {
            g_inHook.fetch_add(1, std::memory_order_acquire);
            if (tl_presentDepth++ == 0 && !(flags & DXGI_PRESENT_TEST))
                RenderOverlay(sc);
            const HRESULT hr = g_origPresent(sc, sync, flags);
            --tl_presentDepth;
            g_inHook.fetch_sub(1, std::memory_order_release);
            return hr;
        }

        HRESULT STDMETHODCALLTYPE HookPresent1(IDXGISwapChain1* sc, UINT sync, UINT flags, const DXGI_PRESENT_PARAMETERS* params)
        {
            g_inHook.fetch_add(1, std::memory_order_acquire);
            if (tl_presentDepth++ == 0 && !(flags & DXGI_PRESENT_TEST))
                RenderOverlay(sc);
            const HRESULT hr = g_origPresent1(sc, sync, flags, params);
            --tl_presentDepth;
            g_inHook.fetch_sub(1, std::memory_order_release);
            return hr;
        }

        HRESULT STDMETHODCALLTYPE HookResize(IDXGISwapChain* sc, UINT cnt, UINT w, UINT h, DXGI_FORMAT fmt, UINT flags)
        {
            g_inHook.fetch_add(1, std::memory_order_acquire);
            {
                std::lock_guard<std::mutex> lock(g_renderMutex);
                WaitAllGpu();
                g_cachedDescValid = false;
                std::memset(g_cachedRtvPtr, 0, sizeof(g_cachedRtvPtr));
                std::memset(g_cachedRtvFmt, 0, sizeof(g_cachedRtvFmt));
            }
            const HRESULT hr = g_origResize(sc, cnt, w, h, fmt, flags);
            g_inHook.fetch_sub(1, std::memory_order_release);
            return hr;
        }

        HRESULT STDMETHODCALLTYPE HookResize1(IDXGISwapChain3* sc, UINT cnt, UINT w, UINT h, DXGI_FORMAT fmt, UINT flags,
            const UINT* nodeMasks, IUnknown* const* queues)
        {
            g_inHook.fetch_add(1, std::memory_order_acquire);
            {
                std::lock_guard<std::mutex> lock(g_renderMutex);
                WaitAllGpu();
                g_cachedDescValid = false;
                g_queueBound.store(false, std::memory_order_release);
                std::memset(g_cachedRtvPtr, 0, sizeof(g_cachedRtvPtr));
                std::memset(g_cachedRtvFmt, 0, sizeof(g_cachedRtvFmt));
            }
            const HRESULT hr = g_origResize1(sc, cnt, w, h, fmt, flags, nodeMasks, queues);
            g_inHook.fetch_sub(1, std::memory_order_release);
            return hr;
        }

        void STDMETHODCALLTYPE HookExecLists(ID3D12CommandQueue* q, UINT cnt, ID3D12CommandList* const* lists)
        {
            g_inHook.fetch_add(1, std::memory_order_acquire);
            if (!g_queueBound.load(std::memory_order_acquire) && q && q->GetDesc().Type == D3D12_COMMAND_LIST_TYPE_DIRECT)
            {
                std::lock_guard<std::mutex> ql(g_queueCacheMutex);
                UINT pos = g_seenQueueCount;
                for (UINT i = 0; i < g_seenQueueCount; ++i)
                {
                    if (g_seenQueues[i] == q) { pos = i; break; }
                }
                if (pos == g_seenQueueCount)
                {
                    if (g_seenQueueCount < kMaxSeenQueues)
                        ++g_seenQueueCount;
                    pos = g_seenQueueCount - 1;
                }
                for (UINT i = pos; i > 0; --i)
                    g_seenQueues[i] = g_seenQueues[i - 1];
                g_seenQueues[0] = q;
            }
            g_origExecLists(q, cnt, lists);
            g_inHook.fetch_sub(1, std::memory_order_release);
        }

        void BridgeRegisterUi(NodFrameCallback cb, void* user)
        {
            if (!cb) return;
            std::lock_guard<std::mutex> lock(g_uiMutex);
            for (const auto& e : g_uiCallbacks)
                if (e.cb == cb) return;
            g_uiCallbacks.push_back({ cb, user });
        }

        void BridgeUnregisterUi(NodFrameCallback cb)
        {
            std::lock_guard<std::mutex> lock(g_uiMutex);
            g_uiCallbacks.erase(
                std::remove_if(g_uiCallbacks.begin(), g_uiCallbacks.end(),
                    [cb](const UiEntry& e) { return e.cb == cb; }),
                g_uiCallbacks.end());
        }

        void BridgeSetMenuOpen(int open)       { win32::SetMenuCaptured(open); }
        void BridgeSetToggleKey(uint32_t vk)   { win32::SetCustomToggleVk(vk); }
        void BridgeGetPerf(float* ms, uint32_t* w, uint32_t* h)
        {
            if (ms) *ms = g_lastOverlayMs.load(std::memory_order_relaxed);
            if (w)  *w  = g_lastW.load(std::memory_order_relaxed);
            if (h)  *h  = g_lastH.load(std::memory_order_relaxed);
        }
        const char* BridgeGetConfigDir(void)   { return win32::ConfigDir(); }

        const NodHostBridge g_hostBridge = {
            1u,
            &BridgeRegisterUi,
            &BridgeUnregisterUi,
            &BridgeSetMenuOpen,
            &BridgeSetToggleKey,
            &BridgeGetPerf,
            &BridgeGetConfigDir
        };

        HANDLE g_wndWatcher = nullptr;
        DWORD WINAPI WndWatcherThread(LPVOID)
        {
            while (g_active.load(std::memory_order_acquire))
            {
                if (HWND h = g_detectedHwnd.load(std::memory_order_acquire))
                    win32::AttachWindow(h);
                Sleep(100);
            }
            return 0;
        }
    }

    bool Initialize()
    {
        if (g_active.load(std::memory_order_acquire))
            return true;

        wchar_t sysDir[MAX_PATH] = {};
        GetSystemDirectoryW(sysDir, MAX_PATH);
        const std::wstring dxgiPath = std::wstring(sysDir) + L"\\dxgi.dll";
        HMODULE sysDxgi = LoadLibraryW(dxgiPath.c_str());
        if (!sysDxgi) sysDxgi = GetModuleHandleW(L"dxgi.dll");
        if (!sysDxgi) return false;

        using CreateFactoryFn = HRESULT(WINAPI*)(UINT, REFIID, void**);
        auto pCreateFactory = reinterpret_cast<CreateFactoryFn>(GetProcAddress(sysDxgi, "CreateDXGIFactory2"));
        if (!pCreateFactory) return false;

        WNDCLASSEXW wc{ sizeof(wc) };
        wc.lpfnWndProc   = DefWindowProcW;
        wc.hInstance     = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"ShviDx12ProbeWnd";
        RegisterClassExW(&wc);
        HWND probeHwnd = CreateWindowExW(0, wc.lpszClassName, L"", WS_OVERLAPPED, 0, 0, 64, 64, nullptr, nullptr, wc.hInstance, nullptr);
        if (!probeHwnd)
        {
            UnregisterClassW(wc.lpszClassName, wc.hInstance);
            return false;
        }

        IDXGIFactory4*      factory = nullptr;
        ID3D12Device*       dev     = nullptr;
        ID3D12CommandQueue* queue   = nullptr;
        IDXGISwapChain1*    sc1     = nullptr;
        IDXGISwapChain3*    sc3     = nullptr;

        bool ok = false;
        if (SUCCEEDED(pCreateFactory(0, IID_PPV_ARGS(&factory))) &&
            SUCCEEDED(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&dev))))
        {
            D3D12_COMMAND_QUEUE_DESC qd{};
            qd.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
            if (SUCCEEDED(dev->CreateCommandQueue(&qd, IID_PPV_ARGS(&queue))))
            {
                DXGI_SWAP_CHAIN_DESC1 sd{};
                sd.Width            = 64;
                sd.Height           = 64;
                sd.Format           = DXGI_FORMAT_R8G8B8A8_UNORM;
                sd.SampleDesc.Count = 1;
                sd.BufferUsage      = DXGI_USAGE_RENDER_TARGET_OUTPUT;
                sd.BufferCount      = 2;
                sd.SwapEffect       = DXGI_SWAP_EFFECT_FLIP_DISCARD;

                if (SUCCEEDED(factory->CreateSwapChainForHwnd(queue, probeHwnd, &sd, nullptr, nullptr, &sc1)) &&
                    SUCCEEDED(sc1->QueryInterface(IID_PPV_ARGS(&sc3))))
                {
                    g_scVtable = *reinterpret_cast<void***>(sc3);
                    g_qVtable  = *reinterpret_cast<void***>(queue);

                    void* tPresent = nullptr;
                    void* tResize  = nullptr;
                    void* tPres1   = nullptr;
                    void* tRes1    = nullptr;
                    void* tExec    = nullptr;

                    const bool okExec = PatchVtableSlot(g_qVtable, 10, reinterpret_cast<void*>(&HookExecLists), &tExec);
                    g_origExecLists   = reinterpret_cast<ExecListsFn>(tExec);

                    const bool okPres = PatchVtableSlot(g_scVtable, 8, reinterpret_cast<void*>(&HookPresent), &tPresent);
                    g_origPresent     = reinterpret_cast<PresentFn>(tPresent);

                    PatchVtableSlot(g_scVtable, 13, reinterpret_cast<void*>(&HookResize), &tResize);
                    g_origResize = reinterpret_cast<ResizeFn>(tResize);

                    if (g_scVtable[22] != tPresent)
                    {
                        g_hookedPresent1 = PatchVtableSlot(g_scVtable, 22, reinterpret_cast<void*>(&HookPresent1), &tPres1);
                        g_origPresent1   = reinterpret_cast<Present1Fn>(tPres1);
                    }
                    if (g_scVtable[39] != tResize)
                    {
                        g_hookedResize1 = PatchVtableSlot(g_scVtable, 39, reinterpret_cast<void*>(&HookResize1), &tRes1);
                        g_origResize1   = reinterpret_cast<Resize1Fn>(tRes1);
                    }

                    ok = (okPres && okExec);
                }
            }
        }

        SafeRelease(sc3);
        SafeRelease(sc1);
        SafeRelease(queue);
        SafeRelease(dev);
        SafeRelease(factory);
        DestroyWindow(probeHwnd);
        UnregisterClassW(wc.lpszClassName, wc.hInstance);

        if (ok)
        {
            g_uiSuspended.store(false, std::memory_order_release);
            g_active.store(true, std::memory_order_release);
            g_wndWatcher = CreateThread(nullptr, 0, &WndWatcherThread, nullptr, 0, nullptr);
            shvi::platform::LogLine("shvi: DX12 overlay hook live");
        }
        else
        {
            Shutdown();
        }
        return ok;
    }

    void Shutdown()
    {
        g_active.store(false, std::memory_order_release);
        if (g_wndWatcher)
        {
            WaitForSingleObject(g_wndWatcher, 500);
            CloseHandle(g_wndWatcher);
            g_wndWatcher = nullptr;
        }

        win32::DetachWindow();

        if (g_scVtable)
        {
            if (g_origPresent)  RestoreVtableSlot(g_scVtable, 8,  reinterpret_cast<void*>(g_origPresent));
            if (g_origResize)   RestoreVtableSlot(g_scVtable, 13, reinterpret_cast<void*>(g_origResize));
            if (g_hookedPresent1 && g_origPresent1) RestoreVtableSlot(g_scVtable, 22, reinterpret_cast<void*>(g_origPresent1));
            if (g_hookedResize1  && g_origResize1)  RestoreVtableSlot(g_scVtable, 39, reinterpret_cast<void*>(g_origResize1));
        }
        if (g_qVtable && g_origExecLists)
            RestoreVtableSlot(g_qVtable, 10, reinterpret_cast<void*>(g_origExecLists));

        g_scVtable = nullptr;
        g_qVtable  = nullptr;
        g_hookedPresent1 = false;
        g_hookedResize1  = false;

        for (int i = 0; i < 100 && g_inHook.load(std::memory_order_acquire) > 0; ++i)
            Sleep(10);

        {
            std::lock_guard<std::mutex> lock(g_renderMutex);
            DestroyGpuResources();
        }
        {
            std::lock_guard<std::mutex> ul(g_uiMutex);
            g_uiCallbacks.clear();
        }
        g_queueBound.store(false, std::memory_order_release);
        {
            std::lock_guard<std::mutex> ql(g_queueCacheMutex);
            g_seenQueueCount = 0;
        }
        g_queue = nullptr;
        g_swapChain = nullptr;
    }

    void SuspendUiCallbacks()
    {
        g_uiSuspended.store(true, std::memory_order_release);
        {
            std::lock_guard<std::mutex> ul(g_uiMutex);
            g_uiCallbacks.clear();
        }
        for (int i = 0; i < 500 && g_inUiCall.load(std::memory_order_acquire) > 0; ++i)
            Sleep(1);
    }

    void ResumeUiCallbacks()
    {
        g_uiSuspended.store(false, std::memory_order_release);
    }

    const NodHostBridge* GetHostBridge()
    {
        return &g_hostBridge;
    }
}
