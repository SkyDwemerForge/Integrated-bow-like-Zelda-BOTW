#pragma once
#include <string_view>

namespace BowInput {
    struct InputGate {
        static bool IsInputBlockedByMenus();
        // Spec 006: an SKSE Menu Framework window that blocks input is open. Lets other files ask without including
        // SKSEMenuFramework.h.
        [[nodiscard]] static bool IsMenuFrameworkWindowOpen();
        static bool IsAttackEvent(std::string_view ue) noexcept;
        [[nodiscard]] static bool IsLeftAttackEvent(std::string_view ue) noexcept;
        [[nodiscard]] static bool IsRightAttackEvent(std::string_view ue) noexcept;
    };
}
