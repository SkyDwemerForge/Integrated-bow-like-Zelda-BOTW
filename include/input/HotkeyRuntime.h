#pragma once
#include "Input/HotkeyDetector.h"

namespace BowInput {
    // Spec 006: the bow mode hotkey (activation) and the choose popup hotkey, each with a keyboard and a gamepad combo.
    [[nodiscard]] const HotkeyBinding& GetActivationBinding() noexcept;
    [[nodiscard]] const HotkeyBinding& GetPopupBinding() noexcept;
    [[nodiscard]] const HotkeyRuntime& GetHotkeyRuntime() noexcept;
    [[nodiscard]] HotkeyRuntime& GetHotkeyRuntimeMut() noexcept;
}