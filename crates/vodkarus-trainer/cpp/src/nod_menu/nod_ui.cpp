#include "nod_ui.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace nod::ui
{
    namespace
    {
        constexpr float kWinW    = 840.0f;
        constexpr float kWinH    = 580.0f;
        constexpr float kHeader  = 36.0f;
        constexpr float kSidebar = 146.0f;
        constexpr float kCardPad = 10.0f;
        constexpr float kCardHdr = 25.0f;
        constexpr float kCardGap = 8.0f;
        constexpr float kRowH    = 20.0f;
        constexpr float kRowGap  = 4.0f;
        constexpr float kSliderH = 30.0f;
        constexpr float kFont    = 13.0f;
        constexpr float kSmall   = 12.0f;
        constexpr int   kPopMax  = 12;

        bool In(float px, float py, float x, float y, float w, float h)
        {
            return px >= x && px <= (x + w) && py >= y && py <= (y + h);
        }

        float S(const Context& ctx, float px) { return std::floor(px * ctx.scale + 0.5f); }
        float Sf(const Context& ctx, float px) { return px * ctx.scale; }

        float Lerp(float a, float b, float t) { return a + (b - a) * std::clamp(t, 0.0f, 1.0f); }

        NodColor Mix(NodColor a, NodColor b, float t)
        {
            t = std::clamp(t, 0.0f, 1.0f);
            return { Lerp(a.r, b.r, t), Lerp(a.g, b.g, t), Lerp(a.b, b.b, t), Lerp(a.a, b.a, t) };
        }

        NodColor Alpha(NodColor c, float a) { c.a *= std::clamp(a, 0.0f, 1.0f); return c; }

        // Every colour fades with the menu.
        NodColor F(const Context& ctx, NodColor c) { c.a *= ctx.alpha; return c; }

        void Fill(Context& ctx, float x, float y, float w, float h, NodColor c, float r = 0.0f)
        {
            ctx.draw->fillRect(ctx.draw->user, x, y, w, h, F(ctx, c), r);
        }
        void Stroke(Context& ctx, float x, float y, float w, float h, NodColor c, float r = 0.0f)
        {
            ctx.draw->strokeRect(ctx.draw->user, x, y, w, h, F(ctx, c), 1.0f, r);
        }
        void Circle(Context& ctx, float cx, float cy, float rad, NodColor c)
        {
            ctx.draw->fillRect(ctx.draw->user, cx - rad, cy - rad, rad * 2.0f, rad * 2.0f, F(ctx, c), rad);
        }
        void LineSeg(Context& ctx, float x0, float y0, float x1, float y1, float t, NodColor c)
        {
            if (ctx.draw->drawLine) ctx.draw->drawLine(ctx.draw->user, x0, y0, x1, y1, t, F(ctx, c));
        }
        float TW(Context& ctx, float size, const char* s)
        {
            return (s && s[0]) ? ctx.draw->measureText(ctx.draw->user, Sf(ctx, size), s) : 0.0f;
        }
        // Text vertically centred on cy.
        void TextC(Context& ctx, float x, float cy, float size, NodColor c, const char* s)
        {
            if (!s || !s[0]) return;
            const float px = Sf(ctx, size);
            ctx.draw->drawText(ctx.draw->user, x, cy - px * 0.68f, px, F(ctx, c), s);
        }

        // Cut a label to fit, with an ellipsis.
        const char* Fit(Context& ctx, float size, const char* s, float avail, char* buf, size_t cap)
        {
            if (!s) return "";
            if (TW(ctx, size, s) <= avail) return s;
            std::snprintf(buf, cap, "%s", s);
            size_t n = std::strlen(buf);
            while (n > 1)
            {
                buf[--n] = '\0';
                char tmp[256];
                std::snprintf(tmp, sizeof(tmp), "%s...", buf);
                if (TW(ctx, size, tmp) <= avail)
                {
                    std::snprintf(buf, cap, "%s", tmp);
                    return buf;
                }
            }
            return buf;
        }

        // Tooltips stay short: the first six words.
        void ShortHint(const char* s, char* buf, size_t cap)
        {
            int words = 0;
            size_t o = 0;
            bool inWord = false;
            for (const char* p = s; *p && o + 1 < cap; ++p)
            {
                const bool space = (*p == ' ');
                if (!space && !inWord && ++words > 6) break;
                inWord = !space;
                buf[o++] = *p;
            }
            while (o > 0 && (buf[o - 1] == ' ' || buf[o - 1] == ',' || buf[o - 1] == '.')) --o;
            buf[o] = '\0';
        }

        void Chevron(Context& ctx, float cx, float cy, float s, NodColor c)
        {
            LineSeg(ctx, cx - s, cy - s * 0.5f, cx, cy + s * 0.5f, 1.5f, c);
            LineSeg(ctx, cx, cy + s * 0.5f, cx + s, cy - s * 0.5f, 1.5f, c);
        }

        void Field(Context& ctx, float x, float y, float w, float h, float hov, bool on)
        {
            Fill(ctx, x, y, w, h, ctx.pal.ctrl, ctx.pal.rCtl);
            Stroke(ctx, x, y, w, h, on ? ctx.pal.accent : Mix(ctx.pal.line, ctx.pal.line2, hov), ctx.pal.rCtl);
        }

        void PopBox(Context& ctx, float x, float y, float w, float h)
        {
            Fill(ctx, x + 2.0f, y + 3.0f, w, h, ctx.pal.shadow, ctx.pal.rCard);
            Fill(ctx, x, y, w, h, ctx.pal.ctrl, ctx.pal.rCard);
            Stroke(ctx, x, y, w, h, ctx.pal.line2, ctx.pal.rCard);
        }

        void SwitchTab(Context& ctx, int newTab)
        {
            const int maxIdx = Context::kMaxTabs - 1;
            const int oldIdx = std::clamp(ctx.activeTab, 0, maxIdx);
            ctx.tabFocusRow[oldIdx]     = ctx.focusRow;
            ctx.tabPrevRowCount[oldIdx] = ctx.prevRowCount;
            ctx.tabScrollY[oldIdx]      = ctx.scrollTo;
            ctx.tabContentH[oldIdx]     = ctx.contentH;

            ctx.activeTab = newTab;
            const int curIdx = std::clamp(ctx.activeTab, 0, maxIdx);
            ctx.focusRow     = ctx.tabFocusRow[curIdx];
            ctx.prevRowCount = ctx.tabPrevRowCount[curIdx];
            ctx.scrollY      = ctx.tabScrollY[curIdx];
            ctx.scrollTo     = ctx.scrollY;
            ctx.contentH     = ctx.tabContentH[curIdx];
            ctx.activeSliderRow = -1;
            ctx.popupRow = -1;
            std::memset(ctx.rowAnim, 0, sizeof(ctx.rowAnim));
            std::memset(ctx.rowHover, 0, sizeof(ctx.rowHover));
        }

        void RecordHint(Context& ctx, bool focused, bool hovered, const char* hint)
        {
            if (!hint || !hint[0]) return;
            if (focused) ctx.activeHint = hint;
            if (hovered) ctx.hoverHint  = hint;
        }

        float MaxScroll(const Context& ctx)
        {
            return (std::max)(0.0f, ctx.contentH - ctx.bodyH);
        }

        struct Row
        {
            int   idx;
            float x, y, w, h;
            bool  visible, focused, hovered, clicked;
        };

        // Places the next row in the current card. Rows outside a card get an untitled one.
        Row AllocRow(Context& ctx, float height)
        {
            if (!ctx.inCard) BeginCard(ctx, "");

            Row r{};
            const float pad = S(ctx, kCardPad);
            r.idx = ctx.rowCounter++;
            r.x = ctx.colX[ctx.cardCol] + pad;
            r.w = ctx.colW - pad * 2.0f;
            r.h = S(ctx, height);
            r.y = ctx.cursorY;
            ctx.cursorY += r.h + S(ctx, kRowGap);

            r.visible = (r.y + r.h >= ctx.bodyY) && (r.y <= ctx.bodyY + ctx.bodyH);
            const NodInput& in = *ctx.input;
            const bool inBody = !ctx.dragging && !ctx.pointerBlocked && in.hasPointer &&
                In(in.mouseX, in.mouseY, ctx.bodyX, ctx.bodyY, ctx.bodyW, ctx.bodyH);
            r.hovered = r.visible && inBody && In(in.mouseX, in.mouseY, r.x - 6.0f, r.y, r.w + 12.0f, r.h);
            if (r.hovered && in.mousePressed)
                ctx.focusRow = r.idx;
            r.focused = (ctx.focusRow == r.idx);
            r.clicked = r.hovered && in.mousePressed && !ctx.clickTaken;
            if (r.clicked) ctx.clickTaken = true;

            if (r.idx < Context::kMaxRows)
                ctx.rowHover[r.idx] = Lerp(ctx.rowHover[r.idx], r.hovered ? 1.0f : 0.0f, in.dt * 12.0f);

            if (r.focused && ctx.jumpFocus)
            {
                const float top = r.y + ctx.scrollY;
                ctx.scrollTo = std::clamp(top - ctx.bodyY - S(ctx, kCardHdr) - S(ctx, 4.0f), 0.0f, MaxScroll(ctx));
                ctx.jumpFocus = false;
            }

            // Keyboard / pad navigation keeps the focused row on screen.
            if (r.focused && (in.navUp || in.navDown))
            {
                const float margin = S(ctx, 24.0f);
                const float maxS = MaxScroll(ctx);
                const float top = r.y + ctx.scrollY;
                if (r.idx == 0) ctx.scrollTo = 0.0f;
                else if (ctx.prevRowCount > 0 && r.idx == ctx.prevRowCount - 1) ctx.scrollTo = maxS;
                else if (r.y < ctx.bodyY + margin) ctx.scrollTo = (std::max)(0.0f, top - ctx.bodyY - margin);
                else if (r.y + r.h > ctx.bodyY + ctx.bodyH - margin)
                    ctx.scrollTo = (std::min)(maxS, top + r.h - (ctx.bodyY + ctx.bodyH - margin));
            }

            if (r.visible && r.focused && ctx.keyboardNav)
            {
                Fill(ctx, r.x - S(ctx, 5.0f), r.y - S(ctx, 1.0f), r.w + S(ctx, 10.0f), r.h + S(ctx, 2.0f), ctx.pal.hover, ctx.pal.rCtl);
                Fill(ctx, r.x - S(ctx, 5.0f), r.y + S(ctx, 4.0f), S(ctx, 2.0f), r.h - S(ctx, 8.0f), ctx.pal.accent, 1.0f);
            }
            return r;
        }

        float Hov(const Context& ctx, const Row& r)
        {
            return r.idx < Context::kMaxRows ? ctx.rowHover[r.idx] : (r.hovered ? 1.0f : 0.0f);
        }

        float& Anim(Context& ctx, const Row& r)
        {
            static float spare = 0.0f;
            return r.idx < Context::kMaxRows ? ctx.rowAnim[r.idx] : spare;
        }

        void DrawTabIcon(Context& ctx, const NodSprite& icon, float cx, float cy, NodColor c)
        {
            const float sz = S(ctx, 14.0f);
            if (ctx.draw->drawIcon && icon.iconId != NOD_ICON_NONE)
                ctx.draw->drawIcon(ctx.draw->user, icon, cx - sz * 0.5f, cy - sz * 0.5f, sz, F(ctx, c));
            else
                Fill(ctx, cx - S(ctx, 3.0f), cy - S(ctx, 3.0f), S(ctx, 6.0f), S(ctx, 6.0f), c, S(ctx, 3.0f));
        }
    }

    void Context::Notify(const char* text, float seconds)
    {
        if (!text) return;
        std::snprintf(statusToast, sizeof(statusToast), "%s", text);
        toastTimer = seconds;
    }

    bool BeginFrame(Context& ctx, const NodDrawApi* draw, const NodInput* input,
                    const char* title, const char* subtitle,
                    const TabDef* tabs, int tabCount,
                    const char* rightBadge)
    {
        ctx.draw  = draw;
        ctx.input = input;
        if (!draw || !input)
            return false;

        if (ctx.toastTimer > 0.0f)
            ctx.toastTimer = (std::max)(0.0f, ctx.toastTimer - input->dt);

        if (input->toggleMenu)
        {
            ctx.open = !ctx.open;
            ctx.activeSliderRow = -1;
            ctx.dragging = false;
            ctx.popupRow = -1;
            ctx.alpha = 0.0f;
        }
        if (!ctx.open)
            return false;

        if (input->navBack)
        {
            if (ctx.popupRow >= 0)
                ctx.popupRow = -1;
            else
            {
                ctx.open = false;
                ctx.activeSliderRow = -1;
                ctx.dragging = false;
                return false;
            }
        }

        ctx.brand    = (title && title[0]) ? title : "ICARUS";
        ctx.subtitle = (subtitle && subtitle[0]) ? subtitle : "GTA VI";
        ctx.badge    = rightBadge;
        ctx.alpha    = Lerp(ctx.alpha, 1.0f, input->dt * 14.0f);
        if (ctx.alpha > 0.98f) ctx.alpha = 1.0f;

        const bool nav = input->navUp || input->navDown || input->navLeft || input->navRight || input->navAccept;
        if (nav) ctx.keyboardNav = true;
        if (input->hasPointer && (std::fabs(input->mouseX - ctx.lastMouseX) > 2.0f || std::fabs(input->mouseY - ctx.lastMouseY) > 2.0f || input->mousePressed))
            ctx.keyboardNav = false;
        ctx.lastMouseX = input->mouseX;
        ctx.lastMouseY = input->mouseY;

        ctx.tabCount = std::clamp(tabCount, 1, Context::kMaxTabs);
        if (input->tabPrev) SwitchTab(ctx, (ctx.activeTab - 1 + ctx.tabCount) % ctx.tabCount);
        if (input->tabNext) SwitchTab(ctx, (ctx.activeTab + 1) % ctx.tabCount);
        ctx.activeTab = std::clamp(ctx.activeTab, 0, ctx.tabCount - 1);

        if (ctx.prevRowCount > 0 && ctx.popupRow < 0)
        {
            if (input->navUp)   ctx.focusRow = (ctx.focusRow - 1 + ctx.prevRowCount) % ctx.prevRowCount;
            if (input->navDown) ctx.focusRow = (ctx.focusRow + 1) % ctx.prevRowCount;
            ctx.focusRow = std::clamp(ctx.focusRow, 0, ctx.prevRowCount - 1);
        }
        else if (ctx.prevRowCount <= 0)
        {
            ctx.focusRow = 0;
        }

        // Right stick left / right: jump to the previous / next card of the tab.
        if ((input->cardPrev || input->cardNext) && ctx.popupRow < 0 && ctx.prevCardCount > 0 && ctx.prevRowCount > 0)
        {
            int cur = 0;
            for (int c = 0; c < ctx.prevCardCount; ++c)
                if (ctx.prevCardStart[c] <= ctx.focusRow) cur = c;
            const int n = ctx.prevCardCount;
            const int next = input->cardNext ? (cur + 1) % n : (cur - 1 + n) % n;
            ctx.focusRow = std::clamp(ctx.prevCardStart[next], 0, ctx.prevRowCount - 1);
            ctx.keyboardNav = true;
            ctx.jumpFocus = true;
        }

        ctx.scale = std::clamp(input->dpiScale * ctx.userScale, 0.75f, 2.4f);
        ctx.clickTaken = false;
        ctx.pointerBlocked = ctx.popupRow >= 0;
        ctx.popSeen = false;
        ctx.popJustOpened = false;

        const float margin = S(ctx, 12.0f);
        ctx.winW  = (std::min)(S(ctx, kWinW), (std::max)(1.0f, input->screenW - margin * 2.0f));
        ctx.winH  = (std::min)(S(ctx, kWinH), (std::max)(1.0f, input->screenH - margin * 2.0f));
        ctx.railW = (std::min)(S(ctx, kSidebar), ctx.winW * 0.3f);
        const float hdr = S(ctx, kHeader);

        const float maxX = (std::max)(margin, input->screenW - ctx.winW - margin);
        const float maxY = (std::max)(margin, input->screenH - ctx.winH - margin);
        ctx.posNormX = std::clamp(ctx.posNormX, 0.0f, 1.0f);
        ctx.posNormY = std::clamp(ctx.posNormY, 0.0f, 1.0f);
        float curX = margin + ctx.posNormX * (maxX - margin);
        float curY = margin + ctx.posNormY * (maxY - margin);

        // Drag by the header (the key hint on the right stays clickable).
        if (input->hasPointer && input->mousePressed && ctx.popupRow < 0 &&
            In(input->mouseX, input->mouseY, curX, curY, ctx.winW - S(ctx, 130.0f), hdr))
        {
            ctx.dragging = true;
            ctx.dragOffX = input->mouseX - curX;
            ctx.dragOffY = input->mouseY - curY;
            ctx.clickTaken = true;
        }
        if (ctx.dragging)
        {
            if (input->mouseDown)
            {
                curX = std::clamp(input->mouseX - ctx.dragOffX, margin, maxX);
                curY = std::clamp(input->mouseY - ctx.dragOffY, margin, maxY);
                ctx.posNormX = (maxX > margin) ? std::clamp((curX - margin) / (maxX - margin), 0.0f, 1.0f) : 0.5f;
                ctx.posNormY = (maxY > margin) ? std::clamp((curY - margin) / (maxY - margin), 0.0f, 1.0f) : 0.5f;
            }
            else
                ctx.dragging = false;
        }
        ctx.winX = std::floor(std::clamp(curX, margin, maxX) + 0.5f);
        ctx.winY = std::floor(std::clamp(curY, margin, maxY) + 0.5f);

        const float x = ctx.winX, y = ctx.winY, W = ctx.winW, H = ctx.winH, sbw = ctx.railW;
        const IcarusPalette& P = ctx.pal;

        // Window, sidebar, hairlines.
        Fill(ctx, x + S(ctx, 3.0f), y + S(ctx, 5.0f), W, H, P.shadow, P.rWin);
        Fill(ctx, x, y, W, H, P.base, P.rWin);
        Fill(ctx, x, y, sbw, H, P.side, P.rWin);
        Fill(ctx, x + sbw - P.rWin, y, P.rWin, H, P.side);
        Fill(ctx, x + sbw, y + 1.0f, 1.0f, H - 2.0f, P.line);
        Fill(ctx, x + sbw + 1.0f, y + hdr, W - sbw - 2.0f, 1.0f, P.line);
        Fill(ctx, x + 1.0f, y + hdr, sbw - 1.0f, 1.0f, P.line);
        Stroke(ctx, x, y, W, H, P.line, P.rWin);

        // Brand: ICARUS in the accent, build in low text.
        const float hcy = y + hdr * 0.5f;
        TextC(ctx, x + S(ctx, 12.0f), hcy, kFont, P.accent, ctx.brand);
        TextC(ctx, x + S(ctx, 12.0f) + TW(ctx, kFont, ctx.brand) + S(ctx, 5.0f), hcy, kFont, P.lo, ctx.subtitle);

        // Sidebar tabs.
        float ty = y + hdr + S(ctx, 6.0f);
        const float tbx = x + S(ctx, 6.0f), tbw = sbw - S(ctx, 12.0f), tbh = S(ctx, 26.0f);
        for (int i = 0; i < ctx.tabCount; ++i)
        {
            const bool sel = (i == ctx.activeTab);
            const bool hov = input->hasPointer && ctx.popupRow < 0 && !ctx.dragging && In(input->mouseX, input->mouseY, tbx, ty, tbw, tbh);
            ctx.tabHover[i] = Lerp(ctx.tabHover[i], hov ? 1.0f : 0.0f, input->dt * 14.0f);
            if (hov && input->mousePressed && !ctx.clickTaken)
            {
                ctx.clickTaken = true;
                if (!sel) SwitchTab(ctx, i);
            }
            const bool nowSel = (i == ctx.activeTab);
            if (nowSel)
            {
                Fill(ctx, tbx, ty, tbw, tbh, P.hover, P.rCtl);
                Fill(ctx, tbx, ty + S(ctx, 6.0f), S(ctx, 2.0f), tbh - S(ctx, 12.0f), P.accent, 1.0f);
            }
            else if (ctx.tabHover[i] > 0.01f)
                Fill(ctx, tbx, ty, tbw, tbh, Alpha(P.ctrl, ctx.tabHover[i]), P.rCtl);

            const float icy = ty + tbh * 0.5f;
            DrawTabIcon(ctx, tabs[i].icon, tbx + S(ctx, 17.0f), icy, nowSel ? P.accent : Mix(P.lo, P.hi, ctx.tabHover[i]));
            TextC(ctx, tbx + S(ctx, 34.0f), icy, kFont, nowSel ? P.hi : Mix(P.mid, P.hi, ctx.tabHover[i]), tabs[i].label);
            ty += tbh + S(ctx, 1.0f);
        }

        // Sidebar footer: build and credit.
        const float fy = y + H - S(ctx, 38.0f);
        Fill(ctx, x + 1.0f, fy, sbw - 1.0f, 1.0f, P.line);
        TextC(ctx, x + S(ctx, 12.0f), fy + S(ctx, 12.0f), kFont, P.hi, "Vodkarus");
        Circle(ctx, x + S(ctx, 15.0f), fy + S(ctx, 27.0f), Sf(ctx, 2.5f), P.accent);
        if (rightBadge && rightBadge[0])
            TextC(ctx, x + S(ctx, 23.0f), fy + S(ctx, 27.0f), kSmall, P.lo, rightBadge);

        // Header: tab name, then the close key on the right.
        TextC(ctx, x + sbw + S(ctx, 12.0f), hcy, kFont, P.hi, tabs[ctx.activeTab].label);
        {
            const char* kl = "to close";
            const char* kn = "INS";
            const float klx = x + W - S(ctx, 12.0f) - TW(ctx, kFont, kl);
            TextC(ctx, klx, hcy, kFont, P.lo, kl);
            const float kw = TW(ctx, kFont, kn) + S(ctx, 10.0f), kh = S(ctx, 16.0f);
            const float kx = klx - S(ctx, 6.0f) - kw;
            Fill(ctx, kx, hcy - kh * 0.5f, kw, kh, P.ctrl, P.rCtl);
            Stroke(ctx, kx, hcy - kh * 0.5f, kw, kh, P.line, P.rCtl);
            TextC(ctx, kx + S(ctx, 5.0f), hcy, kFont, P.mid, kn);
        }

        // Body: two card columns, one scroll.
        ctx.bodyX = x + sbw + S(ctx, 12.0f);
        ctx.bodyY = y + hdr + S(ctx, 10.0f);
        ctx.bodyW = W - sbw - S(ctx, 30.0f);
        ctx.bodyH = H - hdr - S(ctx, 20.0f);

        if (ctx.popupRow < 0 && input->mouseWheel != 0.0f && In(input->mouseX, input->mouseY, ctx.bodyX, ctx.bodyY, ctx.bodyW + S(ctx, 10.0f), ctx.bodyH))
            ctx.scrollTo -= (input->mouseWheel > 0.0f ? 1.0f : -1.0f) * S(ctx, 40.0f) * (std::max)(1.0f, std::fabs(input->mouseWheel));
        ctx.scrollTo = std::clamp(ctx.scrollTo, 0.0f, MaxScroll(ctx));
        ctx.scrollY  = Lerp(ctx.scrollY, ctx.scrollTo, input->dt * 14.0f);
        if (std::fabs(ctx.scrollY - ctx.scrollTo) < 0.5f) ctx.scrollY = ctx.scrollTo;

        const float gap = S(ctx, kCardGap);
        ctx.colW = std::floor((ctx.bodyW - gap) * 0.5f);
        ctx.colX[0] = ctx.bodyX;
        ctx.colX[1] = ctx.bodyX + ctx.colW + gap;
        ctx.colY[0] = ctx.colY[1] = ctx.bodyY - ctx.scrollY;
        ctx.cursorY    = ctx.bodyY - ctx.scrollY;
        ctx.rowCounter = 0;
        ctx.cardIndex  = 0;
        ctx.inCard     = false;
        ctx.activeHint = nullptr;
        ctx.hoverHint  = nullptr;

        draw->pushClip(draw->user, ctx.bodyX - 2.0f, ctx.bodyY, ctx.bodyW + 4.0f, ctx.bodyH);
        return true;
    }

    void EndFrame(Context& ctx)
    {
        if (ctx.inCard) EndCard(ctx);
        const NodInput& in = *ctx.input;
        const IcarusPalette& P = ctx.pal;

        const float top = ctx.bodyY - ctx.scrollY;
        ctx.contentH = (std::max)(ctx.colY[0], ctx.colY[1]) - top - S(ctx, kCardGap);
        if (ctx.contentH < 0.0f) ctx.contentH = 0.0f;
        ctx.prevRowCount = ctx.rowCounter;
        ctx.prevCardCount = (std::min)(ctx.cardIndex, Context::kMaxCards);
        for (int c = 0; c < ctx.prevCardCount; ++c) ctx.prevCardStart[c] = ctx.cardStart[c];
        ctx.jumpFocus = false;
        const int curIdx = std::clamp(ctx.activeTab, 0, Context::kMaxTabs - 1);
        ctx.tabFocusRow[curIdx]     = ctx.focusRow;
        ctx.tabPrevRowCount[curIdx] = ctx.prevRowCount;
        ctx.tabScrollY[curIdx]      = ctx.scrollTo;
        ctx.tabContentH[curIdx]     = ctx.contentH;
        ctx.draw->popClip(ctx.draw->user);

        // Scrollbar.
        const float maxS = MaxScroll(ctx);
        if (maxS > 0.0f)
        {
            const float thh = (std::max)(S(ctx, 24.0f), ctx.bodyH * ctx.bodyH / (ctx.contentH + 1.0f));
            const float tyy = ctx.bodyY + (ctx.bodyH - thh) * std::clamp(ctx.scrollY / maxS, 0.0f, 1.0f);
            const bool over = in.hasPointer && In(in.mouseX, in.mouseY, ctx.bodyX, ctx.bodyY, ctx.bodyW + S(ctx, 10.0f), ctx.bodyH);
            Fill(ctx, ctx.bodyX + ctx.bodyW + S(ctx, 4.0f), tyy, S(ctx, 3.0f), thh, over ? P.lo : P.line2, Sf(ctx, 1.5f));
        }

        // Dropdown of the open Choice row.
        if (ctx.popupRow >= 0 && !ctx.popSeen)
            ctx.popupRow = -1;
        if (ctx.popupRow >= 0 && ctx.popItems && ctx.popCount > 0)
        {
            const float ih = S(ctx, 20.0f);
            const int shown = (std::min)(ctx.popCount, kPopMax);
            ctx.popH = shown * ih + S(ctx, 6.0f);
            if (ctx.popY + ctx.popH > in.screenH - S(ctx, 6.0f))
                ctx.popY = (std::max)(S(ctx, 6.0f), ctx.popY - ctx.popH - S(ctx, 26.0f));
            static int s_first = 0;
            static int s_forRow = -1;
            if (s_forRow != ctx.popupRow)
            {
                s_forRow = ctx.popupRow;
                s_first = std::clamp(ctx.popIndex - shown / 2, 0, (std::max)(0, ctx.popCount - shown));
            }
            const bool over = In(in.mouseX, in.mouseY, ctx.popX, ctx.popY, ctx.popW, ctx.popH);
            if (over && in.mouseWheel != 0.0f)
                s_first = std::clamp(s_first - (in.mouseWheel > 0.0f ? 1 : -1), 0, (std::max)(0, ctx.popCount - shown));

            PopBox(ctx, ctx.popX, ctx.popY, ctx.popW, ctx.popH);
            ctx.draw->pushClip(ctx.draw->user, ctx.popX, ctx.popY, ctx.popW, ctx.popH);
            for (int k = 0; k < shown; ++k)
            {
                const int i = s_first + k;
                if (i >= ctx.popCount) break;
                const float iy = ctx.popY + S(ctx, 3.0f) + k * ih;
                const bool ih_ = In(in.mouseX, in.mouseY, ctx.popX, iy, ctx.popW, ih);
                if (ih_) Fill(ctx, ctx.popX + S(ctx, 3.0f), iy, ctx.popW - S(ctx, 6.0f), ih, P.hover, P.rCtl);
                const bool selI = (i == ctx.popIndex);
                char buf[160];
                const char* txt = Fit(ctx, kFont, ctx.popItems[i] ? ctx.popItems[i] : "", ctx.popW - S(ctx, 30.0f), buf, sizeof(buf));
                TextC(ctx, ctx.popX + S(ctx, 10.0f), iy + ih * 0.5f, kFont, selI ? P.accent : (ih_ ? P.hi : P.mid), txt);
                if (selI)
                {
                    const float cx = ctx.popX + ctx.popW - S(ctx, 14.0f), cy = iy + ih * 0.5f, s = Sf(ctx, 3.5f);
                    LineSeg(ctx, cx - s, cy, cx - s * 0.35f, cy + s * 0.6f, 1.6f, P.accent);
                    LineSeg(ctx, cx - s * 0.35f, cy + s * 0.6f, cx + s, cy - s * 0.6f, 1.6f, P.accent);
                }
                if (ih_ && in.mousePressed)
                    ctx.popupPick = i;
            }
            ctx.draw->popClip(ctx.draw->user);
            if (ctx.popCount > shown)
            {
                const float th = ctx.popH * shown / static_cast<float>(ctx.popCount);
                const float tyy = ctx.popY + (ctx.popH - th) * (s_first / static_cast<float>(ctx.popCount - shown));
                Fill(ctx, ctx.popX + ctx.popW - S(ctx, 4.0f), tyy, S(ctx, 2.0f), th, P.lo, 1.0f);
            }
            if (in.mousePressed && !over && !ctx.popJustOpened)
                ctx.popupRow = -1;
        }

        // Tooltip under the cursor after a short hover.
        if (ctx.hoverHint && ctx.hoverHint == ctx.lastHoverHint)
            ctx.hintTimer += in.dt;
        else
            ctx.hintTimer = 0.0f;
        ctx.lastHoverHint = ctx.hoverHint;
        if (ctx.hoverHint && ctx.hintTimer > 0.45f && ctx.popupRow < 0 && !ctx.keyboardNav)
        {
            char tip[96];
            ShortHint(ctx.hoverHint, tip, sizeof(tip));
            const float tw = TW(ctx, kSmall, tip) + S(ctx, 16.0f), th = S(ctx, 22.0f);
            float tx = in.mouseX + S(ctx, 14.0f), ty = in.mouseY + S(ctx, 18.0f);
            if (tx + tw > in.screenW - 4.0f) tx = in.screenW - tw - 4.0f;
            if (ty + th > in.screenH - 4.0f) ty = in.mouseY - th - S(ctx, 6.0f);
            PopBox(ctx, tx, ty, tw, th);
            TextC(ctx, tx + S(ctx, 8.0f), ty + th * 0.5f, kSmall, P.hi, tip);
        }

        // Toast, bottom right of the window.
        if (ctx.toastTimer > 0.0f && ctx.statusToast[0])
        {
            const float fade = std::clamp(ctx.toastTimer / 0.3f, 0.0f, 1.0f);
            const float saved = ctx.alpha;
            ctx.alpha *= fade;
            const float tw = TW(ctx, kFont, ctx.statusToast) + S(ctx, 26.0f), th = S(ctx, 28.0f);
            const float tx = ctx.winX + ctx.winW - tw - S(ctx, 14.0f), ty = ctx.winY + ctx.winH - th - S(ctx, 12.0f);
            PopBox(ctx, tx, ty, tw, th);
            Fill(ctx, tx + S(ctx, 6.0f), ty + S(ctx, 7.0f), S(ctx, 2.0f), th - S(ctx, 14.0f), P.accent, 1.0f);
            TextC(ctx, tx + S(ctx, 15.0f), ty + th * 0.5f, kFont, P.hi, ctx.statusToast);
            ctx.alpha = saved;
        }

        if (in.mouseReleased || !in.mouseDown)
            ctx.activeSliderRow = -1;
    }

    void BeginCard(Context& ctx, const char* title, NodSprite)
    {
        if (ctx.inCard) EndCard(ctx);
        ctx.inCard = true;

        // Shortest column first; the height drawn is last frame's.
        ctx.cardCol = ctx.colY[0] <= ctx.colY[1] + 1.0f ? 0 : 1;
        const float gx = ctx.colX[ctx.cardCol], gy = ctx.colY[ctx.cardCol], gw = ctx.colW;
        const int tab = std::clamp(ctx.activeTab, 0, Context::kMaxTabs - 1);
        const int ci  = std::clamp(ctx.cardIndex, 0, Context::kMaxCards - 1);
        const float gh = ctx.cardH[tab][ci];
        ctx.cardTopY = gy;
        ctx.cardStart[ci] = ctx.rowCounter;

        if (gh > 0.0f && gy + gh >= ctx.bodyY && gy <= ctx.bodyY + ctx.bodyH)
        {
            Fill(ctx, gx, gy, gw, gh, ctx.pal.card, ctx.pal.rCard);
            Stroke(ctx, gx, gy, gw, gh, ctx.pal.line, ctx.pal.rCard);
            if (title && title[0])
            {
                char up[128];
                size_t n = 0;
                for (const char* p = title; *p && n + 1 < sizeof(up); ++p)
                    up[n++] = static_cast<char>(std::toupper(static_cast<unsigned char>(*p)));
                up[n] = '\0';
                const float pad = S(ctx, kCardPad);
                TextC(ctx, gx + pad, gy + S(ctx, 12.5f), kSmall, ctx.pal.lo, up);
                // Grip dots, as on Icarus cards.
                const float gd = S(ctx, 2.0f), gs = S(ctx, 4.0f);
                const float gx0 = gx + gw - pad - gd - gs, gy0 = gy + S(ctx, 12.0f) - gs - gd * 0.5f;
                for (int a = 0; a < 3; ++a)
                    for (int b = 0; b < 2; ++b)
                        Fill(ctx, gx0 + b * gs, gy0 + a * gs, gd, gd, ctx.pal.line2);
            }
        }
        ctx.cursorY = gy + ((title && title[0]) ? S(ctx, kCardHdr) : S(ctx, 10.0f));
    }

    void EndCard(Context& ctx)
    {
        if (!ctx.inCard) return;
        ctx.inCard = false;
        const float h = (ctx.cursorY - S(ctx, kRowGap)) - ctx.cardTopY + S(ctx, 8.0f);
        const int tab = std::clamp(ctx.activeTab, 0, Context::kMaxTabs - 1);
        const int ci  = std::clamp(ctx.cardIndex, 0, Context::kMaxCards - 1);
        ctx.cardH[tab][ci] = h;
        ctx.colY[ctx.cardCol] = ctx.cardTopY + h + S(ctx, kCardGap);
        ++ctx.cardIndex;
    }

    bool Toggle(Context& ctx, const char* label, bool& value, const char* hint)
    {
        const Row r = AllocRow(ctx, kRowH);
        RecordHint(ctx, r.focused, r.hovered, hint);
        const NodInput& in = *ctx.input;

        bool changed = false;
        if (r.clicked || (r.focused && ctx.popupRow < 0 && (in.navAccept || in.navLeft || in.navRight)))
        {
            value = !value;
            changed = true;
        }
        float& a = Anim(ctx, r);
        a = Lerp(a, value ? 1.0f : 0.0f, in.dt * 14.0f);

        if (r.visible)
        {
            const IcarusPalette& P = ctx.pal;
            const float hov = Hov(ctx, r);
            const float cy = r.y + r.h * 0.5f;
            const float sw = S(ctx, 22.0f), sh = S(ctx, 12.0f);
            char buf[160];
            TextC(ctx, r.x, cy, kFont, Mix(P.mid, P.hi, std::clamp(a + hov * 0.5f, 0.0f, 1.0f)),
                Fit(ctx, kFont, label, r.w - sw - S(ctx, 10.0f), buf, sizeof(buf)));

            const float sx = r.x + r.w - sw, sy = cy - sh * 0.5f;
            Fill(ctx, sx, sy, sw, sh, P.ctrl, sh * 0.5f);
            Stroke(ctx, sx, sy, sw, sh, Alpha(Mix(P.line, P.line2, hov), 1.0f - a), sh * 0.5f);
            Fill(ctx, sx, sy, sw, sh, Alpha(P.accent, a), sh * 0.5f);
            const float kr = sh * 0.5f - Sf(ctx, 3.0f);
            const float kx = sx + sh * 0.5f + (sw - sh) * a;
            Circle(ctx, kx, cy, kr, Mix(P.mid, P.knob, a));
        }
        return changed;
    }

    bool Button(Context& ctx, const char* label, const char* actionText, const char* hint)
    {
        const Row r = AllocRow(ctx, kRowH);
        RecordHint(ctx, r.focused, r.hovered, hint);
        const NodInput& in = *ctx.input;

        const bool pressed = r.clicked || (r.focused && ctx.popupRow < 0 && in.navAccept);
        float& flash = Anim(ctx, r);
        if (pressed) flash = 1.0f;
        else flash = (std::max)(0.0f, flash - in.dt * 3.0f);

        if (r.visible)
        {
            const IcarusPalette& P = ctx.pal;
            const float hov = Hov(ctx, r);
            const float cy = r.y + r.h * 0.5f;
            const char* btn = (actionText && actionText[0]) ? actionText : "Run";
            const float tw = TW(ctx, kSmall, btn);
            const float bw = (std::max)(S(ctx, 52.0f), tw + S(ctx, 18.0f)), bh = S(ctx, 18.0f);
            const float bx = r.x + r.w - bw, by = cy - bh * 0.5f;
            char buf[160];
            TextC(ctx, r.x, cy, kFont, Mix(P.mid, P.hi, hov * 0.5f),
                Fit(ctx, kFont, label, r.w - bw - S(ctx, 10.0f), buf, sizeof(buf)));

            Field(ctx, bx, by, bw, bh, hov, false);
            if (flash > 0.01f)
            {
                Fill(ctx, bx, by, bw, bh, Alpha(P.accent, 0.25f * flash), P.rCtl);
                Stroke(ctx, bx, by, bw, bh, Alpha(P.accent, flash), P.rCtl);
            }
            TextC(ctx, bx + (bw - tw) * 0.5f, cy, kSmall, flash > 0.5f ? P.accent : Mix(P.mid, P.hi, hov), btn);
        }
        return pressed;
    }

    bool SliderFloat(Context& ctx, const char* label, float& value, float lo, float hi, float step, const char* fmt, const char* hint)
    {
        const Row r = AllocRow(ctx, kSliderH);
        RecordHint(ctx, r.focused, r.hovered, hint);
        const NodInput& in = *ctx.input;

        bool changed = false;
        const float mul = in.navFast ? 5.0f : 1.0f;
        if (r.focused && ctx.popupRow < 0 && in.navLeft)
        {
            value = std::clamp(value - step * mul, lo, hi);
            changed = true;
        }
        if (r.focused && ctx.popupRow < 0 && in.navRight)
        {
            value = std::clamp(value + step * mul, lo, hi);
            changed = true;
        }

        const float tx = r.x, ty = r.y + S(ctx, 21.0f), tw0 = r.w;
        const bool thov = r.visible && !ctx.pointerBlocked && in.hasPointer &&
            In(in.mouseX, in.mouseY, tx - 6.0f, r.y + S(ctx, 14.0f), tw0 + 12.0f, S(ctx, 16.0f));
        if (r.hovered && in.mousePressed && thov)
            ctx.activeSliderRow = r.idx;

        if (ctx.activeSliderRow == r.idx && in.mouseDown)
        {
            const float t = std::clamp((in.mouseX - tx) / (std::max)(1.0f, tw0), 0.0f, 1.0f);
            float v = lo + t * (hi - lo);
            if (step > 0.0f) v = std::round(v / step) * step;
            v = std::clamp(v, lo, hi);
            if (std::fabs(v - value) > 1e-5f)
            {
                value = v;
                changed = true;
            }
        }

        float& a = Anim(ctx, r);
        a = Lerp(a, ctx.activeSliderRow == r.idx ? 1.0f : (thov ? 0.6f : 0.0f), in.dt * 14.0f);

        if (r.visible)
        {
            const IcarusPalette& P = ctx.pal;
            const float hov = Hov(ctx, r);
            char vs[48];
            std::snprintf(vs, sizeof(vs), fmt ? fmt : "%.2f", value);
            const float vw = TW(ctx, kFont, vs);
            const float ly = r.y + S(ctx, 8.0f);
            char buf[160];
            TextC(ctx, r.x, ly, kFont, Mix(P.mid, P.hi, hov * 0.5f),
                Fit(ctx, kFont, label, r.w - vw - S(ctx, 14.0f), buf, sizeof(buf)));
            TextC(ctx, r.x + r.w - vw, ly, kFont, ctx.activeSliderRow == r.idx ? P.accent : P.hi, vs);

            const float frac = (hi > lo) ? std::clamp((value - lo) / (hi - lo), 0.0f, 1.0f) : 0.0f;
            const float trk = S(ctx, 3.0f);
            Fill(ctx, tx, ty, tw0, trk, P.line, trk * 0.5f);
            if (frac > 0.0f) Fill(ctx, tx, ty, tw0 * frac, trk, P.accent, trk * 0.5f);
            Circle(ctx, tx + tw0 * frac, ty + trk * 0.5f, Sf(ctx, 2.5f + a * 2.0f), P.knob);
        }
        return changed;
    }

    bool SliderInt(Context& ctx, const char* label, int& value, int lo, int hi, int step, const char* suffix, const char* hint)
    {
        float f = static_cast<float>(value);
        char fmt[32];
        std::snprintf(fmt, sizeof(fmt), "%%.0f%s", suffix ? suffix : "");
        const bool ch = SliderFloat(ctx, label, f, static_cast<float>(lo), static_cast<float>(hi), static_cast<float>(step), fmt, hint);
        if (ch) value = std::clamp(static_cast<int>(std::lround(f)), lo, hi);
        return ch;
    }

    bool Choice(Context& ctx, const char* label, int& index, const char* const* items, int count, const char* hint)
    {
        if (!items || count <= 0) return false;
        index = std::clamp(index, 0, count - 1);

        const Row r = AllocRow(ctx, kRowH);
        RecordHint(ctx, r.focused, r.hovered, hint);
        const NodInput& in = *ctx.input;

        bool changed = false;
        if (ctx.popupRow == r.idx && ctx.popupPick >= 0)
        {
            const int pick = std::clamp(ctx.popupPick, 0, count - 1);
            changed = (pick != index);
            index = pick;
            ctx.popupPick = -1;
            ctx.popupRow = -1;
        }
        else if (r.focused && ctx.popupRow < 0 && in.navLeft)
        {
            index = (index - 1 + count) % count;
            changed = true;
        }
        else if (r.focused && ctx.popupRow < 0 && (in.navRight || in.navAccept))
        {
            index = (index + 1) % count;
            changed = true;
        }

        const IcarusPalette& P = ctx.pal;
        const float cy = r.y + r.h * 0.5f;
        const char* cur = items[index] ? items[index] : "-";
        const float bw = (std::max)(S(ctx, 120.0f), (std::min)(r.w * 0.6f, TW(ctx, kFont, cur) + S(ctx, 30.0f)));
        const float bh = S(ctx, 18.0f);
        const float bx = r.x + r.w - bw, by = cy - bh * 0.5f;

        if (r.clicked)
        {
            ctx.popupRow  = r.idx;
            ctx.popupPick = -1;
            ctx.popJustOpened = true;
            ctx.popX = bx;
            ctx.popY = by + bh + S(ctx, 3.0f);
            ctx.popW = bw;
        }
        if (ctx.popupRow == r.idx)
        {
            ctx.popItems = items;
            ctx.popCount = count;
            ctx.popIndex = index;
            ctx.popSeen  = true;
            ctx.popX = bx;
            ctx.popW = bw;
        }

        if (r.visible)
        {
            const float hov = Hov(ctx, r);
            char buf[160], vbuf[160];
            TextC(ctx, r.x, cy, kFont, Mix(P.mid, P.hi, hov * 0.5f),
                Fit(ctx, kFont, label, r.w - bw - S(ctx, 10.0f), buf, sizeof(buf)));
            const bool open = ctx.popupRow == r.idx;
            Field(ctx, bx, by, bw, bh, hov, open);
            TextC(ctx, bx + S(ctx, 8.0f), cy, kFont, open || hov > 0.5f ? P.hi : P.mid,
                Fit(ctx, kFont, cur, bw - S(ctx, 26.0f), vbuf, sizeof(vbuf)));
            Chevron(ctx, bx + bw - S(ctx, 10.0f), cy, Sf(ctx, 3.0f), open ? P.hi : P.lo);
        }
        return changed;
    }

    void InfoRow(Context& ctx, const char* label, const char* value)
    {
        if (!ctx.inCard) BeginCard(ctx, "");
        const float pad = S(ctx, kCardPad);
        const float x = ctx.colX[ctx.cardCol] + pad;
        const float w = ctx.colW - pad * 2.0f;
        const float h = S(ctx, 18.0f);
        const float y = ctx.cursorY;
        ctx.cursorY += h + S(ctx, 2.0f);

        if (y + h < ctx.bodyY || y > ctx.bodyY + ctx.bodyH)
            return;

        const float cy = y + h * 0.5f;
        const float vw = TW(ctx, kSmall, value);
        char buf[160];
        TextC(ctx, x, cy, kSmall, ctx.pal.lo, Fit(ctx, kSmall, label, w - vw - S(ctx, 10.0f), buf, sizeof(buf)));
        if (value && value[0])
            TextC(ctx, x + w - vw, cy, kSmall, ctx.pal.hi, value);
    }
}
