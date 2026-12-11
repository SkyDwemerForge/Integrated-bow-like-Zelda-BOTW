#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <cstdint>
#include <format>
#include <string>

#include "UI/HudStyle.h"

// Pure HUD geometry (spec 005, research R12). No game types and no ImGui: everything here can be unit-tested.
namespace IntegratedBow::Hud::Layout {

    struct Vec2 {
        float x = 0.f;
        float y = 0.f;
    };

    struct Rect {
        float x0 = 0.f;
        float y0 = 0.f;
        float x1 = 0.f;
        float y1 = 0.f;
        [[nodiscard]] float Width() const noexcept { return x1 - x0; }
        [[nodiscard]] float Height() const noexcept { return y1 - y0; }
    };

    // Style sizes are pixels at 1080 lines; the HUD keeps its share of the screen at other resolutions.
    inline constexpr float kReferenceHeight = 1080.f;

    [[nodiscard]] inline float UiScale(float screenH) noexcept {
        return screenH > 0.f ? screenH / kReferenceHeight : 1.f;
    }

    struct Placement {
        Vec2 bowCenter;
        float bowRadius = 0.f;
        Vec2 arrowCenter;
        float arrowRadius = 0.f;
        // Style pixels -> screen pixels (scale x UiScale).
        float pxScale = 1.f;
    };

    // Places both elements. The box around them sits at the anchor (a corner, an edge middle or the center), moves by
    // the offsets (positive = right / down) and is kept inside the screen.
    [[nodiscard]] inline Placement Place(const HudStyle& st, float screenW, float screenH) {
        const float ui = UiScale(screenH);
        const float k = st.scale * ui;

        Placement p;
        p.pxScale = k;
        p.bowRadius = st.bow.radius * k;
        p.arrowRadius = st.arrow.radius * k;

        const Vec2 arrowRel{st.arrowOffsetX * p.bowRadius, st.arrowOffsetY * p.bowRadius};
        const float minX = std::min(-p.bowRadius, arrowRel.x - p.arrowRadius);
        const float maxX = std::max(p.bowRadius, arrowRel.x + p.arrowRadius);
        const float minY = std::min(-p.bowRadius, arrowRel.y - p.arrowRadius);
        const float maxY = std::max(p.bowRadius, arrowRel.y + p.arrowRadius);
        const float boxW = maxX - minX;
        const float boxH = maxY - minY;

        const int a = std::clamp(static_cast<int>(st.anchor), 0, kAnchorCount - 1);
        const int col = a % 3;
        const int row = a / 3;

        float boxX = col == 0 ? 0.f : (col == 1 ? (screenW - boxW) * 0.5f : screenW - boxW);
        float boxY = row == 0 ? 0.f : (row == 1 ? (screenH - boxH) * 0.5f : screenH - boxH);
        boxX += st.offsetX * ui;
        boxY += st.offsetY * ui;
        if (boxW < screenW) boxX = std::clamp(boxX, 0.f, screenW - boxW);
        if (boxH < screenH) boxY = std::clamp(boxY, 0.f, screenH - boxH);

        p.bowCenter = {boxX - minX, boxY - minY};
        p.arrowCenter = {p.bowCenter.x + arrowRel.x, p.bowCenter.y + arrowRel.y};
        return p;
    }

    // Spec 006 (FR-006, FR-016): the choose popup. Same relative geometry as the HUD, scaled by the popup scale, its
    // box centered on the screen and moved by the popup offsets (1080p reference pixels).
    [[nodiscard]] inline Placement PlacePopup(const HudStyle& st, float screenW, float screenH) {
        const float ui = UiScale(screenH);
        const float k = st.scale * st.popup.scale * ui;

        Placement p;
        p.pxScale = k;
        p.bowRadius = st.bow.radius * k;
        p.arrowRadius = st.arrow.radius * k;

        const Vec2 arrowRel{st.arrowOffsetX * p.bowRadius, st.arrowOffsetY * p.bowRadius};
        const float minX = std::min(-p.bowRadius, arrowRel.x - p.arrowRadius);
        const float maxX = std::max(p.bowRadius, arrowRel.x + p.arrowRadius);
        const float minY = std::min(-p.bowRadius, arrowRel.y - p.arrowRadius);
        const float maxY = std::max(p.bowRadius, arrowRel.y + p.arrowRadius);

        const float boxX = (screenW - (maxX - minX)) * 0.5f + st.popup.offsetX * ui;
        const float boxY = (screenH - (maxY - minY)) * 0.5f + st.popup.offsetY * ui;
        p.bowCenter = {boxX - minX, boxY - minY};
        p.arrowCenter = {p.bowCenter.x + arrowRel.x, p.bowCenter.y + arrowRel.y};
        return p;
    }

    enum class PopupElement : std::uint8_t { None = 0, Bow, Arrow };

    // The point is inside an element drawn with style `e` at `c` with radius `radius` (screen pixels).
    [[nodiscard]] inline bool InsideElement(Vec2 c, float radius, float pxScale, const ElementStyle& e, Vec2 pt) {
        const float dx = pt.x - c.x;
        const float dy = pt.y - c.y;
        switch (e.shape) {
            case Shape::Rounded: {
                if (std::abs(dx) > radius || std::abs(dy) > radius) return false;
                const float r = std::clamp(e.cornerSize * pxScale, 0.f, radius);
                const float qx = std::abs(dx) - (radius - r);
                const float qy = std::abs(dy) - (radius - r);
                if (qx <= 0.f || qy <= 0.f) return true;
                return qx * qx + qy * qy <= r * r;
            }
            case Shape::Polygon: {
                const auto n = e.polygon.size();
                if (n < static_cast<std::size_t>(kPolygonMinVertices)) return dx * dx + dy * dy <= radius * radius;
                bool in = false;
                for (std::size_t i = 0, j = n - 1; i < n; j = i++) {
                    const float xi = c.x + e.polygon[i].x * radius;
                    const float yi = c.y + e.polygon[i].y * radius;
                    const float xj = c.x + e.polygon[j].x * radius;
                    const float yj = c.y + e.polygon[j].y * radius;
                    if (((yi > pt.y) != (yj > pt.y)) && (pt.x < (xj - xi) * (pt.y - yi) / (yj - yi) + xi)) in = !in;
                }
                return in;
            }
            case Shape::Circle:
            default:
                return dx * dx + dy * dy <= radius * radius;
        }
    }

    // The popup element under the point. The arrow element is tested first: it wins where both overlap.
    [[nodiscard]] inline PopupElement HitElement(const Placement& p, const HudStyle& st, Vec2 pt) {
        if (InsideElement(p.arrowCenter, p.arrowRadius, p.pxScale, st.arrow, pt)) return PopupElement::Arrow;
        if (InsideElement(p.bowCenter, p.bowRadius, p.pxScale, st.bow, pt)) return PopupElement::Bow;
        return PopupElement::None;
    }

    // The band of action hints under the popup: as wide as 5 bow radii, centered on the bow element.
    [[nodiscard]] inline Rect PopupHintsRect(const Placement& p, float pxScale) {
        const float top = std::max(p.bowCenter.y + p.bowRadius, p.arrowCenter.y + p.arrowRadius) + 16.f * pxScale;
        const float halfW = std::max(p.bowRadius * 2.5f, 220.f * pxScale);
        return {p.bowCenter.x - halfW, top, p.bowCenter.x + halfW, top + 64.f * pxScale};
    }

    // Spec 007 (research R8): N pairs on a ring, shared by the inventory popup and the wheel.
    inline constexpr int kMaxRing = 8;

    struct RingPlacement {
        Vec2 center;              // ring center on screen
        float ringRadius = 0.f;   // from the ring center to each pair's box center; 0 with one pair
        float innerRadius = 0.f;  // free disc in the middle of the ring
        float pxScale = 1.f;      // style pixels -> screen pixels
        float extent = 0.f;       // diagonal of one pair's box
        int count = 0;
        std::array<Placement, kMaxRing> pairs{};
    };

    // Each pair uses the HUD geometry scaled by st.scale x `scale` x UiScale. Set i sits at angle -90 deg + i x 360/n
    // (set 1 on top, then clockwise). R = max(extent, 1.15 x extent / (2 sin(pi/n))), R = 0 with n = 1 (the popup of
    // spec 006). The ring center is the screen center moved by the offsets (1080p reference pixels).
    [[nodiscard]] inline RingPlacement PlaceRing(const HudStyle& st, float scale, float offsetX, float offsetY, int n,
                                                 float screenW, float screenH) {
        const float ui = UiScale(screenH);
        const float k = st.scale * scale * ui;
        n = std::clamp(n, 1, kMaxRing);

        RingPlacement r;
        r.count = n;
        r.pxScale = k;

        const float bowRadius = st.bow.radius * k;
        const float arrowRadius = st.arrow.radius * k;
        const Vec2 arrowRel{st.arrowOffsetX * bowRadius, st.arrowOffsetY * bowRadius};
        const float minX = std::min(-bowRadius, arrowRel.x - arrowRadius);
        const float maxX = std::max(bowRadius, arrowRel.x + arrowRadius);
        const float minY = std::min(-bowRadius, arrowRel.y - arrowRadius);
        const float maxY = std::max(bowRadius, arrowRel.y + arrowRadius);
        // The pair's box center, relative to the bow center.
        const Vec2 boxRel{(minX + maxX) * 0.5f, (minY + maxY) * 0.5f};
        r.extent = std::hypot(maxX - minX, maxY - minY);

        if (n > 1) {
            const float s = std::sin(std::numbers::pi_v<float> / static_cast<float>(n));
            r.ringRadius = std::max(r.extent, 1.15f * r.extent / (2.f * s));
        }
        r.innerRadius = std::max(0.f, r.ringRadius - r.extent * 0.5f);
        r.center = {screenW * 0.5f + offsetX * ui, screenH * 0.5f + offsetY * ui};

        for (int i = 0; i < n; ++i) {
            const float a = -std::numbers::pi_v<float> * 0.5f +
                            static_cast<float>(i) * 2.f * std::numbers::pi_v<float> / static_cast<float>(n);
            const Vec2 boxCenter{r.center.x + r.ringRadius * std::cos(a), r.center.y + r.ringRadius * std::sin(a)};
            Placement& p = r.pairs[static_cast<std::size_t>(i)];
            p.pxScale = k;
            p.bowRadius = bowRadius;
            p.arrowRadius = arrowRadius;
            p.bowCenter = {boxCenter.x - boxRel.x, boxCenter.y - boxRel.y};
            p.arrowCenter = {p.bowCenter.x + arrowRel.x, p.bowCenter.y + arrowRel.y};
        }
        return r;
    }

    struct RingHit {
        int set = -1;
        PopupElement element = PopupElement::None;
    };

    // The (set, element) under the point; per pair the arrow is tested before the bow, like HitElement.
    [[nodiscard]] inline RingHit HitRing(const RingPlacement& r, const HudStyle& st, Vec2 pt) {
        for (int i = 0; i < r.count; ++i) {
            if (const auto e = HitElement(r.pairs[static_cast<std::size_t>(i)], st, pt); e != PopupElement::None) {
                return {i, e};
            }
        }
        return {};
    }

    // The wheel slice the pointer (a vector from the ring center) points at: -1 inside the dead zone, otherwise the
    // angular sector, set 0 on top, clockwise, each sector centered on its pair.
    [[nodiscard]] inline int SliceAt(Vec2 pointer, int n, float deadzone) {
        if (n < 1) return -1;
        const float len = std::hypot(pointer.x, pointer.y);
        if (len <= deadzone || len <= 0.f) return -1;
        constexpr float kTwoPi = 2.f * std::numbers::pi_v<float>;
        float a = std::atan2(pointer.x, -pointer.y);  // 0 on top, growing clockwise (screen y goes down)
        if (a < 0.f) a += kTwoPi;
        const float sector = kTwoPi / static_cast<float>(n);
        const int i = static_cast<int>(std::floor((a + sector * 0.5f) / sector));
        return i % n;
    }

    // The band of hints under the ring, centered on the ring (like PopupHintsRect).
    [[nodiscard]] inline Rect RingHintsRect(const RingPlacement& r) {
        float bottom = r.center.y;
        float bowRadius = 0.f;
        for (int i = 0; i < r.count; ++i) {
            const auto& p = r.pairs[static_cast<std::size_t>(i)];
            bottom = std::max({bottom, p.bowCenter.y + p.bowRadius, p.arrowCenter.y + p.arrowRadius});
            bowRadius = p.bowRadius;
        }
        const float top = bottom + 16.f * r.pxScale;
        const float halfW = std::max(bowRadius * 2.5f, 220.f * r.pxScale);
        return {r.center.x - halfW, top, r.center.x + halfW, top + 64.f * r.pxScale};
    }

    [[nodiscard]] inline bool Contains(const Rect& r, Vec2 pt) noexcept {
        return pt.x >= r.x0 && pt.x <= r.x1 && pt.y >= r.y0 && pt.y <= r.y1;
    }

    // The icon square inside an element: side `iconSize` x radius, moved by the offsets (fractions of the radius).
    [[nodiscard]] inline Rect IconRect(Vec2 center, float radius, const ElementStyle& e) {
        const float half = e.iconSize * radius * 0.5f;
        const float cx = center.x + e.iconOffsetX * radius;
        const float cy = center.y + e.iconOffsetY * radius;
        return {cx - half, cy - half, cx + half, cy + half};
    }

    // 0..999 as is; from 1000 on, one decimal and a "k" ("1250" -> "1.2k"); negative counts show as 0.
    [[nodiscard]] inline std::string FormatCount(std::int32_t n) {
        if (n <= 0) return "0";
        if (n < 1000) return std::to_string(n);
        const auto tenths = static_cast<std::int64_t>(n) / 100;  // truncates: 1299 -> 1.2k
        return std::format("{}.{}k", tenths / 10, tenths % 10);
    }

    struct NumberPlacement {
        float size = 0.f;   // font size in screen pixels
        Vec2 topLeft;       // where the text starts
        bool fits = false;  // false: even the smallest size did not fit; drawn at the smallest size anyway
    };

    inline constexpr float kNumberShrinkStep = 0.95f;
    inline constexpr float kNumberMinFactor = 0.5f;

    // Places the arrow count inside the small element, above its icon, without covering it (FR-014, FR-014a).
    // `textW1`/`textH1`: the text's size at a font size of 1 px. `wantedPx`: the font size asked for, in screen pixels.
    // The text center starts at offsetY x radius; it moves up to end `gap` above the icon's top. If the text then
    // leaves the element (its corners checked against the circle of `innerRadius`), the size goes down in 5% steps,
    // down to half of `wantedPx`.
    [[nodiscard]] inline NumberPlacement FitNumber(Vec2 center, float radius, float innerRadius, const Rect& icon,
                                                   bool hasIcon, float wantedPx, float textW1, float textH1,
                                                   float gapPx, float offsetY) {
        const float minPx = wantedPx * kNumberMinFactor;
        const float r2 = innerRadius * innerRadius;
        const auto inside = [&](float x, float y) {
            const float dx = x - center.x;
            const float dy = y - center.y;
            return dx * dx + dy * dy <= r2;
        };

        NumberPlacement out;
        if (!(wantedPx > 0.f)) return out;
        for (float s = wantedPx;; s *= kNumberShrinkStep) {
            const bool last = s * kNumberShrinkStep < minPx;
            const float w = textW1 * s;
            const float h = textH1 * s;
            float cy = center.y + offsetY * radius;
            if (hasIcon) cy = std::min(cy, icon.y0 - gapPx - h * 0.5f);
            const float x0 = center.x - w * 0.5f;
            const float y0 = cy - h * 0.5f;
            const bool fits = inside(x0, y0) && inside(x0 + w, y0) && inside(x0, y0 + h) && inside(x0 + w, y0 + h);

            out = {s, {x0, y0}, fits};
            if (fits || last) return out;
        }
    }
}
