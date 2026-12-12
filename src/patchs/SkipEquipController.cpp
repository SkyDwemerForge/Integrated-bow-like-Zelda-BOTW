#include "Patchs/SkipEquipController.h"

#include <chrono>
#include <cstdint>

#include "Input/BowTrace.h"
#include "RE/B/BSFixedString.h"
#include "RE/P/PlayerCharacter.h"

namespace {
    struct State {
        std::uint64_t disableAtMs{0};
        std::uint64_t token{0};
        // Trace only (specs/009-fix-skip-equip-spell/contracts/debug-trace.md): when the window opened, and whether
        // ArmDisable shortened it (close why=timer) or it ran to the cap (close why=cap).
        std::uint64_t openedAtMs{0};
        bool armed{false};
    };

    State& GetState() {
        static State s;  // NOSONAR
        return s;
    }

    std::atomic<std::uint64_t> g_skipToken{0};  // NOSONAR

    std::uint64_t NowMs() {
        using namespace std::chrono;
        return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
    }

    constexpr const char* kVarInstaAnim = "InstantEquipAnim";

    inline void SetSkipVars(RE::PlayerCharacter* pc, bool enable) {
        if (!pc) return;

        (void)pc->SetGraphVariableBool(kVarInstaAnim, enable);
    }

}

namespace IntegratedBow::SkipEquipController {
    void Disable(RE::PlayerCharacter* pc) { SetSkipVars(pc, false); }

    std::uint64_t EnableAndArmDisable(RE::PlayerCharacter* pc, std::uint64_t delayMs,
                                      [[maybe_unused]] std::string_view why) {
        const auto token = g_skipToken.fetch_add(1, std::memory_order_relaxed) + 1;
        auto& st = GetState();
        const auto now = NowMs();
        st.token = token;
        st.disableAtMs = now + delayMs;
        st.openedAtMs = now;
        st.armed = false;

        BOW_TRACE("skip-window open why={} cap={}", why, delayMs);
        SetSkipVars(pc, true);
        return token;
    }

    void ArmDisable(std::uint64_t delayMs) {
        auto& st = GetState();
        if (st.token == 0) {
            return;
        }
        st.disableAtMs = NowMs() + delayMs;
        st.armed = true;
    }

    void Cancel() {
        auto& st = GetState();
        // Defensive: nothing calls Cancel today, so this line should never show in the log.
        if (st.token != 0) {
            BOW_TRACE("skip-window close why=cancel openMs={}", NowMs() - st.openedAtMs);
        }
        st.disableAtMs = 0;
        st.token = 0;
        g_skipToken.fetch_add(1, std::memory_order_relaxed);
    }

    void Close(std::uint64_t token, [[maybe_unused]] std::string_view why) {
        auto& st = GetState();
        if (token == 0 || st.token != token || st.disableAtMs == 0) return;
        if (g_skipToken.load(std::memory_order_relaxed) != token) return;

        BOW_TRACE("skip-window close why={} openMs={}", why, NowMs() - st.openedAtMs);
        st.disableAtMs = 0;
        st.token = 0;
        Disable(RE::PlayerCharacter::GetSingleton());
    }

    void Tick() {
        auto& st = GetState();
        if (st.disableAtMs == 0) {
            return;
        }

        const auto now = NowMs();
        if (now < st.disableAtMs) {
            return;
        }

        const auto token = st.token;
        st.disableAtMs = 0;
        st.token = 0;

        if (g_skipToken.load(std::memory_order_relaxed) != token) {
            return;
        }

        BOW_TRACE("skip-window close why={} openMs={}", st.armed ? "timer" : "cap", now - st.openedAtMs);
        auto* pc = RE::PlayerCharacter::GetSingleton();
        Disable(pc);
    }
}
