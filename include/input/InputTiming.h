#pragma once
#include <cstdint>

namespace BowInput::Timing {

    inline constexpr std::uint64_t kFakeEnableBumperDelayMs = 200;
    inline constexpr std::uint64_t kDisableSkipEquipDelayMs = 500;
    // Spec 004 (research R11): a safety limit, not a watchdog. Reaching it means something is wrong: the controller
    // goes back to Idle and the trace records a safety-limit line.
    inline constexpr std::uint64_t kArmSafetyLimitMs = 1000;
    // The release of the bow (crossbow reload included) must end within this long.
    inline constexpr std::uint64_t kReleaseSafetyLimitMs = 3000;
    inline constexpr std::uint64_t kPostExitReadyTimeoutMs = 500;
    inline constexpr std::uint64_t kPostExitTapMs = 100;
    // The equip animation starts a few frames after EquipObject: never call the equipment ready before this.
    inline constexpr std::uint64_t kPostExitMinSettleMs = 100;
    // When no swap is ever seen (Skip Equip Animation, same weapon), accept the equipment after this long.
    inline constexpr std::uint64_t kPostExitNoSwapSettleMs = 350;
    inline constexpr float kExclusiveConfirmDelaySec = 0.10f;

}