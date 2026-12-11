#pragma once

#include <algorithm>
#include <cmath>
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
