#include "UI/HudIcons.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <map>
#include <system_error>
#include <unordered_map>
#include <utility>

#include "Config/ConfigPath.h"
#include "PCH.h"
#include "UI/IconDecodeWorker.h"
#include "UI/SvgDecode.h"
#include "UI/WheelerIconName.h"

// The only translation unit with the nanosvg implementation (research R4).
#define NANOSVG_IMPLEMENTATION
#define NANOSVG_ALL_COLOR_KEYWORDS
#include "nanosvg.h"
#define NANOSVGRAST_IMPLEMENTATION
#include "nanosvgrast.h"

namespace IntegratedBow::Hud {

    bool DecodeSvgFile(const char* path, int targetSize, DecodedSvg& out) {
        auto* svg = nsvgParseFromFile(path, "px", 96.0f);
        if (!svg) return false;

        const float svgW = svg->width;
        const float svgH = svg->height;
        if (svgW <= 0.f || svgH <= 0.f) {
            nsvgDelete(svg);
            return false;
        }

        float scale = 1.f;
        int w = 0;
        int h = 0;
        if (targetSize > 0) {
            scale = static_cast<float>(targetSize) / std::max(svgW, svgH);
            w = targetSize;
            h = targetSize;
        } else {
            w = static_cast<int>(svgW);
            h = static_cast<int>(svgH);
        }
        if (w <= 0 || h <= 0) {
            nsvgDelete(svg);
            return false;
        }

        auto* rast = nsvgCreateRasterizer();
        if (!rast) {
            nsvgDelete(svg);
            return false;
        }

        out.rgba.assign(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4u, 0);
        const float tx = (static_cast<float>(w) - svgW * scale) * 0.5f;
        const float ty = (static_cast<float>(h) - svgH * scale) * 0.5f;
        nsvgRasterize(rast, svg, tx, ty, scale, out.rgba.data(), w, h, w * 4);
        nsvgDelete(svg);
        nsvgDeleteRasterizer(rast);

        out.width = w;
        out.height = h;
        return true;
    }
}

namespace IntegratedBow::Hud::Icons {
    namespace {
        enum class BuiltinId : std::uint8_t { Bow = 0, Crossbow, Arrow, Bolt, Count };
        constexpr std::array<const char*, 4> kBuiltinFiles = {"bow.svg", "crossbow.svg", "arrow.svg", "bolt.svg"};

        enum class ItemState : std::uint8_t { Queued, Ready, Failed };

        struct ItemIcon {
            ItemState state{ItemState::Queued};
            IconKey key;
            std::size_t candidate{0};
            Image image;
        };

        constexpr std::size_t kMaxUploadsPerFrame = 2;

        ID3D11Device* g_device = nullptr;                 // NOSONAR
        ID3D11DeviceContext* g_context = nullptr;         // NOSONAR
        std::array<Image, 4> g_builtins{};                // NOSONAR
        // std::map keeps node addresses stable for the Image pointers handed to the drawer.
        std::map<std::uint32_t, ItemIcon> g_items;        // NOSONAR
        // Runtime FormID -> Wheeler icon path. Built at kDataLoaded, read-only afterward (main thread).
        std::unordered_map<std::uint32_t, std::string> g_wheelerIndex;  // NOSONAR
        // Lower-cased keyword editor ID -> Wheeler KWD_ icon path. Same lifetime as g_wheelerIndex.
        std::unordered_map<std::string, std::string> g_wheelerKeywordIndex;  // NOSONAR

        bool g_gradeApplied = false;
        IconColorStyle g_grade{};

        const char* SourceName(IconSource s) {
            switch (s) {
                case IconSource::Wheeler:
                    return "wheeler";
                case IconSource::WheelerKeyword:
                    return "wheeler keyword";
                default:
                    return "builtin";
            }
        }

        std::string ToLowerAscii(std::string_view s) {
            std::string out{s};
            for (auto& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return out;
        }

        void Release(Image& image) {
            if (image.srv) {
                image.srv->Release();
                image.srv = nullptr;
            }
        }

        bool CreateTexture(const DecodedSvg& px, Image& out) {
            if (!g_device || px.width <= 0 || px.height <= 0 || px.rgba.empty()) return false;

            D3D11_TEXTURE2D_DESC desc{};
            desc.Width = static_cast<UINT>(px.width);
            desc.Height = static_cast<UINT>(px.height);
            desc.MipLevels = 1;
            desc.ArraySize = 1;
            desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            desc.SampleDesc.Count = 1;
            desc.Usage = D3D11_USAGE_DEFAULT;
            desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

            D3D11_SUBRESOURCE_DATA sub{};
            sub.pSysMem = px.rgba.data();
            sub.SysMemPitch = static_cast<UINT>(px.width * 4);

            ID3D11Texture2D* tex = nullptr;
            if (FAILED(g_device->CreateTexture2D(&desc, &sub, &tex)) || !tex) return false;

            D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};
            srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
            srvDesc.Texture2D.MipLevels = 1;

            ID3D11ShaderResourceView* srv = nullptr;
            const HRESULT hr = g_device->CreateShaderResourceView(tex, &srvDesc, &srv);
            tex->Release();
            if (FAILED(hr) || !srv) return false;

            Release(out);
            out.srv = srv;
            out.width = px.width;
            out.height = px.height;
            out.source = px.rgba;
            return true;
        }

        // Port of Integrated Magics' UpdateImageColorGrading: recolors from the kept source pixels.
        void Recolor(Image& image, const IconColorStyle& c) {
            if (!image.valid() || image.source.empty() || !g_context) return;

            const float tintAlpha = static_cast<float>((c.tintColor >> 24) & 0xFF) / 255.f;
            const float tintMix = tintAlpha * std::clamp(c.tintStrength, 0.f, 1.f);
            const float tintR = static_cast<float>(c.tintColor & 0xFF) / 255.f;
            const float tintG = static_cast<float>((c.tintColor >> 8) & 0xFF) / 255.f;
            const float tintB = static_cast<float>((c.tintColor >> 16) & 0xFF) / 255.f;
            const float saturationScale = static_cast<float>(c.saturation) / 255.f;
            const float brightnessScale = static_cast<float>(c.brightness) / 128.f;

            std::vector<unsigned char> pixels = image.source;
            for (std::size_t i = 0; i + 3 < pixels.size(); i += 4) {
                float r = static_cast<float>(pixels[i]) / 255.f;
                float g = static_cast<float>(pixels[i + 1]) / 255.f;
                float b = static_cast<float>(pixels[i + 2]) / 255.f;
                const float gray = r * 0.299f + g * 0.587f + b * 0.114f;
                r = std::lerp(gray, r, saturationScale);
                g = std::lerp(gray, g, saturationScale);
                b = std::lerp(gray, b, saturationScale);
                r = std::clamp(std::lerp(r, tintR, tintMix) * brightnessScale, 0.f, 1.f);
                g = std::clamp(std::lerp(g, tintG, tintMix) * brightnessScale, 0.f, 1.f);
                b = std::clamp(std::lerp(b, tintB, tintMix) * brightnessScale, 0.f, 1.f);
                pixels[i] = static_cast<unsigned char>(r * 255.f + .5f);
                pixels[i + 1] = static_cast<unsigned char>(g * 255.f + .5f);
                pixels[i + 2] = static_cast<unsigned char>(b * 255.f + .5f);
            }

            ID3D11Resource* resource = nullptr;
            image.srv->GetResource(&resource);
            if (!resource) return;
            ID3D11Texture2D* texture = nullptr;
            const HRESULT hr = resource->QueryInterface(IID_PPV_ARGS(&texture));
            resource->Release();
            if (FAILED(hr) || !texture) return;
            g_context->UpdateSubresource(texture, 0, nullptr, pixels.data(), static_cast<UINT>(image.width * 4), 0);
            texture->Release();
        }

        void Submit(std::uint32_t formID, const ItemIcon& item) {
            IconDecodeWorker::Submit({formID, item.key.candidates[item.candidate].path, kIconPx});
        }
    }

    std::filesystem::path IconDir() { return GetThisDllDir() / "wheeler" / "resources" / "icons"; }

    void InitBuiltins(ID3D11Device* device, ID3D11DeviceContext* context) {
        g_device = device;
        g_context = context;

        for (std::size_t i = 0; i < kBuiltinFiles.size(); ++i) {
            const auto path = IconDir() / kBuiltinFiles[i];
            DecodedSvg px;
            if (!DecodeSvgFile(path.string().c_str(), kIconPx, px) || !CreateTexture(px, g_builtins[i])) {
                spdlog::warn("[HUD] default icon missing or unreadable (is Wheeler installed?): {}", path.string());
            }
        }
    }

    namespace {
        // [device][action]: keyboard and mouse, Xbox, PlayStation; choose, clear, close. The files come from Wheeler
        // (a dependency of this mod), in SKSE/Plugins/wheeler/resources/key.
        constexpr const char* kButtonFiles[3][3] = {
            {"Mouse_Left_Key_Dark.svg", "Mouse_Right_Key_Dark.svg", "Esc_Key_Dark.svg"},
            {"XboxSeriesX_A.svg", "XboxSeriesX_B.svg", "XboxSeriesX_Y.svg"},
            {"PS5_Cross.svg", "PS5_Circle.svg", "PS5_Triangle.svg"},
        };
        constexpr const char* kButtonTexts[3][3] = {
            {"LMB", "RMB", "Esc"},
            {"A", "B", "Y"},
            {"X", "O", "/\\"},
        };
        constexpr int kButtonPx = 96;
        std::array<std::array<Image, 3>, 3> g_buttons{};  // NOSONAR
    }

    void InitButtons() {
        const auto dir = GetThisDllDir() / "wheeler" / "resources" / "key";
        int loaded = 0;
        for (std::size_t d = 0; d < 3; ++d) {
            for (std::size_t a = 0; a < 3; ++a) {
                const auto path = dir / kButtonFiles[d][a];
                DecodedSvg px;
                if (DecodeSvgFile(path.string().c_str(), kButtonPx, px) && CreateTexture(px, g_buttons[d][a])) {
                    ++loaded;
                } else {
                    spdlog::warn("[Popup] button icon missing or unreadable: {}", path.string());
                }
            }
        }
        if (loaded == 0) {
            spdlog::warn("[Popup] no button icon in {}: is Wheeler installed? The popup hints fall back to text",
                         dir.string());
        }
        spdlog::info("[Popup] {}/9 button icons loaded", loaded);
    }

    const Image* GetButtonIcon(ButtonIcon action, HintDevice device) {
        const auto& img = g_buttons[static_cast<std::size_t>(device)][static_cast<std::size_t>(action)];
        return img.valid() ? &img : nullptr;
    }

    const char* ButtonFallbackText(ButtonIcon action, HintDevice device) {
        return kButtonTexts[static_cast<std::size_t>(device)][static_cast<std::size_t>(action)];
    }

    namespace {
        constexpr int kMouseFirst = 256;
        constexpr int kGamepadFirst = 266;

        // The Wheeler file name (without "_Key_Dark.svg") of a keyboard scan code (DirectInput), or nullptr.
        const char* KeyboardIconName(int code) {
            static constexpr const char* kRow1 = "QWERTYUIOP";  // 0x10..0x19
            static constexpr const char* kRow2 = "ASDFGHJKL";   // 0x1E..0x26
            static constexpr const char* kRow3 = "ZXCVBNM";     // 0x2C..0x32
            static constexpr std::array<const char*, 26> kLetters = {"A", "B", "C", "D", "E", "F", "G", "H", "I",
                                                                     "J", "K", "L", "M", "N", "O", "P", "Q", "R",
                                                                     "S", "T", "U", "V", "W", "X", "Y", "Z"};
            static constexpr std::array<const char*, 10> kDigits = {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9"};
            static constexpr std::array<const char*, 12> kF = {"F1", "F2", "F3", "F4",  "F5",  "F6",
                                                               "F7", "F8", "F9", "F10", "F11", "F12"};
            const auto letter = [](char c) { return kLetters[static_cast<std::size_t>(c - 'A')]; };

            if (code >= 0x02 && code <= 0x0A) return kDigits[static_cast<std::size_t>(code - 0x01)];
            if (code >= 0x10 && code <= 0x19) return letter(kRow1[code - 0x10]);
            if (code >= 0x1E && code <= 0x26) return letter(kRow2[code - 0x1E]);
            if (code >= 0x2C && code <= 0x32) return letter(kRow3[code - 0x2C]);
            if (code >= 0x3B && code <= 0x44) return kF[static_cast<std::size_t>(code - 0x3B)];
            switch (code) {
                case 0x01:
                    return "Esc";
                case 0x0B:
                    return "0";
                case 0x0C:
                case 0x4A:
                    return "Minus";
                case 0x0D:
                case 0x4E:
                    return "Plus";
                case 0x0E:
                    return "Backspace";
                case 0x0F:
                    return "Tab";
                case 0x1A:
                    return "Bracket_Left";
                case 0x1B:
                    return "Bracket_Right";
                case 0x1C:
                case 0x9C:
                    return "Enter";
                case 0x1D:
                case 0x9D:
                    return "Ctrl";
                case 0x27:
                    return "Semicolon";
                case 0x2A:
                case 0x36:
                    return "Shift";
                case 0x35:
                case 0xB5:
                    return "Slash";
                case 0x37:
                    return "Asterisk";
                case 0x38:
                case 0xB8:
                    return "Alt";
                case 0x39:
                    return "Space";
                case 0x3A:
                    return "Caps_Lock";
                case 0x45:
                    return "Num_Lock";
                case 0x57:
                    return "F11";
                case 0x58:
                    return "F12";
                case 0xC7:
                    return "Home";
                case 0xC8:
                    return "Arrow_Up";
                case 0xC9:
                    return "Page_Up";
                case 0xCB:
                    return "Arrow_Left";
                case 0xCD:
                    return "Arrow_Right";
                case 0xCF:
                    return "End";
                case 0xD0:
                    return "Arrow_Down";
                case 0xD1:
                    return "Page_Down";
                case 0xD2:
                    return "Insert";
                case 0xD3:
                    return "Del";
                case 0xDB:
                case 0xDC:
                    return "Win";
                default:
                    return nullptr;
            }
        }

        // The text of a keyboard key with no Wheeler icon.
        std::string KeyboardText(int code) {
            if (code >= 0x47 && code <= 0x53) {
                static constexpr std::array<const char*, 13> kNumpad = {"7", "8", "9", "-", "4", "5", "6",
                                                                        "+", "1", "2", "3", "0", "."};
                return std::string{"Num "} + kNumpad[static_cast<std::size_t>(code - 0x47)];
            }
            switch (code) {
                case 0x28:
                    return "'";
                case 0x29:
                    return "~";
                case 0x2B:
                    return "\\";
                case 0x33:
                    return ",";
                case 0x34:
                    return ".";
                case 0x46:
                    return "ScrLk";
                case 0xC5:
                    return "Pause";
                default:
                    break;
            }
            if (const char* name = KeyboardIconName(code)) return name;
            return std::format("Key {}", code);
        }

        // Gamepad index 0..15 (InputUtil::GamepadIdToIndex): Wheeler file names and texts, Xbox then PlayStation.
        constexpr std::array<const char*, 16> kXboxFiles = {"XboxSeriesX_Dpad_Up",
                                                            "XboxSeriesX_Dpad_Down",
                                                            "XboxSeriesX_Dpad_Left",
                                                            "XboxSeriesX_Dpad_Right",
                                                            "XboxSeriesX_Menu",
                                                            "XboxSeriesX_View",
                                                            "XboxSeriesX_Left_Stick_Click",
                                                            "XboxSeriesX_Right_Stick_Click",
                                                            "XboxSeriesX_LB",
                                                            "XboxSeriesX_RB",
                                                            "XboxSeriesX_A",
                                                            "XboxSeriesX_B",
                                                            "XboxSeriesX_X",
                                                            "XboxSeriesX_Y",
                                                            "XboxSeriesX_LT",
                                                            "XboxSeriesX_RT"};
        constexpr std::array<const char*, 16> kPsFiles = {"PS5_Dpad_Up",
                                                          "PS5_Dpad_Down",
                                                          "PS5_Dpad_Left",
                                                          "PS5_Dpad_Right",
                                                          "PS5_Options_Alt",
                                                          "PS5_Share_Alt",
                                                          "PS5_Left_Stick_Click",
                                                          "PS5_Right_Stick_Click",
                                                          "PS5_L1",
                                                          "PS5_R1",
                                                          "PS5_Cross",
                                                          "PS5_Circle",
                                                          "PS5_Square",
                                                          "PS5_Triangle",
                                                          "PS5_L2",
                                                          "PS5_R2"};
        constexpr std::array<const char*, 16> kXboxTexts = {"Up", "Down", "Left", "Right", "Menu", "View", "LS", "RS",
                                                            "LB", "RB",   "A",    "B",     "X",    "Y",    "LT", "RT"};
        constexpr std::array<const char*, 16> kPsTexts = {"Up", "Down", "Left", "Right", "Options", "Share",
                                                          "L3", "R3",   "L1",   "R1",    "X",       "O",
                                                          "[]", "/\\",  "L2",   "R2"};

        // Wheeler file names to try for a key, best first. Empty: no icon.
        std::vector<std::string> KeyIconFiles(int code, HintDevice device) {
            if (code >= kGamepadFirst && code < kGamepadFirst + 16) {
                const auto i = static_cast<std::size_t>(code - kGamepadFirst);
                if (device == HintDevice::PlayStation) return {std::string{kPsFiles[i]} + ".svg"};
                std::vector<std::string> out{std::string{kXboxFiles[i]} + ".svg"};
                // Wheeler ships the RT icon as "XboxSeriesX_RTsvg.svg".
                if (i == 15) out.emplace_back("XboxSeriesX_RTsvg.svg");
                return out;
            }
            if (code >= kMouseFirst && code < kGamepadFirst) {
                switch (code - kMouseFirst) {
                    case 0:
                        return {"Mouse_Left_Key_Dark.svg"};
                    case 1:
                        return {"Mouse_Right_Key_Dark.svg"};
                    case 2:
                        return {"Mouse_Middle_Key_Dark.svg"};
                    default:
                        return {};
                }
            }
            if (const char* name = KeyboardIconName(code)) return {std::string{name} + "_Key_Dark.svg"};
            return {};
        }

        // File name -> texture; an invalid Image marks a file that failed, so it is not read again.
        std::unordered_map<std::string, Image> g_keyIcons;  // NOSONAR

        const Image* LoadKeyIcon(const std::string& file) {
            if (const auto it = g_keyIcons.find(file); it != g_keyIcons.end()) {
                return it->second.valid() ? &it->second : nullptr;
            }
            auto& img = g_keyIcons[file];
            const auto path = GetThisDllDir() / "wheeler" / "resources" / "key" / file;
            DecodedSvg px;
            std::error_code ec;
            if (!std::filesystem::is_regular_file(path, ec) || !DecodeSvgFile(path.string().c_str(), kButtonPx, px) ||
                !CreateTexture(px, img)) {
                BOW_DEBUG_LOG("[HUD] key icon missing or unreadable: {}", path.string());
                return nullptr;
            }
            return &img;
        }
    }

    const Image* GetKeyIcon(int code, HintDevice device) {
        if (!g_device) return nullptr;
        for (const auto& file : KeyIconFiles(code, device)) {
            if (const auto* img = LoadKeyIcon(file)) return img;
        }
        return nullptr;
    }

    std::string KeyText(int code, HintDevice device) {
        if (code >= kGamepadFirst && code < kGamepadFirst + 16) {
            const auto i = static_cast<std::size_t>(code - kGamepadFirst);
            return device == HintDevice::PlayStation ? kPsTexts[i] : kXboxTexts[i];
        }
        if (code >= kMouseFirst && code < kGamepadFirst) {
            static constexpr std::array<const char*, 10> kMouse = {"LMB", "RMB", "MMB", "M4",       "M5",
                                                                   "M6",  "M7",  "M8",  "Wheel Up", "Wheel Down"};
            return kMouse[static_cast<std::size_t>(code - kMouseFirst)];
        }
        return KeyboardText(code);
    }

    int BuiltinCount() {
        return static_cast<int>(std::ranges::count_if(g_builtins, [](const Image& i) { return i.valid(); }));
    }

    const Image* Builtin(WeaponKind kind) {
        const auto& img = g_builtins[static_cast<std::size_t>(kind == WeaponKind::Crossbow ? BuiltinId::Crossbow
                                                                                            : BuiltinId::Bow)];
        return img.valid() ? &img : nullptr;
    }

    const Image* Builtin(AmmoKind kind) {
        const auto& img =
            g_builtins[static_cast<std::size_t>(kind == AmmoKind::Bolt ? BuiltinId::Bolt : BuiltinId::Arrow)];
        return img.valid() ? &img : nullptr;
    }

    const Image* Get(const IconKey& key, const Image* fallback) {
        if (key.formID == 0 || key.candidates.empty()) return fallback;

        auto it = g_items.find(key.formID);
        if (it == g_items.end() || !(it->second.key == key)) {
            // First request for this item, or its files changed: start over from the best candidate.
            auto& item = g_items[key.formID];
            Release(item.image);
            item = ItemIcon{};
            item.key = key;
            Submit(key.formID, item);
            return fallback;
        }

        const auto& item = it->second;
        return item.state == ItemState::Ready && item.image.valid() ? &item.image : fallback;
    }

    void PumpUploads() {
        if (g_items.empty()) return;

        for (auto& r : IconDecodeWorker::Take(kMaxUploadsPerFrame)) {
            const auto it = g_items.find(r.formID);
            if (it == g_items.end()) continue;
            auto& item = it->second;
            // A result for a candidate this item no longer waits for (its key changed meanwhile).
            if (item.state != ItemState::Queued || item.candidate >= item.key.candidates.size() ||
                item.key.candidates[item.candidate].path != r.path) {
                continue;
            }

            [[maybe_unused]] const auto& candidate = item.key.candidates[item.candidate];
            if (r.ok && CreateTexture(r.image, item.image)) {
                if (g_gradeApplied) Recolor(item.image, g_grade);
                item.state = ItemState::Ready;
                BOW_DEBUG_LOG("[HUD] icon ready: form={:08X} source={} {} in {:.1f} ms", r.formID,
                              SourceName(candidate.source), r.path, r.ms);
                continue;
            }

            spdlog::warn("[HUD] icon {:08X} failed: {}", r.formID, r.path);
            ++item.candidate;
            if (item.candidate < item.key.candidates.size()) {
                Submit(r.formID, item);
            } else {
                item.state = ItemState::Failed;
            }
        }
    }

    void ApplyColorGrading(const IconColorStyle& color) {
        IconColorStyle wanted = color;
        wanted.alpha = 0;  // alpha is applied per vertex when drawing, not baked into the texture
        if (g_gradeApplied && wanted == g_grade) return;

        for (auto& img : g_builtins) Recolor(img, wanted);
        for (auto& [_, item] : g_items) {
            if (item.state == ItemState::Ready) Recolor(item.image, wanted);
        }
        g_grade = wanted;
        g_gradeApplied = true;
    }

    void IndexWheelerIcons() {
        g_wheelerIndex.clear();
        g_wheelerKeywordIndex.clear();

        const auto dir = GetThisDllDir() / "wheeler" / "resources" / "icons_custom";
        std::error_code ec;
        if (!std::filesystem::is_directory(dir, ec)) {
            BOW_DEBUG_LOG("[HUD] Wheeler icons: folder not found ({})", dir.string());
            return;
        }

        auto* dataHandler = RE::TESDataHandler::GetSingleton();
        if (!dataHandler) {
            spdlog::warn("[HUD] Wheeler icons: TESDataHandler not available");
            return;
        }

        // Sorted by lower-cased name, so the same file wins a duplicate at every start.
        std::vector<std::pair<std::string, std::filesystem::path>> files;
        for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
            std::error_code fileEc;
            if (!it->is_regular_file(fileEc)) continue;
            files.emplace_back(ToLowerAscii(it->path().filename().string()), it->path());
        }
        std::ranges::sort(files, {}, &std::pair<std::string, std::filesystem::path>::first);

        // Loaded plugins by lower-cased name, so a file may write the plugin name in any case.
        std::unordered_map<std::string, const RE::TESFile*> loaded;
        const auto addFiles = [&loaded](const RE::TESFile* const* list, std::size_t count) {
            if (!list) return;
            for (std::size_t i = 0; i < count; ++i) {
                if (const auto* file = list[i]) loaded.try_emplace(ToLowerAscii(file->GetFilename()), file);
            }
        };
        addFiles(dataHandler->GetLoadedMods(), dataHandler->GetLoadedModCount());
        addFiles(dataHandler->GetLoadedLightMods(), dataHandler->GetLoadedLightModCount());

        std::size_t ignored = 0;
        for (const auto& [lowerName, path] : files) {
            if (const auto keyword = ParseWheelerKeywordIconName(path.filename().string())) {
                // Any keyword: whether a bow or an ammo carries it is only known when its icon is resolved.
                g_wheelerKeywordIndex.try_emplace(ToLowerAscii(*keyword), path.string());
                continue;
            }
            const auto name = ParseWheelerIconName(path.filename().string());
            if (!name) {
                ++ignored;
                continue;
            }
            const auto plugin = loaded.find(ToLowerAscii(name->plugin));
            if (plugin == loaded.end()) {
                ++ignored;
                continue;
            }
            auto* form = dataHandler->LookupForm(name->localID, plugin->second->GetFilename());
            const auto* weap = form ? form->As<RE::TESObjectWEAP>() : nullptr;
            const bool isBowLike = weap && (weap->IsBow() || weap->IsCrossbow());
            if (!form || (!isBowLike && !form->As<RE::TESAmmo>())) {
                ++ignored;
                continue;
            }
            g_wheelerIndex.try_emplace(form->GetFormID(), path.string());
        }

        spdlog::info("[HUD] Wheeler icons: {} bow/ammo icons and {} keyword icons indexed, {} other files ignored ({})",
                     g_wheelerIndex.size(), g_wheelerKeywordIndex.size(), ignored, dir.string());
    }

    const std::string* FindWheelerIcon(std::uint32_t formID) {
        const auto it = g_wheelerIndex.find(formID);
        return it == g_wheelerIndex.end() ? nullptr : &it->second;
    }

    std::vector<std::string> FindWheelerKeywordIcons(const RE::TESForm* form) {
        std::vector<std::string> out;
        const auto* keywords = form ? form->As<RE::BGSKeywordForm>() : nullptr;
        if (!keywords || g_wheelerKeywordIndex.empty()) return out;

        for (const auto* keyword : keywords->GetKeywords()) {
            const char* editorID = keyword ? keyword->GetFormEditorID() : nullptr;
            if (!editorID || !*editorID) continue;
            const auto it = g_wheelerKeywordIndex.find(ToLowerAscii(editorID));
            if (it != g_wheelerKeywordIndex.end() && std::ranges::find(out, it->second) == out.end()) {
                out.push_back(it->second);
            }
        }
        return out;
    }
}
