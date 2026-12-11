#pragma once
#include <cstdint>

#include "Input/HotkeyCombo.h"
#include "Input/InputState.h"
#include "PCH.h"

namespace BowInput {
    inline constexpr int kMaxComboKeys = 3;

    struct HotkeyRuntime {
        bool prevRawComboDown{false};
        bool suppressUntilReleased{false};
        std::uint8_t exclusivePendingSrc{0};
        float exclusivePendingTimer{0.0f};
    };

    struct IHotkeyCallbacks {
        // heldBeforeSecs: how long the combo had been complete before this frame (the exclusive confirmation wait),
        // so a timer started here counts from the real press and not from the acceptance.
        virtual void OnHotkeyAcceptedPressed(RE::PlayerCharacter* player, bool blocked, float heldBeforeSecs) = 0;
        virtual void OnHotkeyAcceptedReleased(RE::PlayerCharacter* player, bool blocked) = 0;
        virtual ~IHotkeyCallbacks() = default;
    };

    struct HotkeyDetector {
        // Spec 006: the hotkey is down when its keyboard combo or its gamepad combo is (research R8).
        static void Tick(RE::PlayerCharacter* player, float dt, const HotkeyBinding& hk, const InputState& inputs,
                         bool requireExclusive, bool blocked, bool& inOut_hotkeyDown, HotkeyRuntime& rt,
                         IHotkeyCallbacks& cb);
    };
}