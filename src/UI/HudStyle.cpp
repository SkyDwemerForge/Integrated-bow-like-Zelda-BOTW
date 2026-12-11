#include "UI/HudStyle.h"

#include <SimpleIni.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <mutex>
#include <numbers>
#include <optional>
#include <string_view>
#include <system_error>

#include "Config/ConfigPath.h"
#include "PCH.h"

namespace IntegratedBow::Hud::Style {
    namespace {
        std::mutex g_mutex;          // NOSONAR
        HudStyle g_style = [] {     // NOSONAR
            return Defaults();
        }();

        constexpr std::string_view kAnchorNames[kAnchorCount] = {
            "TopLeft", "TopCenter", "TopRight", "MiddleLeft", "Center", "MiddleRight", "BottomLeft", "BottomCenter",
            "BottomRight"};
        constexpr std::string_view kShapeNames[kShapeCount] = {"Circle", "Rounded", "Polygon"};
        constexpr std::string_view kButtonIconsNames[kButtonIconsCount] = {"Keyboard", "Xbox", "PlayStation"};

        std::string Trim(std::string_view s) {
            const auto first = s.find_first_not_of(" \t\r\n");
            if (first == std::string_view::npos) return {};
            const auto last = s.find_last_not_of(" \t\r\n");
            return std::string{s.substr(first, last - first + 1)};
        }

        bool EqualsNoCase(std::string_view a, std::string_view b) {
            return a.size() == b.size() && std::ranges::equal(a, b, [](char x, char y) {
                       return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
                   });
        }

        std::optional<float> ParseFloat(std::string_view s) {
            float v = 0.f;
            const auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
            if (ec != std::errc{} || end != s.data() + s.size() || !std::isfinite(v)) return std::nullopt;
            return v;
        }

        std::optional<int> ParseInt(std::string_view s) {
            int v = 0;
            const auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
            if (ec != std::errc{} || end != s.data() + s.size()) return std::nullopt;
            return v;
        }

        std::optional<std::uint32_t> ParseColor(std::string_view s) {
            if (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s.remove_prefix(2);
            if (!s.empty() && (s.back() == 'u' || s.back() == 'U')) s.remove_suffix(1);
            if (s.empty() || s.size() > 8) return std::nullopt;
            std::uint32_t v = 0;
            const auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), v, 16);
            if (ec != std::errc{} || end != s.data() + s.size()) return std::nullopt;
            return v;
        }

        std::optional<bool> ParseBool(std::string_view s) {
            if (EqualsNoCase(s, "true") || s == "1") return true;
            if (EqualsNoCase(s, "false") || s == "0") return false;
            return std::nullopt;
        }

        // Reads one ini value at a time. A key that is missing keeps the default silently; a key that is present but
        // invalid keeps the default and logs one warning (FR-018).
        class Reader {
        public:
            explicit Reader(const CSimpleIniA& ini) : ini_(ini) {}

            void Float(const char* section, const char* key, float& out, float lo, float hi) const {
                const auto raw = Raw(section, key);
                if (!raw) return;
                const auto v = ParseFloat(*raw);
                if (!v || *v < lo || *v > hi) return Warn(section, key, *raw);
                out = *v;
            }

            void Byte(const char* section, const char* key, std::uint8_t& out) const {
                const auto raw = Raw(section, key);
                if (!raw) return;
                const auto v = ParseInt(*raw);
                if (!v || *v < 0 || *v > 255) return Warn(section, key, *raw);
                out = static_cast<std::uint8_t>(*v);
            }

            void Color(const char* section, const char* key, std::uint32_t& out) const {
                const auto raw = Raw(section, key);
                if (!raw) return;
                const auto v = ParseColor(*raw);
                if (!v) return Warn(section, key, *raw);
                out = *v;
            }

            void Bool(const char* section, const char* key, bool& out) const {
                const auto raw = Raw(section, key);
                if (!raw) return;
                const auto v = ParseBool(*raw);
                if (!v) return Warn(section, key, *raw);
                out = *v;
            }

            void Flag(const char* section, const char* key, HudStyle& st, VisibilityFlag flag) const {
                bool on = st.Has(flag);
                Bool(section, key, on);
                st.Set(flag, on);
            }

            void String(const char* section, const char* key, std::string& out) const {
                const auto raw = Raw(section, key);
                if (!raw) return;
                if (raw->empty()) return Warn(section, key, *raw);
                out = *raw;
            }

            template <class E, std::size_t N>
            void Enum(const char* section, const char* key, E& out, const std::string_view (&names)[N]) const {
                const auto raw = Raw(section, key);
                if (!raw) return;
                for (std::size_t i = 0; i < N; ++i) {
                    if (EqualsNoCase(*raw, names[i])) {
                        out = static_cast<E>(i);
                        return;
                    }
                }
                if (const auto n = ParseInt(*raw); n && *n >= 0 && static_cast<std::size_t>(*n) < N) {
                    out = static_cast<E>(*n);
                    return;
                }
                Warn(section, key, *raw);
            }

            void Polygon(const char* section, std::vector<ShapeVertex>& out) const {
                const auto rawCount = Raw(section, "PolygonCount");
                if (!rawCount) return;
                const auto count = ParseInt(*rawCount);
                if (!count || *count < kPolygonMinVertices || *count > kPolygonMaxVertices) {
                    return Warn(section, "PolygonCount", *rawCount);
                }

                std::vector<ShapeVertex> verts;
                verts.reserve(static_cast<std::size_t>(*count));
                for (int i = 0; i < *count; ++i) {
                    const auto key = std::format("V{}", i);
                    const auto raw = Raw(section, key.c_str());
                    if (!raw) continue;
                    const auto comma = raw->find(',');
                    const auto x = comma == std::string::npos ? std::nullopt : ParseFloat(Trim(raw->substr(0, comma)));
                    const auto y = comma == std::string::npos ? std::nullopt : ParseFloat(Trim(raw->substr(comma + 1)));
                    if (!x || !y || std::abs(*x) > 1.f || std::abs(*y) > 1.f) {
                        Warn(section, key.c_str(), *raw);
                        continue;
                    }
                    verts.push_back({*x, *y});
                }

                if (static_cast<int>(verts.size()) < kPolygonMinVertices) {
                    spdlog::warn("[HUD] styles.ini [{}] polygon has fewer than {} valid vertices, using default",
                                 section, kPolygonMinVertices);
                    return;
                }
                out = std::move(verts);
            }

        private:
            std::optional<std::string> Raw(const char* section, const char* key) const {
                const char* v = ini_.GetValue(section, key, nullptr);
                if (!v) return std::nullopt;
                return Trim(v);
            }

            static void Warn(const char* section, const char* key, std::string_view value) {
                spdlog::warn("[HUD] styles.ini [{}] {} = '{}' invalid, using default", section, key, value);
            }

            const CSimpleIniA& ini_;
        };

        void ReadElement(const Reader& r, const char* section, ElementStyle& e) {
            r.Enum(section, "Shape", e.shape, kShapeNames);
            r.Float(section, "Radius", e.radius, Range::kRadiusMin, Range::kRadiusMax);
            r.Float(section, "CornerSize", e.cornerSize, 0.f, Range::kRadiusMax);
            e.cornerSize = std::min(e.cornerSize, e.radius);
            r.Color(section, "BgColor", e.bgColor);
            r.Color(section, "RingColor", e.ringColor);
            r.Float(section, "RingWidth", e.ringWidth, 0.f, Range::kRingWidthMax);
            r.Float(section, "IconSize", e.iconSize, Range::kIconSizeMin, Range::kIconSizeMax);
            r.Float(section, "IconOffsetX", e.iconOffsetX, -Range::kIconOffsetMax, Range::kIconOffsetMax);
            r.Float(section, "IconOffsetY", e.iconOffsetY, -Range::kIconOffsetMax, Range::kIconOffsetMax);
            r.Polygon(section, e.polygon);
        }

        std::string FormatFloat(float v) { return std::format("{:.6f}", v); }
        std::string FormatColor(std::uint32_t c) { return std::format("0x{:08X}u", c); }
        const char* FormatBool(bool b) { return b ? "true" : "false"; }

        void WriteElement(CSimpleIniA& ini, const char* section, const ElementStyle& e) {
            ini.SetValue(section, "Shape", std::string{kShapeNames[static_cast<int>(e.shape)]}.c_str());
            ini.SetValue(section, "Radius", FormatFloat(e.radius).c_str());
            ini.SetValue(section, "CornerSize", FormatFloat(e.cornerSize).c_str());
            ini.SetValue(section, "BgColor", FormatColor(e.bgColor).c_str());
            ini.SetValue(section, "RingColor", FormatColor(e.ringColor).c_str());
            ini.SetValue(section, "RingWidth", FormatFloat(e.ringWidth).c_str());
            ini.SetValue(section, "IconSize", FormatFloat(e.iconSize).c_str());
            ini.SetValue(section, "IconOffsetX", FormatFloat(e.iconOffsetX).c_str());
            ini.SetValue(section, "IconOffsetY", FormatFloat(e.iconOffsetY).c_str());
            ini.SetValue(section, "PolygonCount", std::to_string(e.polygon.size()).c_str());
            for (std::size_t i = 0; i < e.polygon.size(); ++i) {
                const auto key = std::format("V{}", i);
                const auto value = std::format("{:.6f},{:.6f}", e.polygon[i].x, e.polygon[i].y);
                ini.SetValue(section, key.c_str(), value.c_str());
            }
        }
    }

    std::vector<ShapeVertex> RegularPolygon(int n) {
        n = std::clamp(n, kPolygonMinVertices, kPolygonMaxVertices);
        std::vector<ShapeVertex> out;
        out.reserve(static_cast<std::size_t>(n));
        for (int i = 0; i < n; ++i) {
            const float a = 2.f * std::numbers::pi_v<float> * static_cast<float>(i) / static_cast<float>(n);
            out.push_back({std::sin(a), -std::cos(a)});
        }
        return out;
    }

    std::vector<ShapeVertex> Star(int points, float inner) {
        points = std::clamp(points, 3, kPolygonMaxVertices / 2);
        inner = std::clamp(inner, 0.1f, 1.f);
        const int n = points * 2;
        std::vector<ShapeVertex> out;
        out.reserve(static_cast<std::size_t>(n));
        for (int i = 0; i < n; ++i) {
            const float a = 2.f * std::numbers::pi_v<float> * static_cast<float>(i) / static_cast<float>(n);
            const float r = (i % 2 == 0) ? 1.f : inner;
            out.push_back({r * std::sin(a), -r * std::cos(a)});
        }
        return out;
    }

    HudStyle Defaults() {
        HudStyle s;
        s.bow.polygon = RegularPolygon(16);

        s.arrow.radius = 24.f;
        s.arrow.cornerSize = 6.f;
        s.arrow.bgColor = 0xE60F161Eu;
        s.arrow.ringWidth = 2.f;
        s.arrow.iconSize = 0.75f;
        s.arrow.iconOffsetY = 0.35f;
        s.arrow.polygon = RegularPolygon(16);
        return s;
    }

    HudStyle Snapshot() {
        std::scoped_lock lock(g_mutex);
        return g_style;
    }

    void Edit(const std::function<void(HudStyle&)>& fn) {
        std::scoped_lock lock(g_mutex);
        const auto revision = g_style.revision;
        fn(g_style);
        g_style.revision = revision + 1;
    }

    std::filesystem::path FilePath() { return GetThisDllDir() / "IntegratedBow_Styles.ini"; }

    namespace {
        // Where styles.ini lived before (Data/SKSE/Plugins/IntegratedBow/styles.ini). Read only when the new file is
        // missing; saving always writes FilePath().
        std::filesystem::path LegacyFilePath() { return GetThisDllDir() / "IntegratedBow" / "styles.ini"; }
    }

    std::filesystem::path ResolveDataPath(const std::string& path) {
        const std::filesystem::path p{path};
        if (p.is_absolute()) return p;
        std::error_code ec;
        if (std::filesystem::exists(p, ec)) return p;
        return GetThisDllDir() / p;
    }

    void Load() {
        HudStyle st = Defaults();

        auto path = FilePath();
        std::error_code ec;
        if (!std::filesystem::exists(path, ec) && std::filesystem::exists(LegacyFilePath(), ec)) {
            spdlog::info("[HUD] {} not found, reading the old {}", path.string(), LegacyFilePath().string());
            path = LegacyFilePath();
        }
        if (!std::filesystem::exists(path, ec)) {
            spdlog::info("[HUD] styles.ini not found ({}), using defaults", path.string());
        } else {
            CSimpleIniA ini;
            ini.SetUnicode();
            if (const SI_Error rc = ini.LoadFile(path.string().c_str()); rc < 0) {
                spdlog::warn("[HUD] styles.ini could not be read ({}), using defaults", static_cast<int>(rc));
            } else {
                const Reader r{ini};
                r.Bool("General", "Enabled", st.enabled);
                r.Enum("General", "ButtonIcons", st.buttonIcons, kButtonIconsNames);
                r.Flag("General", "ShowAlways", st, VisibilityFlag::Always);
                r.Flag("General", "ShowBowModeActive", st, VisibilityFlag::BowModeActive);
                r.Flag("General", "ShowInCombat", st, VisibilityFlag::InCombat);
                r.Flag("General", "ShowWeaponDrawn", st, VisibilityFlag::WeaponDrawn);
                r.Float("General", "FadeTime", st.fadeTime, 0.f, Range::kFadeTimeMax);
                r.Bool("General", "ShowWithoutItems", st.showWithoutItems);

                r.Enum("Layout", "Anchor", st.anchor, kAnchorNames);
                r.Float("Layout", "OffsetX", st.offsetX, -Range::kOffsetMax, Range::kOffsetMax);
                r.Float("Layout", "OffsetY", st.offsetY, -Range::kOffsetMax, Range::kOffsetMax);
                r.Float("Layout", "Scale", st.scale, Range::kScaleMin, Range::kScaleMax);
                r.Float("Layout", "ArrowOffsetX", st.arrowOffsetX, -Range::kArrowOffsetMax, Range::kArrowOffsetMax);
                r.Float("Layout", "ArrowOffsetY", st.arrowOffsetY, -Range::kArrowOffsetMax, Range::kArrowOffsetMax);
                r.Bool("Layout", "ArrowOnTop", st.drawArrowOnTop);

                ReadElement(r, "Bow", st.bow);
                ReadElement(r, "Arrows", st.arrow);

                r.Float("Number", "Size", st.number.size, Range::kNumberSizeMin, Range::kNumberSizeMax);
                r.Color("Number", "Color", st.number.color);
                r.Color("Number", "ZeroColor", st.number.zeroColor);
                r.Float("Number", "OffsetY", st.number.offsetY, -Range::kNumberOffsetMax, Range::kNumberOffsetMax);
                r.Float("Number", "Gap", st.number.gap, 0.f, Range::kNumberGapMax);
                r.Bool("Number", "Shadow", st.number.shadow);
                r.Color("Number", "ShadowColor", st.number.shadowColor);
                r.Float("Number", "ShadowOffsetX", st.number.shadowOffsetX, -Range::kShadowOffsetMax,
                        Range::kShadowOffsetMax);
                r.Float("Number", "ShadowOffsetY", st.number.shadowOffsetY, -Range::kShadowOffsetMax,
                        Range::kShadowOffsetMax);

                r.Color("Icons", "TintColor", st.iconColor.tintColor);
                r.Float("Icons", "TintStrength", st.iconColor.tintStrength, 0.f, 1.f);
                r.Byte("Icons", "Saturation", st.iconColor.saturation);
                r.Byte("Icons", "Brightness", st.iconColor.brightness);
                r.Byte("Icons", "Alpha", st.iconColor.alpha);

                r.String("Font", "Path", st.font.path);

                // Spec 006: the choose popup.
                r.Float("Popup", "Scale", st.popup.scale, Range::kPopupScaleMin, Range::kPopupScaleMax);
                r.Float("Popup", "OffsetX", st.popup.offsetX, -Range::kPopupOffsetMax, Range::kPopupOffsetMax);
                r.Float("Popup", "OffsetY", st.popup.offsetY, -Range::kPopupOffsetMax, Range::kPopupOffsetMax);
                r.Color("Popup", "HighlightColor", st.popup.highlightColor);
                r.Color("Popup", "HoverFillColor", st.popup.hoverFillColor);
                r.Color("Popup", "BackdropColor", st.popup.backdropColor);
                r.Color("Popup", "ActiveColor", st.popup.activeColor);

                // Spec 007: the in-game wheel.
                r.Float("Wheel", "Scale", st.wheel.scale, Range::kPopupScaleMin, Range::kPopupScaleMax);
                r.Float("Wheel", "OffsetX", st.wheel.offsetX, -Range::kPopupOffsetMax, Range::kPopupOffsetMax);
                r.Float("Wheel", "OffsetY", st.wheel.offsetY, -Range::kPopupOffsetMax, Range::kPopupOffsetMax);
                r.Color("Wheel", "ActiveColor", st.wheel.activeColor);
                r.Color("Wheel", "HighlightColor", st.wheel.highlightColor);
                r.Color("Wheel", "HoverFillColor", st.wheel.hoverFillColor);
                r.Color("Wheel", "BackdropColor", st.wheel.backdropColor);

                // Spec 006: the activation hotkey under the bow element.
                r.Bool("ActivationHint", "Enabled", st.activationHint.enabled);
                r.Float("ActivationHint", "Scale", st.activationHint.scale, Range::kActivationHintScaleMin,
                        Range::kActivationHintScaleMax);
                r.Float("ActivationHint", "OffsetX", st.activationHint.offsetX, -Range::kActivationHintOffsetMax,
                        Range::kActivationHintOffsetMax);
                r.Float("ActivationHint", "OffsetY", st.activationHint.offsetY, -Range::kActivationHintOffsetMax,
                        Range::kActivationHintOffsetMax);
                spdlog::info("[HUD] styles.ini loaded ({})", path.string());
            }
        }

        std::scoped_lock lock(g_mutex);
        st.revision = g_style.revision + 1;
        g_style = std::move(st);
    }

    void Save() {
        const HudStyle st = Snapshot();

        CSimpleIniA ini;
        ini.SetUnicode();

        ini.SetValue("General", "Enabled", FormatBool(st.enabled));
        ini.SetValue("General", "ButtonIcons",
                     std::string{kButtonIconsNames[static_cast<int>(st.buttonIcons)]}.c_str());
        ini.SetValue("General", "ShowAlways", FormatBool(st.Has(VisibilityFlag::Always)));
        ini.SetValue("General", "ShowBowModeActive", FormatBool(st.Has(VisibilityFlag::BowModeActive)));
        ini.SetValue("General", "ShowInCombat", FormatBool(st.Has(VisibilityFlag::InCombat)));
        ini.SetValue("General", "ShowWeaponDrawn", FormatBool(st.Has(VisibilityFlag::WeaponDrawn)));
        ini.SetValue("General", "FadeTime", FormatFloat(st.fadeTime).c_str());
        ini.SetValue("General", "ShowWithoutItems", FormatBool(st.showWithoutItems));

        ini.SetValue("Layout", "Anchor", std::string{kAnchorNames[static_cast<int>(st.anchor)]}.c_str());
        ini.SetValue("Layout", "OffsetX", FormatFloat(st.offsetX).c_str());
        ini.SetValue("Layout", "OffsetY", FormatFloat(st.offsetY).c_str());
        ini.SetValue("Layout", "Scale", FormatFloat(st.scale).c_str());
        ini.SetValue("Layout", "ArrowOffsetX", FormatFloat(st.arrowOffsetX).c_str());
        ini.SetValue("Layout", "ArrowOffsetY", FormatFloat(st.arrowOffsetY).c_str());
        ini.SetValue("Layout", "ArrowOnTop", FormatBool(st.drawArrowOnTop));

        WriteElement(ini, "Bow", st.bow);
        WriteElement(ini, "Arrows", st.arrow);

        ini.SetValue("Number", "Size", FormatFloat(st.number.size).c_str());
        ini.SetValue("Number", "Color", FormatColor(st.number.color).c_str());
        ini.SetValue("Number", "ZeroColor", FormatColor(st.number.zeroColor).c_str());
        ini.SetValue("Number", "OffsetY", FormatFloat(st.number.offsetY).c_str());
        ini.SetValue("Number", "Gap", FormatFloat(st.number.gap).c_str());
        ini.SetValue("Number", "Shadow", FormatBool(st.number.shadow));
        ini.SetValue("Number", "ShadowColor", FormatColor(st.number.shadowColor).c_str());
        ini.SetValue("Number", "ShadowOffsetX", FormatFloat(st.number.shadowOffsetX).c_str());
        ini.SetValue("Number", "ShadowOffsetY", FormatFloat(st.number.shadowOffsetY).c_str());

        ini.SetValue("Icons", "TintColor", FormatColor(st.iconColor.tintColor).c_str());
        ini.SetValue("Icons", "TintStrength", FormatFloat(st.iconColor.tintStrength).c_str());
        ini.SetValue("Icons", "Saturation", std::to_string(st.iconColor.saturation).c_str());
        ini.SetValue("Icons", "Brightness", std::to_string(st.iconColor.brightness).c_str());
        ini.SetValue("Icons", "Alpha", std::to_string(st.iconColor.alpha).c_str());

        ini.SetValue("Font", "Path", st.font.path.c_str());

        ini.SetValue("Popup", "Scale", FormatFloat(st.popup.scale).c_str());
        ini.SetValue("Popup", "OffsetX", FormatFloat(st.popup.offsetX).c_str());
        ini.SetValue("Popup", "OffsetY", FormatFloat(st.popup.offsetY).c_str());
        ini.SetValue("Popup", "HighlightColor", FormatColor(st.popup.highlightColor).c_str());
        ini.SetValue("Popup", "HoverFillColor", FormatColor(st.popup.hoverFillColor).c_str());
        ini.SetValue("Popup", "BackdropColor", FormatColor(st.popup.backdropColor).c_str());
        ini.SetValue("Popup", "ActiveColor", FormatColor(st.popup.activeColor).c_str());

        ini.SetValue("Wheel", "Scale", FormatFloat(st.wheel.scale).c_str());
        ini.SetValue("Wheel", "OffsetX", FormatFloat(st.wheel.offsetX).c_str());
        ini.SetValue("Wheel", "OffsetY", FormatFloat(st.wheel.offsetY).c_str());
        ini.SetValue("Wheel", "ActiveColor", FormatColor(st.wheel.activeColor).c_str());
        ini.SetValue("Wheel", "HighlightColor", FormatColor(st.wheel.highlightColor).c_str());
        ini.SetValue("Wheel", "HoverFillColor", FormatColor(st.wheel.hoverFillColor).c_str());
        ini.SetValue("Wheel", "BackdropColor", FormatColor(st.wheel.backdropColor).c_str());

        ini.SetValue("ActivationHint", "Enabled", FormatBool(st.activationHint.enabled));
        ini.SetValue("ActivationHint", "Scale", FormatFloat(st.activationHint.scale).c_str());
        ini.SetValue("ActivationHint", "OffsetX", FormatFloat(st.activationHint.offsetX).c_str());
        ini.SetValue("ActivationHint", "OffsetY", FormatFloat(st.activationHint.offsetY).c_str());

        const auto path = FilePath();
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        if (const SI_Error rc = ini.SaveFile(path.string().c_str()); rc < 0) {
            spdlog::warn("[HUD] styles.ini could not be written ({}): {}", path.string(), static_cast<int>(rc));
        } else {
            spdlog::info("[HUD] styles.ini saved ({})", path.string());
        }
    }
}
