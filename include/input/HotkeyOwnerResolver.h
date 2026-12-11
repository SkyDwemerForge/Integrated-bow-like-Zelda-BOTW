#pragma once
#include <array>
#include <cstdint>

#include "Input/HotkeyCombo.h"

// Spec 006 (research R7, contract popup-input.md §3, data-model "OwnerResolverState"): in the inventory, with the
// popup closed, decides which hotkey fires this frame. Reduced port of Integrated Magics' QuickBindResolver, for two
// owners. Pure: no game types.
namespace BowInput {
    enum class Owner : std::uint8_t { Popup = 0, Activation = 1 };

    [[nodiscard]] constexpr std::uint8_t OwnerBit(Owner o) noexcept {
        return static_cast<std::uint8_t>(1u << static_cast<unsigned>(o));
    }

    struct OwnerResolverState {
        // Owners whose hotkey was complete last frame.
        std::uint8_t wasDown{0};
        // Owners whose hotkey completed while a longer hotkey that contains it can still complete.
        std::uint8_t pending{0};
        std::array<float, 2> pendingSecs{};
    };

    inline constexpr float kOwnerPendingSec = 0.3f;

    [[nodiscard]] OwnerResolverState& GetOwnerResolver() noexcept;

    // The owners that fire this frame, as OwnerBit flags:
    // - among hotkeys completed together, the longest wins (compared only between combos of the same device); an
    //   identical combo completing together goes to the popup (FR-020);
    // - a hotkey contained in a longer one waits up to kOwnerPendingSec, or its release, for the longer one.
    // With `active` false (outside the inventory, or the popup open), nothing fires and pending owners drop.
    // `isDown(int code)` reads the key state.
    template <class DownFn>
    [[nodiscard]] std::uint8_t ResolveOwners(OwnerResolverState& st, bool active, float dt, const HotkeyBinding& popup,
                                             const HotkeyBinding& activation, DownFn&& isDown);

    void ResetOwners(OwnerResolverState& st) noexcept;

    namespace detail {
        struct OwnerDown {
            bool kb{false};
            bool gp{false};
        };

        [[nodiscard]] std::uint8_t ResolveOwnersImpl(OwnerResolverState& st, bool active, float dt,
                                                     const HotkeyBinding& popup, const HotkeyBinding& activation,
                                                     OwnerDown popupDown, OwnerDown activationDown);
    }

    template <class DownFn>
    std::uint8_t ResolveOwners(OwnerResolverState& st, bool active, float dt, const HotkeyBinding& popup,
                               const HotkeyBinding& activation, DownFn&& isDown) {
        const detail::OwnerDown p{ComboDown(popup.kb, isDown), ComboDown(popup.gp, isDown)};
        const detail::OwnerDown a{ComboDown(activation.kb, isDown), ComboDown(activation.gp, isDown)};
        return detail::ResolveOwnersImpl(st, active, dt, popup, activation, p, a);
    }
}
