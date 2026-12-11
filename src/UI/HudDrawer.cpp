#include "UI/HudDrawer.h"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <string>
#include <vector>

#include "PCH.h"
#include "UI/HudFont.h"
#include "UI/HudIcons.h"
#include "UI/HudLayout.h"

namespace IntegratedBow::Hud::Drawer {
    namespace {
        float g_alpha = 0.f;  // NOSONAR

        // Style colors are ImU32 (0xAABBGGRR, the Integrated Magics format); only the alpha is scaled.
        ImU32 WithAlpha(std::uint32_t color, float alpha) {
            const auto a = static_cast<float>((color >> 24) & 0xFFu) * std::clamp(alpha, 0.f, 1.f);
            return (color & 0x00FFFFFFu) | (static_cast<ImU32>(a + 0.5f) << 24);
        }

        ImVec2 ToIm(Layout::Vec2 v) { return {v.x, v.y}; }

        void AdvanceFade(bool visible, float fadeTime, float dt) {
            const float target = visible ? 1.f : 0.f;
            if (fadeTime <= 0.f) {
                g_alpha = target;
                return;
            }
            const float step = std::max(dt, 0.f) / fadeTime;
            g_alpha = visible ? std::min(target, g_alpha + step) : std::max(target, g_alpha - step);
        }

        // Fill and ring of one element in its shape (research R11). The colors and ring width can be given, for the
        // popup's highlight and hover (spec 006).
        void DrawShapeColored(ImDrawList* dl, Layout::Vec2 c, float radius, float pxScale, const ElementStyle& e,
                              std::uint32_t fillColor, std::uint32_t ringColor, float ringWidthStyle, float alpha) {
            const ImU32 bg = WithAlpha(fillColor, alpha);
            const ImU32 ring = WithAlpha(ringColor, alpha);
            const float ringWidth = ringWidthStyle * pxScale;
            const bool hasRing = ringWidth > 0.f && ((ringColor >> 24) & 0xFFu) != 0;
            const bool hasFill = ((fillColor >> 24) & 0xFFu) != 0;

            switch (e.shape) {
                case Shape::Rounded: {
                    const ImVec2 p0{c.x - radius, c.y - radius};
                    const ImVec2 p1{c.x + radius, c.y + radius};
                    const float rounding = std::clamp(e.cornerSize * pxScale, 0.f, radius);
                    if (hasFill) dl->AddRectFilled(p0, p1, bg, rounding);
                    if (hasRing) dl->AddRect(p0, p1, ring, rounding, 0, ringWidth);
                    break;
                }
                case Shape::Polygon: {
                    if (e.polygon.size() < static_cast<std::size_t>(kPolygonMinVertices)) break;
                    std::vector<ImVec2> pts;
                    pts.reserve(e.polygon.size());
                    ImVec2 centroid{0.f, 0.f};
                    for (const auto& v : e.polygon) {
                        pts.push_back({c.x + v.x * radius, c.y + v.y * radius});
                        centroid.x += pts.back().x;
                        centroid.y += pts.back().y;
                    }
                    centroid.x /= static_cast<float>(pts.size());
                    centroid.y /= static_cast<float>(pts.size());
                    // A fan from the centroid (Integrated Magics' PolyFill::Triangulate): exact for convex shapes and
                    // for star-like shapes around their center.
                    for (std::size_t i = 0; hasFill && i < pts.size(); ++i) {
                        dl->AddTriangleFilled(centroid, pts[i], pts[(i + 1) % pts.size()], bg);
                    }
                    if (hasRing) {
                        dl->AddPolyline(pts.data(), static_cast<int>(pts.size()), ring, ImDrawFlags_Closed, ringWidth);
                    }
                    break;
                }
                case Shape::Circle:
                default:
                    if (hasFill) dl->AddCircleFilled(ToIm(c), radius, bg);
                    if (hasRing) dl->AddCircle(ToIm(c), radius, ring, 0, ringWidth);
                    break;
            }
        }

        void DrawShape(ImDrawList* dl, Layout::Vec2 c, float radius, float pxScale, const ElementStyle& e,
                       float alpha) {
            DrawShapeColored(dl, c, radius, pxScale, e, e.bgColor, e.ringColor, e.ringWidth, alpha);
        }

        void DrawIcon(ImDrawList* dl, const Icons::Image* icon, const Layout::Rect& r, std::uint8_t iconAlpha,
                      float alpha) {
            if (!icon || !icon->valid()) return;
            const auto a = static_cast<ImU32>(static_cast<float>(iconAlpha) * std::clamp(alpha, 0.f, 1.f) + 0.5f);
            dl->AddImage(reinterpret_cast<ImTextureID>(icon->srv), {r.x0, r.y0}, {r.x1, r.y1}, {0.f, 0.f},
                         {1.f, 1.f}, IM_COL32(255, 255, 255, a));
        }

        void DrawCount(ImDrawList* dl, std::int32_t count, const HudStyle& st, const Layout::Placement& p,
                       const Layout::Rect& iconRect, bool hasIcon, float alpha) {
            ImFont* font = Font::NumberFont();
            if (!font) return;

            const std::string text = Layout::FormatCount(count);
            const ImVec2 size1 = font->CalcTextSizeA(1.f, FLT_MAX, 0.f, text.c_str());
            const float innerRadius = std::max(0.f, p.arrowRadius - st.arrow.ringWidth * p.pxScale * 0.5f);
            const auto placed = Layout::FitNumber(p.arrowCenter, p.arrowRadius, innerRadius, iconRect, hasIcon,
                                                  st.number.size * p.pxScale, size1.x, size1.y,
                                                  st.number.gap * p.pxScale, st.number.offsetY);
            if (placed.size <= 0.f) return;

            const ImU32 color = WithAlpha(count <= 0 ? st.number.zeroColor : st.number.color, alpha);
            if (st.number.shadow) {
                const ImVec2 sp{placed.topLeft.x + st.number.shadowOffsetX * p.pxScale,
                                placed.topLeft.y + st.number.shadowOffsetY * p.pxScale};
                dl->AddText(font, placed.size, sp, WithAlpha(st.number.shadowColor, alpha), text.c_str());
            }
            dl->AddText(font, placed.size, ToIm(placed.topLeft), color, text.c_str());
        }

        // Spec 006: the activation hotkey (or combo) under the bow element: the Wheeler key icons joined by "+", a key
        // with no icon as its text in a frame. Centered under the bow element, then moved by the style offsets.
        void DrawActivationHint(ImDrawList* dl, const HudSnapshot& snap, const HudStyle& st, const Layout::Placement& p,
                                float alpha) {
            const auto& hint = st.activationHint;
            if (!hint.enabled) return;
            ImFont* font = Font::TextFont();
            if (!font) return;

            constexpr float kIconPx = 24.f;  // style pixels
            constexpr float kGapBelow = 6.f;
            constexpr float kSpacing = 3.f;
            const float k = p.pxScale * hint.scale;
            const float iconPx = kIconPx * k;
            const float textPx = iconPx * 0.55f;
            const float spacing = kSpacing * k;
            const float pad = 4.f * k;
            const char* plus = "+";
            const float plusW = font->CalcTextSizeA(textPx, FLT_MAX, 0.f, plus).x;

            struct Item {
                const Icons::Image* icon;
                std::string text;
                float width;
            };
            std::vector<Item> items;
            for (const int code : snap.activationKeys) {
                if (code < 0) continue;
                if (const auto* icon = Icons::GetKeyIcon(code, snap.activationDevice)) {
                    items.push_back({icon, {}, iconPx});
                } else {
                    auto text = Icons::KeyText(code, snap.activationDevice);
                    const float w = font->CalcTextSizeA(textPx, FLT_MAX, 0.f, text.c_str()).x + pad * 2.f;
                    items.push_back({nullptr, std::move(text), std::max(w, iconPx)});
                }
            }
            if (items.empty()) return;

            float total = 0.f;
            for (const auto& item : items) total += item.width;
            total += static_cast<float>(items.size() - 1) * (plusW + spacing * 2.f);

            float x = p.bowCenter.x - total * 0.5f + hint.offsetX * p.pxScale;
            const float y = p.bowCenter.y + p.bowRadius + kGapBelow * p.pxScale + hint.offsetY * p.pxScale;
            const ImU32 white = WithAlpha(0xFFFFFFFFu, alpha);
            const ImU32 shadow = WithAlpha(0xC8000000u, alpha);
            const float textY = y + (iconPx - font->CalcTextSizeA(textPx, FLT_MAX, 0.f, "Ag").y) * 0.5f;

            for (std::size_t i = 0; i < items.size(); ++i) {
                const auto& item = items[i];
                if (item.icon) {
                    dl->AddImage(reinterpret_cast<ImTextureID>(item.icon->srv), {x, y}, {x + iconPx, y + iconPx},
                                 {0.f, 0.f}, {1.f, 1.f}, white);
                } else {
                    dl->AddRectFilled({x, y}, {x + item.width, y + iconPx}, WithAlpha(0xB4000000u, alpha), 4.f * k);
                    dl->AddRect({x, y}, {x + item.width, y + iconPx}, WithAlpha(0xDCDCDCDCu, alpha), 4.f * k, 0,
                                std::max(1.f, k));
                    const float tw = font->CalcTextSizeA(textPx, FLT_MAX, 0.f, item.text.c_str()).x;
                    dl->AddText(font, textPx, {x + (item.width - tw) * 0.5f, textY}, white, item.text.c_str());
                }
                x += item.width;
                if (i + 1 < items.size()) {
                    x += spacing;
                    dl->AddText(font, textPx, {x + 1.f, textY + 1.f}, shadow, plus);
                    dl->AddText(font, textPx, {x, textY}, white, plus);
                    x += plusW + spacing;
                }
            }
        }
    }

    void Draw(const HudSnapshot& snap, const HudStyle& st, float screenW, float screenH, float dt) {
        AdvanceFade(snap.shouldDraw, st.fadeTime, dt);
        if (g_alpha <= 0.f || screenW <= 0.f || screenH <= 0.f) return;

        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        const auto p = Layout::Place(st, screenW, screenH);

        // No bow chosen (ShowWithoutItems): the bow element is drawn empty, like the arrow one with no arrow.
        const Icons::Image* bowIcon =
            snap.bowFormID != 0 || snap.preview ? Icons::Get(snap.bowIcon, Icons::Builtin(snap.bowKind)) : nullptr;
        const Icons::Image* ammoIcon =
            snap.ammoFormID != 0 || snap.preview ? Icons::Get(snap.ammoIcon, Icons::Builtin(snap.ammoKind)) : nullptr;

        const auto drawBow = [&] {
            DrawShape(dl, p.bowCenter, p.bowRadius, p.pxScale, st.bow, g_alpha);
            DrawIcon(dl, bowIcon, Layout::IconRect(p.bowCenter, p.bowRadius, st.bow), st.iconColor.alpha, g_alpha);
        };
        const auto drawArrow = [&] {
            DrawShape(dl, p.arrowCenter, p.arrowRadius, p.pxScale, st.arrow, g_alpha);
            const auto iconRect = Layout::IconRect(p.arrowCenter, p.arrowRadius, st.arrow);
            DrawIcon(dl, ammoIcon, iconRect, st.iconColor.alpha, g_alpha);
            // The count keeps its place even without an arrow icon, so it does not jump when the icon appears.
            DrawCount(dl, snap.ammoCount, st, p, iconRect, true, g_alpha);
        };

        if (st.drawArrowOnTop) {
            drawBow();
            drawArrow();
        } else {
            drawArrow();
            drawBow();
        }
        DrawActivationHint(dl, snap, st, p, g_alpha);
    }

    namespace {
        constexpr std::int64_t kToastShowMs = 2000;
        constexpr std::int64_t kToastFadeMs = 300;
        constexpr float kHintTextPx = 20.f;  // at 1080 lines

        std::int64_t SteadyNowMs() {
            using Clock = std::chrono::steady_clock;
            return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();
        }

        // Text with a shadow, in the HUD font.
        void Text(ImDrawList* dl, ImFont* font, float size, ImVec2 pos, ImU32 color, const std::string& s) {
            dl->AddText(font, size, {pos.x + 1.f, pos.y + 1.f}, IM_COL32(0, 0, 0, 200), s.c_str());
            dl->AddText(font, size, pos, color, s.c_str());
        }

        // One action hint: the button icon (or its text) and the action label. Returns its width.
        float HintWidth(ImFont* font, float textPx, float iconPx, const PopupSnapshot& snap, Icons::ButtonIcon action,
                        const std::string& label) {
            float w = iconPx + 6.f;
            if (!Icons::GetButtonIcon(action, snap.hintDevice)) {
                w = font->CalcTextSizeA(textPx, FLT_MAX, 0.f, Icons::ButtonFallbackText(action, snap.hintDevice)).x +
                    10.f;
            }
            return w + font->CalcTextSizeA(textPx, FLT_MAX, 0.f, label.c_str()).x;
        }

        float DrawHint(ImDrawList* dl, ImFont* font, float textPx, float iconPx, ImVec2 pos, const PopupSnapshot& snap,
                       Icons::ButtonIcon action, const std::string& label) {
            const float textH = font->CalcTextSizeA(textPx, FLT_MAX, 0.f, "Ag").y;
            float x = pos.x;
            if (const auto* icon = Icons::GetButtonIcon(action, snap.hintDevice)) {
                const float y = pos.y + (textH - iconPx) * 0.5f;
                dl->AddImage(reinterpret_cast<ImTextureID>(icon->srv), {x, y}, {x + iconPx, y + iconPx});
                x += iconPx + 6.f;
            } else {
                const char* fb = Icons::ButtonFallbackText(action, snap.hintDevice);
                const float w = font->CalcTextSizeA(textPx, FLT_MAX, 0.f, fb).x;
                dl->AddRect({x, pos.y - 2.f}, {x + w + 6.f, pos.y + textH + 2.f}, IM_COL32(220, 220, 220, 200), 3.f);
                dl->AddText(font, textPx, {x + 3.f, pos.y}, IM_COL32(255, 255, 255, 255), fb);
                x += w + 10.f;
            }
            Text(dl, font, textPx, {x, pos.y}, IM_COL32(230, 230, 230, 255), label);
            return x + font->CalcTextSizeA(textPx, FLT_MAX, 0.f, label.c_str()).x - pos.x;
        }

        void DrawHints(ImDrawList* dl, const PopupSnapshot& snap, const Layout::Rect& band, float ui) {
            ImFont* font = Font::TextFont();
            if (!font) return;
            const float textPx = kHintTextPx * ui;
            const float iconPx = textPx * 1.5f;
            const float gap = 24.f * ui;

            // The item (or the bow mode warning) on the first line.
            const ImU32 statusColor = snap.locked ? IM_COL32(255, 150, 120, 255) : IM_COL32(255, 255, 255, 255);
            const float statusW = font->CalcTextSizeA(textPx, FLT_MAX, 0.f, snap.status.c_str()).x;
            const float midX = (band.x0 + band.x1) * 0.5f;
            Text(dl, font, textPx, {midX - statusW * 0.5f, band.y0}, statusColor, snap.status);

            // Choose, clear and close on the second line, centered.
            const float wChoose = HintWidth(font, textPx, iconPx, snap, Icons::ButtonIcon::Choose, snap.hintChoose);
            const float wClear = HintWidth(font, textPx, iconPx, snap, Icons::ButtonIcon::Clear, snap.hintClear);
            const float wClose = HintWidth(font, textPx, iconPx, snap, Icons::ButtonIcon::Close, snap.hintClose);
            float x = midX - (wChoose + wClear + wClose + 2.f * gap) * 0.5f;
            const float y = band.y0 + textPx * 1.9f;
            x += DrawHint(dl, font, textPx, iconPx, {x, y}, snap, Icons::ButtonIcon::Choose, snap.hintChoose) + gap;
            x += DrawHint(dl, font, textPx, iconPx, {x, y}, snap, Icons::ButtonIcon::Clear, snap.hintClear) + gap;
            DrawHint(dl, font, textPx, iconPx, {x, y}, snap, Icons::ButtonIcon::Close, snap.hintClose);
        }

        void DrawCursor(ImDrawList* fg, ImVec2 c) {
            const ImVec2 pts[3] = {{c.x, c.y}, {c.x + 14.f, c.y + 6.f}, {c.x + 6.f, c.y + 14.f}};
            fg->AddTriangleFilled(pts[0], pts[1], pts[2], IM_COL32(255, 255, 255, 235));
            fg->AddTriangle(pts[0], pts[1], pts[2], IM_COL32(0, 0, 0, 200), 1.2f);
        }

        // Spec 006 (R9, FR-018a): the Quick Choose message, at the top of the screen, centered, for 2 s with a fade.
        void DrawToast(const PopupSnapshot& snap, float screenW, float screenH) {
            if (snap.toastText.empty() || snap.toastStartMs == 0) return;
            const auto age = SteadyNowMs() - snap.toastStartMs;
            if (age < 0 || age >= kToastShowMs) return;
            const float alpha = age > kToastShowMs - kToastFadeMs
                                    ? static_cast<float>(kToastShowMs - age) / static_cast<float>(kToastFadeMs)
                                    : 1.f;
            ImFont* font = Font::TextFont();
            if (!font) return;

            const float ui = Layout::UiScale(screenH);
            const float px = 24.f * ui;
            const ImVec2 size = font->CalcTextSizeA(px, FLT_MAX, 0.f, snap.toastText.c_str());
            const float padX = 18.f * ui;
            const float padY = 10.f * ui;
            const ImVec2 p0{(screenW - size.x) * 0.5f - padX, 60.f * ui};
            const ImVec2 p1{p0.x + size.x + padX * 2.f, p0.y + size.y + padY * 2.f};

            ImDrawList* fg = ImGui::GetForegroundDrawList();
            fg->AddRectFilled(p0, p1, WithAlpha(0xB4000000u, alpha), 6.f * ui);
            fg->AddRect(p0, p1, WithAlpha(0x96FFFFFFu, alpha), 6.f * ui, 0, 1.f);
            fg->AddText(font, px, {p0.x + padX, p0.y + padY}, WithAlpha(0xFFFFFFFFu, alpha), snap.toastText.c_str());
        }
    }

    namespace {
        // Spec 007 (T018): one set as a pair (bow + arrow), with the HUD's shapes, icons and count. The arrow is
        // always drawn on top: it wins the hit test where both overlap.
        void DrawPair(ImDrawList* dl, const SetView& v, const Layout::Placement& p, const HudStyle& st, bool hoverBow,
                      bool hoverArrow, bool acceptsBow, bool acceptsArrow, std::uint32_t highlightColor,
                      std::uint32_t hoverFillColor, float alpha) {
            const bool showBow = v.bowFormID != 0 || v.sample;
            const bool showAmmo = v.ammoFormID != 0 || v.sample;
            const Icons::Image* bowIcon = showBow ? Icons::Get(v.bowIcon, Icons::Builtin(v.bowKind)) : nullptr;
            const Icons::Image* ammoIcon = showAmmo ? Icons::Get(v.ammoIcon, Icons::Builtin(v.ammoKind)) : nullptr;
            const float highlightWidth = std::max(st.bow.ringWidth, st.arrow.ringWidth) + 2.f;

            DrawShape(dl, p.bowCenter, p.bowRadius, p.pxScale, st.bow, alpha);
            if (hoverBow) {
                DrawShapeColored(dl, p.bowCenter, p.bowRadius, p.pxScale, st.bow, hoverFillColor, 0u, 0.f, alpha);
            }
            DrawIcon(dl, bowIcon, Layout::IconRect(p.bowCenter, p.bowRadius, st.bow), st.iconColor.alpha, alpha);
            if (acceptsBow) {
                DrawShapeColored(dl, p.bowCenter, p.bowRadius, p.pxScale, st.bow, 0u, highlightColor, highlightWidth,
                                 alpha);
            }

            DrawShape(dl, p.arrowCenter, p.arrowRadius, p.pxScale, st.arrow, alpha);
            if (hoverArrow) {
                DrawShapeColored(dl, p.arrowCenter, p.arrowRadius, p.pxScale, st.arrow, hoverFillColor, 0u, 0.f,
                                 alpha);
            }
            const auto iconRect = Layout::IconRect(p.arrowCenter, p.arrowRadius, st.arrow);
            DrawIcon(dl, ammoIcon, iconRect, st.iconColor.alpha, alpha);
            if (showAmmo) DrawCount(dl, v.ammoCount, st, p, iconRect, true, alpha);
            if (acceptsArrow) {
                DrawShapeColored(dl, p.arrowCenter, p.arrowRadius, p.pxScale, st.arrow, 0u, highlightColor,
                                 highlightWidth, alpha);
            }
        }

        // The box around one pair.
        Layout::Rect PairBox(const Layout::Placement& p) {
            return {std::min(p.bowCenter.x - p.bowRadius, p.arrowCenter.x - p.arrowRadius),
                    std::min(p.bowCenter.y - p.bowRadius, p.arrowCenter.y - p.arrowRadius),
                    std::max(p.bowCenter.x + p.bowRadius, p.arrowCenter.x + p.arrowRadius),
                    std::max(p.bowCenter.y + p.bowRadius, p.arrowCenter.y + p.arrowRadius)};
        }

        // Spec 007: the set number 1..N, small, beside the pair, in the HUD font. Nothing with one set, so the popup
        // looks like the one of spec 006 (contract wheel-style-ini.md).
        void DrawSetNumber(ImDrawList* dl, int index, int count, const Layout::Placement& p, const HudStyle& /*st*/,
                           float alpha) {
            if (count <= 1) return;
            ImFont* font = Font::TextFont();
            if (!font) return;
            const std::string text = std::to_string(index + 1);
            const float px = 18.f * p.pxScale;
            const ImVec2 size = font->CalcTextSizeA(px, FLT_MAX, 0.f, text.c_str());
            const auto box = PairBox(p);
            const ImVec2 pos{box.x0 - size.x - 4.f * p.pxScale, p.bowCenter.y + p.bowRadius - size.y};
            dl->AddText(font, px, {pos.x + 1.f, pos.y + 1.f}, WithAlpha(0xC8000000u, alpha), text.c_str());
            dl->AddText(font, px, pos, WithAlpha(0xFFFFFFFFu, alpha), text.c_str());
        }

        // Spec 007: the ring around the active set.
        void DrawActiveRing(ImDrawList* dl, const Layout::Placement& p, std::uint32_t color, float alpha) {
            if (((color >> 24) & 0xFFu) == 0) return;
            const auto box = PairBox(p);
            const ImVec2 c{(box.x0 + box.x1) * 0.5f, (box.y0 + box.y1) * 0.5f};
            const float r = std::hypot(box.Width(), box.Height()) * 0.5f + 4.f * p.pxScale;
            dl->AddCircle(c, r, WithAlpha(color, alpha), 0, std::max(1.5f, 2.f * p.pxScale));
        }

        // One key of a combo as its Wheeler icon, or its text in a frame. Returns the width.
        float DrawKey(ImDrawList* dl, ImFont* font, int code, HintDevice device, ImVec2 pos, float iconPx,
                      float textPx, bool draw) {
            if (const auto* icon = Icons::GetKeyIcon(code, device)) {
                if (draw) {
                    dl->AddImage(reinterpret_cast<ImTextureID>(icon->srv), pos, {pos.x + iconPx, pos.y + iconPx});
                }
                return iconPx;
            }
            const auto text = Icons::KeyText(code, device);
            const float pad = textPx * 0.3f;
            const float w = std::max(font->CalcTextSizeA(textPx, FLT_MAX, 0.f, text.c_str()).x + pad * 2.f, iconPx);
            if (draw) {
                dl->AddRectFilled(pos, {pos.x + w, pos.y + iconPx}, IM_COL32(0, 0, 0, 180), 3.f);
                dl->AddRect(pos, {pos.x + w, pos.y + iconPx}, IM_COL32(220, 220, 220, 220), 3.f);
                const float tw = font->CalcTextSizeA(textPx, FLT_MAX, 0.f, text.c_str()).x;
                const float th = font->CalcTextSizeA(textPx, FLT_MAX, 0.f, "Ag").y;
                dl->AddText(font, textPx, {pos.x + (w - tw) * 0.5f, pos.y + (iconPx - th) * 0.5f},
                            IM_COL32(255, 255, 255, 255), text.c_str());
            }
            return w;
        }

        // A combo of keys joined by "+", then a label. Returns the width; draws only with `draw`.
        float DrawComboHint(ImDrawList* dl, ImFont* font, const std::array<int, 3>& keys, HintDevice device,
                            const std::string& label, ImVec2 pos, float iconPx, float textPx, bool draw) {
            float x = pos.x;
            const float textH = font->CalcTextSizeA(textPx, FLT_MAX, 0.f, "Ag").y;
            const float textY = pos.y + (iconPx - textH) * 0.5f;
            bool first = true;
            for (const int code : keys) {
                if (code < 0) continue;
                if (!first) {
                    if (draw) Text(dl, font, textPx, {x + 2.f, textY}, IM_COL32(255, 255, 255, 255), "+");
                    x += font->CalcTextSizeA(textPx, FLT_MAX, 0.f, "+").x + 4.f;
                }
                x += DrawKey(dl, font, code, device, {x, pos.y}, iconPx, textPx, draw) + 2.f;
                first = false;
            }
            x += 6.f;
            if (draw) Text(dl, font, textPx, {x, textY}, IM_COL32(230, 230, 230, 255), label);
            return x + font->CalcTextSizeA(textPx, FLT_MAX, 0.f, label.c_str()).x - pos.x;
        }

        // Spec 007 (FR-022): under the wheel, "[combo] Release: use" and "[Esc]/[Y] Cancel"; Wheeler icons when
        // they exist, the key names as text without Wheeler.
        void DrawWheelHints(ImDrawList* dl, const WheelSnapshot& snap, const Layout::Rect& band, float ui) {
            ImFont* font = Font::TextFont();
            if (!font) return;
            const float textPx = kHintTextPx * ui;
            const float iconPx = textPx * 1.5f;
            const float gap = 28.f * ui;
            constexpr int kEsc = 0x01;
            constexpr int kPadY = 266 + 13;
            const std::array<int, 3> cancel{snap.hintDevice == HintDevice::Keyboard ? kEsc : kPadY, -1, -1};

            const float wUse = DrawComboHint(dl, font, snap.hotkeyKeys, snap.hintDevice, snap.hintUse, {}, iconPx,
                                             textPx, false);
            const float wCancel =
                DrawComboHint(dl, font, cancel, snap.hintDevice, snap.hintCancel, {}, iconPx, textPx, false);
            const float midX = (band.x0 + band.x1) * 0.5f;
            float x = midX - (wUse + gap + wCancel) * 0.5f;
            x += DrawComboHint(dl, font, snap.hotkeyKeys, snap.hintDevice, snap.hintUse, {x, band.y0}, iconPx, textPx,
                               true) +
                 gap;
            DrawComboHint(dl, font, cancel, snap.hintDevice, snap.hintCancel, {x, band.y0}, iconPx, textPx, true);
        }
    }

    void DrawPopup(const PopupSnapshot& snap, const SetsSnapshot& sets, const HudStyle& st, float screenW,
                   float screenH) {
        if (screenW <= 0.f || screenH <= 0.f) return;
        DrawToast(snap, screenW, screenH);
        if (!snap.open) return;

        // The popup is drawn on the foreground list: over the HUD and over the game's menus.
        ImDrawList* dl = ImGui::GetForegroundDrawList();
        if (!snap.preview) dl->AddRectFilled({0.f, 0.f}, {screenW, screenH}, st.popup.backdropColor);

        // Spec 007 (FR-009, FR-010): the N sets on a ring; actions act on the pair under the cursor.
        const int count = std::max<int>(sets.count, 1);
        const auto ring = Layout::PlaceRing(st, st.popup.scale, st.popup.offsetX, st.popup.offsetY, count, screenW,
                                           screenH);
        const auto element = static_cast<Layout::PopupElement>(snap.hoveredElement);
        for (int i = 0; i < ring.count; ++i) {
            const auto& p = ring.pairs[static_cast<std::size_t>(i)];
            const auto& v = sets.sets[static_cast<std::size_t>(i)];
            const bool hovered = snap.hoveredSet == i;
            DrawPair(dl, v, p, st, hovered && element == Layout::PopupElement::Bow,
                     hovered && element == Layout::PopupElement::Arrow, snap.acceptsBow, snap.acceptsArrow,
                     st.popup.highlightColor, st.popup.hoverFillColor, 1.f);
            if (ring.count > 1 && i == sets.active) DrawActiveRing(dl, p, st.popup.activeColor, 1.f);
            DrawSetNumber(dl, i, ring.count, p, st, 1.f);
        }

        DrawHints(dl, snap, Layout::RingHintsRect(ring), Layout::UiScale(screenH) * st.popup.scale / 1.6f);
        if (!snap.preview) DrawCursor(dl, {snap.cursorX, snap.cursorY});
    }

    void DrawWheel(const WheelSnapshot& snap, const SetsSnapshot& sets, const HudStyle& st, float screenW,
                   float screenH) {
        if (!snap.open || screenW <= 0.f || screenH <= 0.f) return;

        ImDrawList* dl = ImGui::GetForegroundDrawList();
        if (!snap.preview) dl->AddRectFilled({0.f, 0.f}, {screenW, screenH}, st.wheel.backdropColor);

        const int count = std::max<int>(sets.count, 1);
        const auto ring =
            Layout::PlaceRing(st, st.wheel.scale, st.wheel.offsetX, st.wheel.offsetY, count, screenW, screenH);
        for (int i = 0; i < ring.count; ++i) {
            const auto& p = ring.pairs[static_cast<std::size_t>(i)];
            const auto& v = sets.sets[static_cast<std::size_t>(i)];
            const bool hovered = snap.hovered == i;
            // A slice that cannot be chosen (no bow, or bow out of the inventory) at 40% (contract wheel-style-ini.md).
            const float alpha = v.available ? 1.f : 0.4f;
            DrawPair(dl, v, p, st, hovered, hovered, hovered, hovered, st.wheel.highlightColor,
                     st.wheel.hoverFillColor, alpha);
            if (i == sets.active) DrawActiveRing(dl, p, st.wheel.activeColor, 1.f);
            DrawSetNumber(dl, i, ring.count, p, st, alpha);
        }

        // The pointer: a thin line from the center.
        const ImVec2 c{ring.center.x, ring.center.y};
        if (snap.pointerX != 0.f || snap.pointerY != 0.f) {
            dl->AddLine(c, {c.x + snap.pointerX, c.y + snap.pointerY}, WithAlpha(st.wheel.highlightColor, 0.8f),
                        std::max(1.5f, 2.f * ring.pxScale));
        }
        dl->AddCircleFilled(c, std::max(3.f, 4.f * ring.pxScale), WithAlpha(st.wheel.highlightColor, 1.f));

        // The pointed set's bow and arrow in the center.
        if (ImFont* font = Font::TextFont()) {
            const float ui = Layout::UiScale(screenH);
            const float titlePx = 22.f * ui;
            const float subPx = 18.f * ui;
            const ImVec2 ts = font->CalcTextSizeA(titlePx, FLT_MAX, 0.f, snap.title.c_str());
            float y = c.y + 10.f * ui;
            Text(dl, font, titlePx, {c.x - ts.x * 0.5f, y}, IM_COL32(255, 255, 255, 255), snap.title);
            if (!snap.subtitle.empty()) {
                y += ts.y + 2.f * ui;
                const ImVec2 ss = font->CalcTextSizeA(subPx, FLT_MAX, 0.f, snap.subtitle.c_str());
                Text(dl, font, subPx, {c.x - ss.x * 0.5f, y}, IM_COL32(220, 220, 220, 255), snap.subtitle);
            }
        }

        DrawWheelHints(dl, snap, Layout::RingHintsRect(ring), Layout::UiScale(screenH));
    }
}
