#pragma once
#include <cstdint>
#include <string_view>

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

    // Spec 008 (research R3, contracts/graph-events.md): graph event that stops the crossbow release clip right after
    // the bolt leaves (arrowRelease), before the game's reload. Chosen in game on 2026-12-11 (scenario 0).
    inline constexpr std::string_view kCrossbowInterruptEvent = "attackStop";
    // Spec 008 (research R2): the event the game's own reload action sends; the mod sends it on a new hold.
    inline constexpr std::string_view kCrossbowReloadEvent = "reloadStart";
    // Spec 008: the mod's reload must end within this long (clip end or arrowAttach).
    inline constexpr std::uint64_t kReloadSafetyLimitMs = 3000;

}