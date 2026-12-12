#pragma once
#include <atomic>
#include <cstdint>
#include <string_view>

namespace RE {
    class PlayerCharacter;
}

namespace IntegratedBow::SkipEquipController {
    void Disable(RE::PlayerCharacter* pc);

    // Opens the InstantEquipAnim window. delayMs is the cap: the window closes by then unless ArmDisable or Close
    // ends it sooner. why names the caller in the trace: return, finalize or bow-enter
    // (specs/009-fix-skip-equip-spell). Returns the window's token, for Close.
    std::uint64_t EnableAndArmDisable(RE::PlayerCharacter* pc, std::uint64_t delayMs, std::string_view why);

    void ArmDisable(std::uint64_t delayMs);

    void Cancel();

    // Closes the window now, if the one open is still the window identified by token (a later window is left alone).
    void Close(std::uint64_t token, std::string_view why);

    void Tick();
}
