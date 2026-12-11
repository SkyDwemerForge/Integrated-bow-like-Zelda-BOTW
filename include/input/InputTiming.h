#pragma once
#include <cstdint>

namespace BowInput::Timing {

    inline constexpr std::uint64_t kFakeEnableBumperDelayMs = 200;
    inline constexpr std::uint64_t kDisableSkipEquipDelayMs = 500;
    inline constexpr std::uint64_t kAutoDrawWatchdogMs = 400;
    inline constexpr std::uint64_t kPostExitReadyTimeoutMs = 500;
    inline constexpr std::uint64_t kPostExitTapMs = 100;
    // The equip animation starts a few frames after EquipObject: never call the equipment ready before this.
    inline constexpr std::uint64_t kPostExitMinSettleMs = 100;
    // When no swap is ever seen (Skip Equip Animation, same weapon), accept the equipment after this long.
    inline constexpr std::uint64_t kPostExitNoSwapSettleMs = 350;
    inline constexpr float kExclusiveConfirmDelaySec = 0.10f;

}