#pragma once
#include <algorithm>
#include <array>
#include <cstddef>

// Hotkey combos split by device (spec 006, research R8, data-model "HotkeyBinding"). Pure header: no game types, so the
// config, the input code and the menu tab can all use it.
//
// Codes are the unified codes of Input/InputState.h: keyboard scan code 0..255, mouse button 256..265, gamepad button
// 266 + index (index 0..15). The ini stores the gamepad index, not the unified code (contract config-ini.md).
namespace BowInput {
    using Combo = std::array<int, 3>;

    inline constexpr int kComboEmptyKey = -1;
    inline constexpr int kKeyboardCodeMax = 255;
    inline constexpr int kMouseCodeFirst = 256;
    inline constexpr int kMouseCodeLast = 265;
    inline constexpr int kGamepadCodeFirst = 266;
    inline constexpr int kGamepadIndexCount = 16;

    struct HotkeyBinding {
        Combo kb{kComboEmptyKey, kComboEmptyKey, kComboEmptyKey};
        Combo gp{kComboEmptyKey, kComboEmptyKey, kComboEmptyKey};
    };

    [[nodiscard]] constexpr bool IsKeyboardOrMouseCode(int code) noexcept {
        return code >= 0 && code <= kMouseCodeLast;
    }

    [[nodiscard]] constexpr bool IsGamepadCode(int code) noexcept {
        return code >= kGamepadCodeFirst && code < kGamepadCodeFirst + kGamepadIndexCount;
    }

    // Gamepad index 0..15 to the unified code, or -1.
    [[nodiscard]] constexpr int GamepadIndexToUnified(int idx) noexcept {
        return (idx >= 0 && idx < kGamepadIndexCount) ? kGamepadCodeFirst + idx : kComboEmptyKey;
    }

    // Unified gamepad code to its index 0..15, or -1.
    [[nodiscard]] constexpr int UnifiedToGamepadIndex(int code) noexcept {
        return IsGamepadCode(code) ? code - kGamepadCodeFirst : kComboEmptyKey;
    }

    // A keyboard/mouse field: -1 (empty), scan code 0..255 or mouse 256..265. A gamepad code becomes -1 (FR-022a).
    [[nodiscard]] constexpr int SanitizeKb(int v) noexcept { return IsKeyboardOrMouseCode(v) ? v : kComboEmptyKey; }

    // A gamepad field: -1 (empty) or button index 0..15. Any other value becomes -1 (FR-022a).
    [[nodiscard]] constexpr int SanitizeGpIndex(int v) noexcept {
        return (v >= 0 && v < kGamepadIndexCount) ? v : kComboEmptyKey;
    }

    [[nodiscard]] constexpr bool ComboContains(const Combo& c, int code) noexcept {
        if (code < 0) return false;
        return std::ranges::any_of(c, [code](int v) { return v == code; });
    }

    [[nodiscard]] constexpr bool ComboEmpty(const Combo& c) noexcept {
        return std::ranges::all_of(c, [](int v) { return v < 0; });
    }

    // The set of keys of a combo: sorted, without -1, a repeated key counted once.
    struct ComboKeys {
        std::array<int, 3> keys{};
        std::size_t count = 0;

        [[nodiscard]] constexpr bool Has(int code) const noexcept {
            for (std::size_t i = 0; i < count; ++i)
                if (keys[i] == code) return true;
            return false;
        }
    };

    [[nodiscard]] constexpr ComboKeys ComboKeySet(const Combo& c) noexcept {
        ComboKeys out;
        for (const int v : c) {
            if (v < 0 || out.Has(v)) continue;
            out.keys[out.count++] = v;
        }
        std::sort(out.keys.begin(), out.keys.begin() + static_cast<std::ptrdiff_t>(out.count));
        return out;
    }

    [[nodiscard]] constexpr int ComboLength(const Combo& c) noexcept { return static_cast<int>(ComboKeySet(c).count); }

    // Same set of keys, in any order; both combos non empty.
    [[nodiscard]] constexpr bool ComboSameKeys(const Combo& a, const Combo& b) noexcept {
        const auto ka = ComboKeySet(a);
        const auto kb = ComboKeySet(b);
        if (ka.count == 0 || ka.count != kb.count) return false;
        for (std::size_t i = 0; i < ka.count; ++i)
            if (ka.keys[i] != kb.keys[i]) return false;
        return true;
    }

    // `outer` is a strict superset of `inner` (inner non empty).
    [[nodiscard]] constexpr bool ComboStrictSubset(const Combo& inner, const Combo& outer) noexcept {
        const auto ks = ComboKeySet(inner);
        const auto kb = ComboKeySet(outer);
        if (ks.count == 0 || ks.count >= kb.count) return false;
        for (std::size_t i = 0; i < ks.count; ++i)
            if (!kb.Has(ks.keys[i])) return false;
        return true;
    }

    // Every key of a non empty combo is down. `isDown(int code)` reads the key state.
    template <class DownFn>
    [[nodiscard]] bool ComboDown(const Combo& c, DownFn&& isDown) {
        if (ComboEmpty(c)) return false;
        return std::ranges::all_of(c, [&](int v) { return v < 0 || isDown(v); });
    }

    [[nodiscard]] constexpr bool BindingContains(const HotkeyBinding& b, int code) noexcept {
        return ComboContains(b.kb, code) || ComboContains(b.gp, code);
    }
}
