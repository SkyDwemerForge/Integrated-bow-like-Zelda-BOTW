#include "UI/HudFont.h"

#include <imgui_impl_dx11.h>

#include <chrono>
#include <cstring>
#include <filesystem>
#include <cmath>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "PCH.h"

namespace IntegratedBow::Hud::Font {
    namespace {
        using Clock = std::chrono::steady_clock;

        constexpr float kSettleSec = 0.3f;
        // The atlas holds the font at twice the asked size, so it can be drawn smaller (FR-014a) or on a 1440p/4K
        // screen without blurring.
        constexpr float kAtlasFactor = 2.f;

        // Only what the count uses: space, "-", ".", digits and "k" (research R13).
        constexpr ImWchar kRanges[] = {0x0020, 0x0020, 0x002D, 0x002E, 0x0030, 0x0039, 0x006B, 0x006B, 0};
        // Spec 006: texts (hints, messages, item names). Latin with its supplement and extensions, Greek, Cyrillic,
        // general punctuation. A glyph the font lacks is drawn as "?".
        constexpr ImWchar kTextRanges[] = {0x0020, 0x024F, 0x0370, 0x03FF, 0x0400, 0x052F, 0x2000, 0x206F, 0};
        // The text atlas size: drawn smaller or a little larger without blurring much.
        constexpr float kTextAtlasPx = 48.f;

        struct Built {
            std::string path;
            float px = 0.f;
            bool operator==(const Built&) const = default;
        };

        Built g_built;
        Built g_pending;
        bool g_hasPending = false;
        Clock::time_point g_pendingSince{};
        ImFont* g_font = nullptr;
        ImFont* g_textFont = nullptr;
        std::string g_describe = "default";

        Built Wanted(const HudStyle& style) {
            return {style.font.path, std::round(style.number.size * style.scale * kAtlasFactor)};
        }

        std::vector<unsigned char> ReadFile(const std::filesystem::path& path) {
            std::error_code ec;
            if (!std::filesystem::exists(path, ec)) return {};
            std::ifstream file(path, std::ios::binary);
            return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
        }

        void Build(const Built& wanted, bool invalidateDevice) {
            auto& io = ImGui::GetIO();
            io.Fonts->Clear();

            const auto path = Style::ResolveDataPath(wanted.path);
            const auto data = ReadFile(path);
            const float px = std::max(wanted.px, 8.f);
            g_font = nullptr;
            g_textFont = nullptr;
            // The atlas owns (and frees) each copy of the data: the file buffer can go away after Build.
            const auto addFromData = [&io, &data](float size, const ImWchar* ranges) -> ImFont* {
                if (data.empty()) return nullptr;
                ImFontConfig cfg;
                cfg.FontDataOwnedByAtlas = true;
                void* copy = IM_ALLOC(data.size());
                std::memcpy(copy, data.data(), data.size());
                return io.Fonts->AddFontFromMemoryTTF(copy, static_cast<int>(data.size()), size, &cfg, ranges);
            };
            g_font = addFromData(px, kRanges);
            g_textFont = addFromData(kTextAtlasPx, kTextRanges);
            if (!g_textFont) {
                ImFontConfig cfg;
                cfg.SizePixels = kTextAtlasPx;
                g_textFont = io.Fonts->AddFontDefault(&cfg);
            }
            if (!g_font) {
                spdlog::warn("[HUD] font not found or unreadable ({}), using ImGui's default font", path.string());
                ImFontConfig cfg;
                cfg.SizePixels = px;
                g_font = io.Fonts->AddFontDefault(&cfg);
                g_describe = "default";
            } else {
                g_describe = path.string();
            }
            io.Fonts->Build();
            if (invalidateDevice) ImGui_ImplDX11_InvalidateDeviceObjects();

            g_built = wanted;
            BOW_DEBUG_LOG("[HUD] font atlas built: {} at {} px, {}x{}", g_describe, px, io.Fonts->TexWidth,
                          io.Fonts->TexHeight);
        }
    }

    void LoadFromStyle(const HudStyle& style) {
        Build(Wanted(style), false);
        g_hasPending = false;
    }

    void RebuildIfNeeded(const HudStyle& style) {
        if (!ImGui::GetCurrentContext()) return;

        const Built wanted = Wanted(style);
        if (wanted == g_built) {
            g_hasPending = false;
            return;
        }

        const auto now = Clock::now();
        if (!g_hasPending || !(wanted == g_pending)) {
            g_pending = wanted;
            g_pendingSince = now;
            g_hasPending = true;
            return;
        }
        if (std::chrono::duration<float>(now - g_pendingSince).count() < kSettleSec) return;

        Build(wanted, true);
        g_hasPending = false;
    }

    ImFont* NumberFont() { return g_font; }

    ImFont* TextFont() { return g_textFont; }

    const char* Describe() { return g_describe.c_str(); }
}
