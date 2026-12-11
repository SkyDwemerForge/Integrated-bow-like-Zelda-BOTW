#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <string>

namespace IntegratedBow {
    enum class BowMode : std::uint32_t {
        Hold = 0,
        Press = 1,
        Smart = 2,
    };

    // A hotkey as two combos of up to 3 keys (spec 006, research R8): `kb` = keyboard scan code or mouse button
    // 256..265, `gp` = gamepad button index 0..15. -1 = empty field.
    struct ComboConfig {
        std::array<std::atomic<int>, 3> kb;
        std::array<std::atomic<int>, 3> gp;

        ComboConfig(std::array<int, 3> kbDefault, std::array<int, 3> gpDefault) noexcept { Set(kbDefault, gpDefault); }

        void Set(const std::array<int, 3>& kbValues, const std::array<int, 3>& gpValues) noexcept {
            for (std::size_t i = 0; i < 3; ++i) {
                kb[i].store(kbValues[i], std::memory_order_relaxed);
                gp[i].store(gpValues[i], std::memory_order_relaxed);
            }
        }

        [[nodiscard]] std::array<int, 3> Kb() const noexcept {
            return {kb[0].load(std::memory_order_relaxed), kb[1].load(std::memory_order_relaxed),
                    kb[2].load(std::memory_order_relaxed)};
        }

        [[nodiscard]] std::array<int, 3> Gp() const noexcept {
            return {gp[0].load(std::memory_order_relaxed), gp[1].load(std::memory_order_relaxed),
                    gp[2].load(std::memory_order_relaxed)};
        }
    };

    inline constexpr std::array<int, 3> kActivationKbDefault{0x2F, -1, -1};  // V
    inline constexpr std::array<int, 3> kActivationGpDefault{-1, -1, -1};
    inline constexpr std::array<int, 3> kPopupKbDefault{0x23, -1, -1};  // H
    inline constexpr std::array<int, 3> kPopupGpDefault{9, 8, -1};      // RB + LB

    // Spec 007: how many bow and arrow sets the popup and the wheel show (FR-002, research R4).
    inline constexpr int kMinSets = 1;
    inline constexpr int kMaxSets = 8;
    inline constexpr int kDefaultSets = 4;

    struct BowConfig {
        std::atomic<BowMode> mode{BowMode::Hold};

        // Spec 006: the bow mode hotkey (activation; Quick Choose in the inventory) and the choose popup hotkey.
        ComboConfig activation{kActivationKbDefault, kActivationGpDefault};
        ComboConfig popup{kPopupKbDefault, kPopupGpDefault};

        std::atomic<std::uint32_t> chosenBowFormID{0};
        std::atomic<std::uint16_t> chosenBowUniqueID{0};
        std::atomic<std::uint32_t> preferredArrowFormID{0};

        // Spec 007: number of visible sets, 1..8 ([Sets] Count). Written by the General tab, read by the main thread.
        std::atomic<int> setCount{kDefaultSets};

        std::atomic<bool> autoDrawEnabled{true};
        std::atomic<float> sheathedDelaySeconds{1.0f};
        bool hideEquippedFromJsonPatch = false;
        bool BlockUnequip = false;
        std::atomic_bool skipEquipBowAnimationPatch{false};
        std::atomic_bool skipEquipReturnToMeleePatch{false};
        std::atomic_bool requireExclusiveHotkeyPatch{false};

        void Load();
        void Save() const;

    private:
        static std::filesystem::path IniPath();
    };

    BowConfig& GetBowConfig();
}
