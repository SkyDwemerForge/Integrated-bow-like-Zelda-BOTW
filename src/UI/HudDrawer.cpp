#include "UI/HudDrawer.h"

#include <imgui.h>

#include <algorithm>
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

        // Fill and ring of one element in its shape (research R11).
        void DrawShape(ImDrawList* dl, Layout::Vec2 c, float radius, float pxScale, const ElementStyle& e,
                       float alpha) {
            const ImU32 bg = WithAlpha(e.bgColor, alpha);
            const ImU32 ring = WithAlpha(e.ringColor, alpha);
            const float ringWidth = e.ringWidth * pxScale;
            const bool hasRing = ringWidth > 0.f && ((e.ringColor >> 24) & 0xFFu) != 0;

            switch (e.shape) {
                case Shape::Rounded: {
                    const ImVec2 p0{c.x - radius, c.y - radius};
                    const ImVec2 p1{c.x + radius, c.y + radius};
                    const float rounding = std::clamp(e.cornerSize * pxScale, 0.f, radius);
                    dl->AddRectFilled(p0, p1, bg, rounding);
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
                    for (std::size_t i = 0; i < pts.size(); ++i) {
                        dl->AddTriangleFilled(centroid, pts[i], pts[(i + 1) % pts.size()], bg);
                    }
                    if (hasRing) {
                        dl->AddPolyline(pts.data(), static_cast<int>(pts.size()), ring, ImDrawFlags_Closed, ringWidth);
                    }
                    break;
                }
                case Shape::Circle:
                default:
                    dl->AddCircleFilled(ToIm(c), radius, bg);
                    if (hasRing) dl->AddCircle(ToIm(c), radius, ring, 0, ringWidth);
                    break;
            }
        }

        void DrawIcon(ImDrawList* dl, const Icons::Image* icon, const Layout::Rect& r, std::uint8_t iconAlpha,
                      float alpha) {
            if (!icon || !icon->valid()) return;
            const auto a = static_cast<ImU32>(static_cast<float>(iconAlpha) * std::clamp(alpha, 0.f, 1.f) + 0.5f);
            dl->AddImage(reinterpret_cast<ImTextureID>(icon->srv), {r.x0, r.y0}, {r.x1, r.y1}, {0.f, 0.f},
                         {1.f, 1.f}, IM_COL32(255, 255, 255, a));
        }

        void DrawCount(ImDrawList* dl, const HudSnapshot& snap, const HudStyle& st, const Layout::Placement& p,
                       const Layout::Rect& iconRect, bool hasIcon, float alpha) {
            ImFont* font = Font::NumberFont();
            if (!font) return;

            const std::string text = Layout::FormatCount(snap.ammoCount);
            const ImVec2 size1 = font->CalcTextSizeA(1.f, FLT_MAX, 0.f, text.c_str());
            const float innerRadius = std::max(0.f, p.arrowRadius - st.arrow.ringWidth * p.pxScale * 0.5f);
            const auto placed = Layout::FitNumber(p.arrowCenter, p.arrowRadius, innerRadius, iconRect, hasIcon,
                                                  st.number.size * p.pxScale, size1.x, size1.y,
                                                  st.number.gap * p.pxScale, st.number.offsetY);
            if (placed.size <= 0.f) return;

            const ImU32 color = WithAlpha(snap.ammoCount <= 0 ? st.number.zeroColor : st.number.color, alpha);
            if (st.number.shadow) {
                const ImVec2 sp{placed.topLeft.x + st.number.shadowOffsetX * p.pxScale,
                                placed.topLeft.y + st.number.shadowOffsetY * p.pxScale};
                dl->AddText(font, placed.size, sp, WithAlpha(st.number.shadowColor, alpha), text.c_str());
            }
            dl->AddText(font, placed.size, ToIm(placed.topLeft), color, text.c_str());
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
            DrawCount(dl, snap, st, p, iconRect, true, g_alpha);
        };

        if (st.drawArrowOnTop) {
            drawBow();
            drawArrow();
        } else {
            drawArrow();
            drawBow();
        }
    }
}
