#include "UI/HudTab.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "PCH.h"
#include "SKSEMenuFramework.h"
#include "UI/HudState.h"
#include "UI/HudStyle.h"
#include "UI/Popup.h"
#include "UI/Strings.h"
#include "UI/Wheel.h"

namespace ImGui = ImGuiMCP;
using ImGuiMCP::ImVec2;

namespace IntegratedBow::Hud::Tab {
    namespace {
        constexpr float kItemWidth = 220.f;
        constexpr float kCanvasSize = 200.f;
        constexpr float kVertexPickRadius = 10.f;

        std::string L(std::string_view key, std::string_view fallback) { return Strings::Get(key, fallback); }

        // Style colors are ImU32 (0xAABBGGRR).
        std::array<float, 4> ToFloat4(std::uint32_t c) {
            return {static_cast<float>(c & 0xFFu) / 255.f, static_cast<float>((c >> 8) & 0xFFu) / 255.f,
                    static_cast<float>((c >> 16) & 0xFFu) / 255.f, static_cast<float>((c >> 24) & 0xFFu) / 255.f};
        }

        std::uint32_t FromFloat4(const std::array<float, 4>& f) {
            const auto b = [](float v) { return static_cast<std::uint32_t>(std::clamp(v, 0.f, 1.f) * 255.f + 0.5f); };
            return b(f[0]) | (b(f[1]) << 8) | (b(f[2]) << 16) | (b(f[3]) << 24);
        }

        // Each helper returns true when the value changed.
        bool Color(const std::string& label, std::uint32_t& c) {
            auto f = ToFloat4(c);
            ImGui::SetNextItemWidth(kItemWidth);
            if (!ImGui::ColorEdit4(label.c_str(), f.data(), ImGui::ImGuiColorEditFlags_AlphaBar)) return false;
            c = FromFloat4(f);
            return true;
        }

        // A typed number with - / + buttons (Ctrl+click steps 10x). The value is clamped to [lo, hi]; the step and the
        // shown decimals follow the field: whole pixels, tenths, or hundredths for fractions of a radius.
        enum class Step : std::uint8_t { Whole, Tenth, Hundredth };

        bool Number(const std::string& label, float& v, float lo, float hi, Step step = Step::Hundredth) {
            float s = 0.01f;
            const char* fmt = "%.2f";
            if (step == Step::Whole) {
                s = 1.f;
                fmt = "%.0f";
            } else if (step == Step::Tenth) {
                s = 0.1f;
                fmt = "%.1f";
            }
            float value = v;
            ImGui::SetNextItemWidth(kItemWidth);
            if (!ImGui::InputFloat(label.c_str(), &value, s, s * 10.f, fmt)) return false;
            if (!std::isfinite(value)) return false;
            value = std::clamp(value, lo, hi);
            if (value == v) return false;
            v = value;
            return true;
        }

        bool NumberByte(const std::string& label, std::uint8_t& v) {
            int i = v;
            ImGui::SetNextItemWidth(kItemWidth);
            if (!ImGui::InputInt(label.c_str(), &i, 1, 10)) return false;
            i = std::clamp(i, 0, 255);
            if (i == v) return false;
            v = static_cast<std::uint8_t>(i);
            return true;
        }

        bool Check(const std::string& label, bool& v) { return ImGui::Checkbox(label.c_str(), &v); }

        bool Flag(const std::string& label, HudStyle& st, VisibilityFlag f) {
            bool on = st.Has(f);
            if (!ImGui::Checkbox(label.c_str(), &on)) return false;
            st.Set(f, on);
            return true;
        }

        bool ComboOf(const std::string& label, int& index, const std::vector<std::string>& names) {
            std::vector<const char*> items;
            items.reserve(names.size());
            for (const auto& n : names) items.push_back(n.c_str());
            ImGui::SetNextItemWidth(kItemWidth);
            return ImGui::Combo(label.c_str(), &index, items.data(), static_cast<int>(items.size()));
        }

        // The polygon editor (FR-013): presets, drag a vertex, add or remove one. A trimmed port of Integrated
        // Magics' custom shape editor.
        bool PolygonEditor(const char* id, std::vector<ShapeVertex>& poly) {
            bool changed = false;
            ImGui::PushID(id);

            const auto preset = [&](const std::string& label, std::vector<ShapeVertex> verts) {
                if (ImGui::Button(label.c_str())) {
                    poly = std::move(verts);
                    changed = true;
                }
            };
            preset(L("HUD_Poly_16", "16 sides"), Style::RegularPolygon(16));
            ImGui::SameLine();
            preset(L("HUD_Poly_Hexagon", "Hexagon"), Style::RegularPolygon(6));
            ImGui::SameLine();
            preset(L("HUD_Poly_Diamond", "Diamond"), Style::RegularPolygon(4));
            ImGui::SameLine();
            preset(L("HUD_Poly_Star", "Star"), Style::Star(5, 0.45f));

            const ImVec2 origin = ImGui::GetCursorScreenPos();
            ImGui::InvisibleButton("##canvas", ImVec2{kCanvasSize, kCanvasSize});
            const bool active = ImGui::IsItemActive();
            const float half = kCanvasSize * 0.5f;
            const float scale = half * 0.9f;
            const ImVec2 center{origin.x + half, origin.y + half};

            static std::string s_dragOwner;  // NOSONAR
            static int s_dragIndex = -1;     // NOSONAR
            const ImVec2 mouse = ImGui::GetMousePos();
            if (active && ImGui::IsMouseClicked(ImGui::ImGuiMouseButton_Left)) {
                s_dragIndex = -1;
                float best = kVertexPickRadius * kVertexPickRadius;
                for (std::size_t i = 0; i < poly.size(); ++i) {
                    const float dx = center.x + poly[i].x * scale - mouse.x;
                    const float dy = center.y + poly[i].y * scale - mouse.y;
                    if (const float d = dx * dx + dy * dy; d <= best) {
                        best = d;
                        s_dragIndex = static_cast<int>(i);
                        s_dragOwner = id;
                    }
                }
            }
            if (!ImGui::IsMouseDown(ImGui::ImGuiMouseButton_Left)) s_dragIndex = -1;
            if (active && s_dragIndex >= 0 && s_dragOwner == id && s_dragIndex < static_cast<int>(poly.size())) {
                auto& v = poly[static_cast<std::size_t>(s_dragIndex)];
                const ShapeVertex moved{std::clamp((mouse.x - center.x) / scale, -1.f, 1.f),
                                        std::clamp((mouse.y - center.y) / scale, -1.f, 1.f)};
                if (!(moved == v)) {
                    v = moved;
                    changed = true;
                }
            }

            auto* dl = ImGui::GetWindowDrawList();
            namespace D = ImGui::ImDrawListManager;
            D::AddRectFilled(dl, origin, ImVec2{origin.x + kCanvasSize, origin.y + kCanvasSize},
                             IM_COL32(20, 20, 20, 200), 4.f, 0);
            D::AddCircle(dl, center, scale, IM_COL32(90, 90, 90, 160), 48, 1.f);
            std::vector<ImVec2> pts;
            pts.reserve(poly.size());
            for (const auto& v : poly) pts.push_back({center.x + v.x * scale, center.y + v.y * scale});
            if (pts.size() >= 2) {
                D::AddPolyline(dl, pts.data(), static_cast<int>(pts.size()), IM_COL32(210, 210, 210, 255),
                               ImGui::ImDrawFlags_Closed, 2.f);
            }
            for (std::size_t i = 0; i < pts.size(); ++i) {
                const bool dragged = s_dragOwner == id && static_cast<int>(i) == s_dragIndex;
                D::AddCircleFilled(dl, pts[i], dragged ? 6.f : 4.f,
                                   dragged ? IM_COL32(255, 180, 60, 255) : IM_COL32(255, 255, 255, 255), 12);
            }

            if (ImGui::Button(L("HUD_Poly_Add", "+ vertex").c_str()) &&
                static_cast<int>(poly.size()) < kPolygonMaxVertices && poly.size() >= 2) {
                // In the middle of the longest edge.
                std::size_t best = 0;
                float bestLen = -1.f;
                for (std::size_t i = 0; i < poly.size(); ++i) {
                    const auto& a = poly[i];
                    const auto& b = poly[(i + 1) % poly.size()];
                    const float len = std::hypot(b.x - a.x, b.y - a.y);
                    if (len > bestLen) {
                        bestLen = len;
                        best = i;
                    }
                }
                const auto& a = poly[best];
                const auto& b = poly[(best + 1) % poly.size()];
                poly.insert(poly.begin() + static_cast<std::ptrdiff_t>(best + 1),
                            ShapeVertex{(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f});
                changed = true;
            }
            ImGui::SameLine();
            if (ImGui::Button(L("HUD_Poly_Remove", "- vertex").c_str()) &&
                static_cast<int>(poly.size()) > kPolygonMinVertices) {
                poly.pop_back();
                changed = true;
            }

            ImGui::PopID();
            return changed;
        }

        bool ElementBlock(const char* id, ElementStyle& e) {
            bool changed = false;
            ImGui::PushID(id);

            int shape = static_cast<int>(e.shape);
            if (ComboOf(L("HUD_Shape", "Shape"), shape,
                        {L("HUD_Shape_Circle", "Circle"), L("HUD_Shape_Rounded", "Rounded"),
                         L("HUD_Shape_Polygon", "Polygon")})) {
                e.shape = static_cast<Shape>(std::clamp(shape, 0, kShapeCount - 1));
                changed = true;
            }
            changed |= Number(L("HUD_Radius", "Radius"), e.radius, Range::kRadiusMin, Range::kRadiusMax, Step::Whole);
            if (e.shape == Shape::Rounded) {
                changed |= Number(L("HUD_CornerSize", "Corner size"), e.cornerSize, 0.f, e.radius, Step::Tenth);
            }
            changed |= Number(L("HUD_RingWidth", "Ring width"), e.ringWidth, 0.f, Range::kRingWidthMax, Step::Tenth);
            changed |= Color(L("HUD_BgColor", "Background"), e.bgColor);
            changed |= Color(L("HUD_RingColor", "Ring"), e.ringColor);
            changed |= Number(L("HUD_IconSize", "Icon size"), e.iconSize, Range::kIconSizeMin, Range::kIconSizeMax);
            changed |= Number(L("HUD_IconOffsetX", "Icon offset X"), e.iconOffsetX, -Range::kIconOffsetMax,
                              Range::kIconOffsetMax);
            changed |= Number(L("HUD_IconOffsetY", "Icon offset Y"), e.iconOffsetY, -Range::kIconOffsetMax,
                              Range::kIconOffsetMax);
            if (e.shape == Shape::Polygon) changed |= PolygonEditor("poly", e.polygon);
            e.cornerSize = std::min(e.cornerSize, e.radius);

            ImGui::PopID();
            return changed;
        }
    }

    void Draw(bool& dirty) {
        // While this tab is drawn, the HUD shows as a preview (research R10).
        State::MarkPreview();

        HudStyle st = Style::Snapshot();
        bool changed = false;

        ImGui::TextDisabled("%s", L("HUD_PreviewNote", "The HUD is shown on screen while this tab is open.").c_str());

        ImGui::SeparatorText(L("HUD_Section_General", "General").c_str());
        changed |= Check(L("HUD_Enabled", "Show HUD"), st.enabled);
        // Spec 006: one icon set for the popup's hints and the bow mode hotkey, whatever device is in use.
        int icons = static_cast<int>(st.buttonIcons);
        if (ComboOf(L("HUD_ButtonIcons_Label", "Button icons"), icons,
                    {L("HUD_ButtonIcons_Keyboard", "Keyboard and mouse"), L("HUD_ButtonIcons_Xbox", "Xbox"),
                     L("HUD_ButtonIcons_PlayStation", "PlayStation")})) {
            st.buttonIcons = static_cast<ButtonIcons>(std::clamp(icons, 0, kButtonIconsCount - 1));
            changed = true;
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", L("HUD_ButtonIcons_Tip",
                                      "The buttons shown in the choose popup and under the bow. Keyboard and mouse "
                                      "shows the keyboard combo; Xbox and PlayStation show the controller combo.")
                                        .c_str());
        }
        ImGui::TextDisabled("%s", L("HUD_ShowWhen", "Show when:").c_str());
        changed |= Flag(L("HUD_Show_Always", "Always"), st, VisibilityFlag::Always);
        changed |= Flag(L("HUD_Show_BowMode", "Bow mode is active"), st, VisibilityFlag::BowModeActive);
        changed |= Flag(L("HUD_Show_Combat", "In combat"), st, VisibilityFlag::InCombat);
        changed |= Flag(L("HUD_Show_WeaponDrawn", "Weapon is drawn"), st, VisibilityFlag::WeaponDrawn);
        changed |= Check(L("HUD_ShowWithoutItems", "Show with no bow or arrows chosen"), st.showWithoutItems);
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", L("HUD_ShowWithoutItems_Tip",
                                      "Without this, the HUD stays hidden until a bow is chosen for the bow mode. "
                                      "With it, the empty elements and the count 0 are shown.")
                                        .c_str());
        }
        changed |= Number(L("HUD_FadeTime", "Fade time (s)"), st.fadeTime, 0.f, Range::kFadeTimeMax);

        ImGui::SeparatorText(L("HUD_Section_Position", "Position").c_str());
        int anchor = static_cast<int>(st.anchor);
        if (ComboOf(L("HUD_Anchor", "Anchor"), anchor,
                    {L("HUD_Anchor_TopLeft", "Top left"), L("HUD_Anchor_TopCenter", "Top center"),
                     L("HUD_Anchor_TopRight", "Top right"), L("HUD_Anchor_MiddleLeft", "Middle left"),
                     L("HUD_Anchor_Center", "Center"), L("HUD_Anchor_MiddleRight", "Middle right"),
                     L("HUD_Anchor_BottomLeft", "Bottom left"), L("HUD_Anchor_BottomCenter", "Bottom center"),
                     L("HUD_Anchor_BottomRight", "Bottom right")})) {
            st.anchor = static_cast<Anchor>(std::clamp(anchor, 0, kAnchorCount - 1));
            changed = true;
        }
        changed |= Number(L("HUD_OffsetX", "Offset X"), st.offsetX, -Range::kOffsetMax, Range::kOffsetMax, Step::Whole);
        changed |= Number(L("HUD_OffsetY", "Offset Y"), st.offsetY, -Range::kOffsetMax, Range::kOffsetMax, Step::Whole);
        changed |= Number(L("HUD_Scale", "Scale"), st.scale, Range::kScaleMin, Range::kScaleMax);
        changed |= Number(L("HUD_ArrowOffsetX", "Arrows offset X"), st.arrowOffsetX, -Range::kArrowOffsetMax,
                          Range::kArrowOffsetMax);
        changed |= Number(L("HUD_ArrowOffsetY", "Arrows offset Y"), st.arrowOffsetY, -Range::kArrowOffsetMax,
                          Range::kArrowOffsetMax);
        changed |= Check(L("HUD_ArrowOnTop", "Arrows on top of the bow"), st.drawArrowOnTop);

        ImGui::SeparatorText(L("HUD_Section_Bow", "Bow").c_str());
        changed |= ElementBlock("bow", st.bow);

        ImGui::SeparatorText(L("HUD_Section_Arrows", "Arrows").c_str());
        changed |= ElementBlock("arrows", st.arrow);

        // Sections repeat labels ("Size", "Offset X", "Offset Y", "Scale", colors): each one gets its own ID scope, or
        // ImGui gives the repeated fields the same ID and their - / + buttons (and color pickers) stop answering.
        ImGui::SeparatorText(L("HUD_Section_Number", "Arrow count").c_str());
        ImGui::PushID("number");
        changed |= Number(L("HUD_NumberSize", "Size"), st.number.size, Range::kNumberSizeMin, Range::kNumberSizeMax, Step::Whole);
        changed |= Color(L("HUD_NumberColor", "Color"), st.number.color);
        changed |= Color(L("HUD_NumberZeroColor", "Color with no arrows"), st.number.zeroColor);
        changed |= Number(L("HUD_NumberOffsetY", "Offset Y"), st.number.offsetY, -Range::kNumberOffsetMax,
                          Range::kNumberOffsetMax);
        changed |= Number(L("HUD_NumberGap", "Gap above the icon"), st.number.gap, 0.f, Range::kNumberGapMax, Step::Whole);
        changed |= Check(L("HUD_Shadow", "Shadow"), st.number.shadow);
        if (st.number.shadow) {
            changed |= Color(L("HUD_ShadowColor", "Shadow color"), st.number.shadowColor);
            changed |= Number(L("HUD_ShadowOffsetX", "Shadow offset X"), st.number.shadowOffsetX,
                              -Range::kShadowOffsetMax, Range::kShadowOffsetMax, Step::Whole);
            changed |= Number(L("HUD_ShadowOffsetY", "Shadow offset Y"), st.number.shadowOffsetY,
                              -Range::kShadowOffsetMax, Range::kShadowOffsetMax, Step::Whole);
        }
        ImGui::PopID();

        // Spec 006: the bow mode hotkey under the bow element.
        ImGui::SeparatorText(L("HUD_Section_ActivationHint", "Bow mode hotkey").c_str());
        ImGui::PushID("activationHint");
        changed |= Check(L("HUD_ActivationHintEnabled", "Show the bow mode hotkey"), st.activationHint.enabled);
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", L("HUD_ActivationHintEnabled_Tip",
                                      "Shows the key or combo that activates the bow mode under the bow, with the "
                                      "icons chosen in \"Button icons\".")
                                        .c_str());
        }
        if (st.activationHint.enabled) {
            changed |= Number(L("HUD_ActivationHintScale", "Size"), st.activationHint.scale,
                              Range::kActivationHintScaleMin, Range::kActivationHintScaleMax);
            changed |= Number(L("HUD_ActivationHintOffsetX", "Offset X"), st.activationHint.offsetX,
                              -Range::kActivationHintOffsetMax, Range::kActivationHintOffsetMax, Step::Whole);
            changed |= Number(L("HUD_ActivationHintOffsetY", "Offset Y"), st.activationHint.offsetY,
                              -Range::kActivationHintOffsetMax, Range::kActivationHintOffsetMax, Step::Whole);
        }
        ImGui::PopID();

        ImGui::SeparatorText(L("HUD_Section_Icons", "Icons").c_str());
        changed |= Color(L("HUD_TintColor", "Tint"), st.iconColor.tintColor);
        changed |= Number(L("HUD_TintStrength", "Tint strength"), st.iconColor.tintStrength, 0.f, 1.f);
        changed |= NumberByte(L("HUD_Saturation", "Saturation"), st.iconColor.saturation);
        changed |= NumberByte(L("HUD_Brightness", "Brightness"), st.iconColor.brightness);
        changed |= NumberByte(L("HUD_IconAlpha", "Opacity"), st.iconColor.alpha);

        ImGui::SeparatorText(L("HUD_Section_Font", "Font").c_str());
        static std::array<char, 512> s_fontPath{};  // NOSONAR
        static std::uint32_t s_fontRevision = ~0u;  // NOSONAR
        if (!ImGui::IsAnyItemActive() && s_fontRevision != st.revision) {
            std::strncpy(s_fontPath.data(), st.font.path.c_str(), s_fontPath.size() - 1);
            s_fontRevision = st.revision;
        }
        ImGui::SetNextItemWidth(kItemWidth * 1.8f);
        ImGui::InputText(L("HUD_FontPath", "Font file").c_str(), s_fontPath.data(), s_fontPath.size());
        if (ImGui::IsItemDeactivatedAfterEdit() && st.font.path != s_fontPath.data()) {
            st.font.path = s_fontPath.data();
            changed = true;
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", L("HUD_FontPath_Tip",
                                      "Relative paths start at the game folder (.\\Data\\...) or at Data\\SKSE\\Plugins.")
                                        .c_str());
        }

        // Spec 006 (FR-016, contract popup-style-ini.md): the choose popup. Open: the popup is previewed on screen.
        if (ImGui::CollapsingHeader(L("HUD_Section_Popup", "Choose popup (inventory)").c_str())) {
            Popup::MarkPreview();
            ImGui::PushID("popup");
            changed |= Number(L("HUD_PopupScale_Label", "Scale"), st.popup.scale, Range::kPopupScaleMin,
                              Range::kPopupScaleMax);
            changed |= Number(L("HUD_PopupOffsetX_Label", "Offset X"), st.popup.offsetX, -Range::kPopupOffsetMax,
                              Range::kPopupOffsetMax, Step::Whole);
            changed |= Number(L("HUD_PopupOffsetY_Label", "Offset Y"), st.popup.offsetY, -Range::kPopupOffsetMax,
                              Range::kPopupOffsetMax, Step::Whole);
            changed |= Color(L("HUD_PopupHighlight_Label", "Highlight"), st.popup.highlightColor);
            changed |= Color(L("HUD_PopupHoverFill_Label", "Hover fill"), st.popup.hoverFillColor);
            changed |= Color(L("HUD_PopupBackdrop_Label", "Backdrop"), st.popup.backdropColor);
            changed |= Color(L("HUD_PopupActive_Label", "Active set"), st.popup.activeColor);
            ImGui::PopID();
        }

        // Spec 007 (contract wheel-style-ini.md, "Aba HUD"): the in-game wheel. Open: the wheel is previewed on screen.
        if (ImGui::CollapsingHeader(L("HUD_Section_Wheel", "Wheel (in game)").c_str())) {
            Wheel::MarkPreview();
            ImGui::PushID("wheel");
            changed |= Number(L("HUD_WheelScale_Label", "Scale"), st.wheel.scale, Range::kPopupScaleMin,
                              Range::kPopupScaleMax);
            changed |= Number(L("HUD_WheelOffsetX_Label", "Offset X"), st.wheel.offsetX, -Range::kPopupOffsetMax,
                              Range::kPopupOffsetMax, Step::Whole);
            changed |= Number(L("HUD_WheelOffsetY_Label", "Offset Y"), st.wheel.offsetY, -Range::kPopupOffsetMax,
                              Range::kPopupOffsetMax, Step::Whole);
            changed |= Color(L("HUD_WheelActive_Label", "Active set"), st.wheel.activeColor);
            changed |= Color(L("HUD_WheelHighlight_Label", "Highlight"), st.wheel.highlightColor);
            changed |= Color(L("HUD_WheelHoverFill_Label", "Hover fill"), st.wheel.hoverFillColor);
            changed |= Color(L("HUD_WheelBackdrop_Label", "Backdrop"), st.wheel.backdropColor);
            ImGui::PopID();
        }

        ImGui::Spacing();
        ImGui::Separator();
        if (ImGui::Button(L("HUD_RestoreDefaults", "Restore defaults").c_str())) {
            st = Style::Defaults();
            changed = true;
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", L("HUD_RestoreDefaults_Tip",
                                      "Puts every HUD setting back to its default. Click \"Apply changes\" to save.")
                                        .c_str());
        }

        if (changed) {
            Style::Edit([&st](HudStyle& live) { live = st; });
            dirty = true;
        }
    }
}
