#include "Config/Config.h"

#include <SimpleIni.h>

#include <algorithm>
#include <string>

#include "Config/ConfigPath.h"
#include "Input/HotkeyCombo.h"
#include "PCH.h"

using namespace std::string_literals;

namespace {
    int _getInt(CSimpleIniA& ini, const char* sec, const char* k, int defVal) {
        const char* v = ini.GetValue(sec, k, nullptr);
        if (!v) return defVal;
        char* end = nullptr;
        const long d = std::strtol(v, &end, 10);
        return (end && *end == '\0') ? static_cast<int>(d) : defVal;
    }

    std::string _getStr(CSimpleIniA& ini, const char* sec, const char* k, const char* defVal) {
        const char* v = ini.GetValue(sec, k, nullptr);
        return v ? std::string{v} : std::string{defVal};
    }

    bool _getBool(CSimpleIniA& ini, const char* sec, const char* k, bool defVal) {
        const char* v = ini.GetValue(sec, k, nullptr);
        if (!v) return defVal;
        return (std::strcmp(v, "true") == 0 || std::strcmp(v, "1") == 0);
    }

    constexpr const char* kKbKeys[3] = {"KeyboardScanCode1", "KeyboardScanCode2", "KeyboardScanCode3"};
    constexpr const char* kGpKeys[3] = {"GamepadButton1", "GamepadButton2", "GamepadButton3"};

    // Spec 006 (contract config-ini.md): a missing section keeps the defaults; in a present section a missing or
    // non integer key is -1 (empty). Every value goes through the device check (FR-022a).
    void _loadCombo(CSimpleIniA& ini, const char* sec, IntegratedBow::ComboConfig& out, const std::array<int, 3>& kbDef,
                    const std::array<int, 3>& gpDef) {
        if (!ini.GetSection(sec)) {
            out.Set(kbDef, gpDef);
            return;
        }
        std::array<int, 3> kb{};
        std::array<int, 3> gp{};
        for (std::size_t i = 0; i < 3; ++i) {
            kb[i] = BowInput::SanitizeKb(_getInt(ini, sec, kKbKeys[i], -1));
            gp[i] = BowInput::SanitizeGpIndex(_getInt(ini, sec, kGpKeys[i], -1));
        }
        out.Set(kb, gp);
    }

    void _saveCombo(CSimpleIniA& ini, const char* sec, const IntegratedBow::ComboConfig& in) {
        const auto kb = in.Kb();
        const auto gp = in.Gp();
        for (std::size_t i = 0; i < 3; ++i) {
            ini.SetLongValue(sec, kKbKeys[i], static_cast<long>(kb[i]));
            ini.SetLongValue(sec, kGpKeys[i], static_cast<long>(gp[i]));
        }
    }
}

namespace IntegratedBow {
    std::filesystem::path BowConfig::IniPath() {
        const auto& base = GetThisDllDir();
        return base / "IntegratedBow.ini";
    }

    void BowConfig::Load() {
        CSimpleIniA ini;
        ini.SetUnicode();
        const auto path = IniPath();
        if (SI_Error rc = ini.LoadFile(path.string().c_str()); rc < 0) {
            return;
        }

        const auto modeStr = _getStr(ini, "Input", "Mode", "Hold");
        BowMode newMode = BowMode::Hold;
        if (_stricmp(modeStr.c_str(), "Press") == 0) {
            newMode = BowMode::Press;
        } else if (_stricmp(modeStr.c_str(), "Smart") == 0) {
            newMode = BowMode::Smart;
        }
        mode.store(newMode, std::memory_order_relaxed);

        // Spec 006 (FR-022c): the old mixed combo is not converted; the activation hotkey starts from its defaults.
        _loadCombo(ini, "ActivationInput", activation, kActivationKbDefault, kActivationGpDefault);
        _loadCombo(ini, "PopupInput", popup, kPopupKbDefault, kPopupGpDefault);
        if (ini.GetValue("Input", "ScanCode1", nullptr) || ini.GetValue("Input", "ScanCode2", nullptr) ||
            ini.GetValue("Input", "ScanCode3", nullptr)) {
            spdlog::info("[Config] old [Input] ScanCode1..3 ignored; activation hotkey reset to defaults (spec 006)");
        }

        {
            bool autoDraw = true;

            if (const char* v = ini.GetValue("Input", "AutoDrawEnabled", nullptr); !v) {
                v = ini.GetValue("Bow", "AutoDrawEnabled", nullptr);
                if (!v) {
                    autoDrawEnabled.store(autoDraw, std::memory_order_relaxed);
                } else {
                    autoDraw = (std::strcmp(v, "true") == 0 || std::strcmp(v, "1") == 0);
                    autoDrawEnabled.store(autoDraw, std::memory_order_relaxed);
                }
            } else {
                autoDraw = (std::strcmp(v, "true") == 0 || std::strcmp(v, "1") == 0);
                autoDrawEnabled.store(autoDraw, std::memory_order_relaxed);
            }
        }

        {
            float delay = sheathedDelaySeconds.load(std::memory_order_relaxed);

            const char* delayStr = ini.GetValue("Input", "SheathedDelaySeconds", nullptr);
            if (!delayStr) {
                delayStr = ini.GetValue("Bow", "SheathedDelaySeconds", nullptr);
            }

            if (delayStr) {
                char* end = nullptr;
                const float v = std::strtof(delayStr, &end);
                if (end && *end == '\0' && v >= 0.0f) {
                    delay = v;
                }
            }

            sheathedDelaySeconds.store(delay, std::memory_order_relaxed);
        }

        hideEquippedFromJsonPatch = _getBool(ini, "Patches", "HideEquippedFromJsonPatch", false);
        BlockUnequip = _getBool(ini, "Patches", "BlockPatch", false);
        skipEquipBowAnimationPatch.store(_getBool(ini, "Patches", "SkipEquipBowAnimationPatch", false),
                                         std::memory_order_relaxed);
        skipEquipReturnToMeleePatch.store(_getBool(ini, "Patches", "SkipEquipReturnToMeleePatch", false),
                                          std::memory_order_relaxed);
        requireExclusiveHotkeyPatch.store(_getBool(ini, "Patches", "RequireExclusiveHotkeyPatch", false),
                                          std::memory_order_relaxed);

        {
            // Spec 007 (FR-027): a value out of 1..8 goes to the nearest limit, logged once.
            const int raw = _getInt(ini, "Sets", "Count", kDefaultSets);
            const int count = std::clamp(raw, kMinSets, kMaxSets);
            if (count != raw) {
                spdlog::info("[Config] [Sets] Count={} out of 1..8, using {}", raw, count);
            }
            setCount.store(count, std::memory_order_relaxed);
        }
    }

    void BowConfig::Save() const {
        using enum BowMode;
        CSimpleIniA ini;
        ini.SetUnicode();
        const auto path = IniPath();
        ini.LoadFile(path.string().c_str());

        const auto m = mode.load(std::memory_order_relaxed);
        const char* modeStr = nullptr;
        switch (m) {
            case Press:
                modeStr = "Press";
                break;
            case Smart:
                modeStr = "Smart";
                break;
            case Hold:
            default:
                modeStr = "Hold";
                break;
        }

        ini.SetValue("Input", "Mode", modeStr);
        // Spec 006: the old mixed combo is gone; its keys are deleted on save (FR-022c).
        ini.Delete("Input", "ScanCode1");
        ini.Delete("Input", "ScanCode2");
        ini.Delete("Input", "ScanCode3");
        _saveCombo(ini, "ActivationInput", activation);
        _saveCombo(ini, "PopupInput", popup);
        ini.SetBoolValue("Input", "AutoDrawEnabled", autoDrawEnabled.load(std::memory_order_relaxed));
        ini.SetDoubleValue("Input", "SheathedDelaySeconds",
                           static_cast<double>(sheathedDelaySeconds.load(std::memory_order_relaxed)));
        ini.SetBoolValue("Patches", "HideEquippedFromJsonPatch", hideEquippedFromJsonPatch);
        ini.SetBoolValue("Patches", "BlockPatch", BlockUnequip);
        ini.SetBoolValue("Patches", "SkipEquipBowAnimationPatch",
                         skipEquipBowAnimationPatch.load(std::memory_order_relaxed));
        ini.SetBoolValue("Patches", "SkipEquipReturnToMeleePatch",
                         skipEquipReturnToMeleePatch.load(std::memory_order_relaxed));
        // Keys no code reads any more: an old INI loses them on the next save. CancelHoldExitDelayOnAttackPatch is the
        // spec 003 option (spec 004, research R13); NoLeftBlockPatch is from an older version.
        ini.Delete("Patches", "CancelHoldExitDelayOnAttackPatch");
        ini.Delete("Patches", "NoLeftBlockPatch");
        ini.SetBoolValue("Patches", "RequireExclusiveHotkeyPatch",
                         requireExclusiveHotkeyPatch.load(std::memory_order_relaxed));
        ini.SetLongValue("Sets", "Count",
                         static_cast<long>(std::clamp(setCount.load(std::memory_order_relaxed), kMinSets, kMaxSets)));

        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        ini.SaveFile(path.string().c_str());
    }

    BowConfig& GetBowConfig() {
        static BowConfig g{};  // NOSONAR: Static state
        return g;
    }
}
