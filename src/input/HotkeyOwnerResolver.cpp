#include "Input/HotkeyOwnerResolver.h"

#include "PCH.h"

namespace BowInput {
    namespace {
        constexpr int kOwners = 2;

        [[maybe_unused]] constexpr const char* OwnerName(int s) noexcept { return s == 0 ? "Popup" : "Activation"; }
        [[nodiscard]] constexpr std::uint8_t Bit(int s) noexcept {
            return static_cast<std::uint8_t>(1u << static_cast<unsigned>(s));
        }

        struct Frame {
            const HotkeyBinding* hk[kOwners];
            detail::OwnerDown down[kOwners];
            std::uint8_t now{0};

            // `t` has a strictly longer hotkey that contains the one `s` completed, on that device. With
            // `requireDown`, `t` must be complete on it too.
            [[nodiscard]] bool LongerContains(int s, int t, bool requireDown) const {
                const auto& ds = down[s];
                const auto& dt = down[t];
                if (ds.kb && (!requireDown || dt.kb) && ComboStrictSubset(hk[s]->kb, hk[t]->kb)) return true;
                if (ds.gp && (!requireDown || dt.gp) && ComboStrictSubset(hk[s]->gp, hk[t]->gp)) return true;
                return false;
            }

            [[nodiscard]] bool SameKeysHeld(int s, int t) const {
                const auto& ds = down[s];
                const auto& dt = down[t];
                return (ds.kb && dt.kb && ComboSameKeys(hk[s]->kb, hk[t]->kb)) ||
                       (ds.gp && dt.gp && ComboSameKeys(hk[s]->gp, hk[t]->gp));
            }

            [[nodiscard]] int LongerHeld(int s) const {
                const int t = 1 - s;
                return ((now & Bit(t)) && LongerContains(s, t, true)) ? t : -1;
            }

            [[nodiscard]] int LongerExists(int s) const {
                const int t = 1 - s;
                return LongerContains(s, t, false) ? t : -1;
            }

            // The popup (owner 0) rising now with the same keys as `s` (FR-020: identical combos go to the popup).
            [[nodiscard]] int IdenticalLowerRising(int s, std::uint8_t rising) const {
                for (int t = 0; t < s; ++t)
                    if ((rising & Bit(t)) && SameKeysHeld(s, t)) return t;
                return -1;
            }
        };
    }

    OwnerResolverState& GetOwnerResolver() noexcept {
        static OwnerResolverState s;  // NOSONAR
        return s;
    }

    void ResetOwners(OwnerResolverState& st) noexcept { st = {}; }

    std::uint8_t detail::ResolveOwnersImpl(OwnerResolverState& st, bool active, float dt, const HotkeyBinding& popup,
                                           const HotkeyBinding& activation, OwnerDown popupDown,
                                           OwnerDown activationDown) {
        Frame f{{&popup, &activation}, {popupDown, activationDown}, 0};
        for (int s = 0; s < kOwners; ++s)
            if (f.down[s].kb || f.down[s].gp) f.now |= Bit(s);

        if (!active) {
            if (st.pending) BOW_DEBUG_LOG("[Resolver] pending dropped (mask={:#x})", st.pending);
            st.pending = 0;
            st.wasDown = f.now;
            return 0;
        }

        const auto rising = static_cast<std::uint8_t>(f.now & ~st.wasDown);
        const float step = dt > 0.f ? dt : 0.f;
        std::uint8_t fire = 0;

        // 1. Pending owners: a longer hotkey completed, the keys were released, or the window ended.
        for (int s = 0; s < kOwners; ++s) {
            if (!(st.pending & Bit(s))) continue;
            auto& secs = st.pendingSecs[static_cast<std::size_t>(s)];
            if (const int t = f.LongerHeld(s); t >= 0) {
                st.pending = static_cast<std::uint8_t>(st.pending & ~Bit(s));
                BOW_DEBUG_LOG("[Resolver] {} suppressed by {}", OwnerName(s), OwnerName(t));
                continue;
            }
            secs += step;
            const bool released = !(f.now & Bit(s));
            if (!released && secs < kOwnerPendingSec) continue;
            st.pending = static_cast<std::uint8_t>(st.pending & ~Bit(s));
            fire |= Bit(s);
            BOW_DEBUG_LOG("[Resolver] {} fired after {:.2f}s ({})", OwnerName(s), secs,
                          released ? "released" : "window");
        }

        // 2. Owners completed this frame: the longest wins; a hotkey that a longer one contains waits for it.
        for (int s = 0; s < kOwners; ++s) {
            if (!(rising & Bit(s))) continue;
            if (const int t = f.LongerHeld(s); t >= 0) {
                BOW_DEBUG_LOG("[Resolver] {} suppressed by {}", OwnerName(s), OwnerName(t));
                continue;
            }
            if (const int t = f.IdenticalLowerRising(s, rising); t >= 0) {
                BOW_DEBUG_LOG("[Resolver] {} suppressed by {}", OwnerName(s), OwnerName(t));
                continue;
            }
            if (const int t = f.LongerExists(s); t >= 0) {
                st.pending |= Bit(s);
                st.pendingSecs[static_cast<std::size_t>(s)] = 0.f;
                BOW_DEBUG_LOG("[Resolver] {} pending (longer: {})", OwnerName(s), OwnerName(t));
                continue;
            }
            fire |= Bit(s);
            BOW_DEBUG_LOG("[Resolver] {} fired", OwnerName(s));
        }

        st.wasDown = f.now;
        return fire;
    }
}
