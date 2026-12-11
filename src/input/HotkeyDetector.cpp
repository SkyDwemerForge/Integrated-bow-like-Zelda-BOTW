#include "Input/HotkeyDetector.h"

#include <ranges>
#include <utility>

#include "Input/InputTiming.h"

namespace BowInput {
    namespace {
        constexpr int kDIK_W = 0x11;
        constexpr int kDIK_A = 0x1E;
        constexpr int kDIK_S = 0x1F;
        constexpr int kDIK_D = 0x20;

        struct Snapshot {
            bool comboNow{};
            bool prevAccepted{};
            bool pressedEdge{};
        };

        inline bool IsAllowedExtra(int unifiedCode) {
            if (unifiedCode >= kMouseOffset) return false;
            return unifiedCode == kDIK_W || unifiedCode == kDIK_A || unifiedCode == kDIK_S || unifiedCode == kDIK_D;
        }

        bool KeyDown(const InputState& inputs, int v) {
            if (v < 0 || v >= kMaxCode) return false;
            return inputs.down[static_cast<std::size_t>(v)].load(std::memory_order_relaxed);
        }

        bool ComboDown(const Combo& combo, const InputState& inputs) {
            return BowInput::ComboDown(combo, [&](int v) { return KeyDown(inputs, v); });
        }

        // Spec 006: either combo of the binding completes the hotkey.
        bool BindingDown(const HotkeyBinding& hk, const InputState& inputs) {
            return ComboDown(hk.kb, inputs) || ComboDown(hk.gp, inputs);
        }

        // The combo that is complete now: the keyboard one when both are (research R8). Null when neither is.
        const Combo* CompleteCombo(const HotkeyBinding& hk, const InputState& inputs) {
            if (ComboDown(hk.kb, inputs)) return &hk.kb;
            if (ComboDown(hk.gp, inputs)) return &hk.gp;
            return nullptr;
        }

        bool ComboExclusiveNow(const HotkeyBinding& hk, const InputState& inputs) {
            if (!CompleteCombo(hk, inputs)) return false;
            for (int code = 0; code < kMaxCode; ++code) {
                if (!inputs.down[static_cast<std::size_t>(code)].load(std::memory_order_relaxed)) continue;
                if (BindingContains(hk, code)) continue;
                if (IsAllowedExtra(code)) continue;

                BOW_DEBUG_LOG("[HotkeyDetector] ComboExclusiveNow: rejected by extra code={}", code);
                return false;
            }
            return true;
        }

        bool ComboExclusiveReleaseOk(const HotkeyBinding& hk, const InputState& inputs) {
            for (int code = 0; code < kMaxCode; ++code) {
                if (!inputs.down[static_cast<std::size_t>(code)].load(std::memory_order_relaxed)) continue;
                if (BindingContains(hk, code)) continue;
                if (IsAllowedExtra(code)) continue;
                return false;
            }
            return true;
        }

        inline Snapshot MakeSnapshot(bool prevHotkeyDown, const HotkeyRuntime& rt, const HotkeyBinding& hk,
                                     const InputState& inputs) {
            const bool comboNow = BindingDown(hk, inputs);
            return Snapshot{
                .comboNow = comboNow,
                .prevAccepted = prevHotkeyDown,
                .pressedEdge = comboNow && !rt.prevRawComboDown,
            };
        }

        inline void CommitEdges(HotkeyRuntime& rt, const Snapshot& s) noexcept { rt.prevRawComboDown = s.comboNow; }

        inline void ClearPending(HotkeyRuntime& rt) noexcept {
            rt.exclusivePendingSrc = 0;
            rt.exclusivePendingTimer = 0.0f;
        }

        inline bool ApplySuppressGate(HotkeyRuntime& rt, const Snapshot& s, bool& inOut_hotkeyDown) noexcept {
            if (!rt.suppressUntilReleased) return false;
            ClearPending(rt);
            inOut_hotkeyDown = false;
            if (!s.comboNow) rt.suppressUntilReleased = false;
            return true;
        }

        inline void ArmPendingIfEdge(const Snapshot& s, HotkeyRuntime& rt, const HotkeyBinding& hk,
                                     const InputState& inputs) {
            const bool exclusiveNow = s.pressedEdge && ComboExclusiveNow(hk, inputs);

            if (exclusiveNow) {
                rt.exclusivePendingSrc = 1;
                rt.exclusivePendingTimer = BowInput::Timing::kExclusiveConfirmDelaySec;
                BOW_DEBUG_LOG("[HotkeyDetector] ArmPendingIfEdge: armed pendingSrc={} pendingTimer={}",
                              static_cast<int>(rt.exclusivePendingSrc), rt.exclusivePendingTimer);
            }
        }

        // Time the combo had been complete before this frame: the arming frame is time 0 and each later frame took
        // its dt off the timer, so the frames before this one are the confirmation delay minus what is left, minus dt.
        inline float PendingHeldBeforeFrame(const HotkeyRuntime& rt, float dt) noexcept {
            const float held = BowInput::Timing::kExclusiveConfirmDelaySec - rt.exclusivePendingTimer - dt;
            return held > 0.0f ? held : 0.0f;
        }

        inline bool ComputeAccepted(const Snapshot& s, HotkeyRuntime& rt, const HotkeyBinding& hk,
                                    const InputState& inputs, bool requireExclusive, float dt,
                                    float& outHeldBeforeSecs) {
            outHeldBeforeSecs = 0.0f;
            if (!requireExclusive) {
                BOW_DEBUG_LOG("[HotkeyDetector] ComputeAccepted: non-exclusive path comboNow={}", s.comboNow);
                ClearPending(rt);
                return s.comboNow;
            }

            if (s.prevAccepted) {
                BOW_DEBUG_LOG("[HotkeyDetector] ComputeAccepted: already accepted, comboNow={}", s.comboNow);
                return s.comboNow;
            }

            if (rt.exclusivePendingSrc == 0) {
                ArmPendingIfEdge(s, rt, hk, inputs);
                return false;
            }

            const bool stillExcl = s.comboNow ? ComboExclusiveNow(hk, inputs) : ComboExclusiveReleaseOk(hk, inputs);

            BOW_DEBUG_LOG(
                "[HotkeyDetector] ComputeAccepted: pending active comboNow={} stillExcl={} pendingSrc={} "
                "pendingTimer={}",
                s.comboNow, stillExcl, static_cast<int>(rt.exclusivePendingSrc), rt.exclusivePendingTimer);

            if (!stillExcl) {
                BOW_DEBUG_LOG("[HotkeyDetector] ComputeAccepted: lost exclusivity, clearing pending");
                ClearPending(rt);
                return false;
            }

            if (!s.comboNow) {
                BOW_DEBUG_LOG("[HotkeyDetector] ComputeAccepted: combo released while exclusive ok, accepting");
                ClearPending(rt);
                return true;
            }

            rt.exclusivePendingTimer -= dt;
            BOW_DEBUG_LOG("[HotkeyDetector] ComputeAccepted: counting down pendingTimer={}", rt.exclusivePendingTimer);

            if (rt.exclusivePendingTimer <= 0.0f) {
                outHeldBeforeSecs = PendingHeldBeforeFrame(rt, dt);
                BOW_DEBUG_LOG("[HotkeyDetector] ComputeAccepted: pending timer elapsed, accepting heldBefore={}",
                              outHeldBeforeSecs);
                ClearPending(rt);
                return true;
            }

            return false;
        }
    }

    void HotkeyDetector::Tick(RE::PlayerCharacter* player, float dt, const HotkeyBinding& hk, const InputState& inputs,
                              bool requireExclusive, bool blocked, bool& inOut_hotkeyDown, HotkeyRuntime& rt,
                              IHotkeyCallbacks& cb) {
        if (!player) return;

        const Snapshot s = MakeSnapshot(inOut_hotkeyDown, rt, hk, inputs);

        if (ApplySuppressGate(rt, s, inOut_hotkeyDown)) {
            BOW_DEBUG_LOG("[HotkeyDetector] Tick: suppressed comboNow={} hotkeyDownAfter={} pendingSrc={}", s.comboNow,
                          inOut_hotkeyDown, static_cast<int>(rt.exclusivePendingSrc));
            CommitEdges(rt, s);
            return;
        }

        float heldBeforeSecs = 0.0f;
        const bool acceptedNow = ComputeAccepted(s, rt, hk, inputs, requireExclusive, dt, heldBeforeSecs);
        CommitEdges(rt, s);

        const bool prevAccepted = s.prevAccepted;
        inOut_hotkeyDown = acceptedNow;

        if (acceptedNow && !prevAccepted) {
            BOW_DEBUG_LOG("[HotkeyDetector] Tick: OnHotkeyAcceptedPressed blocked={} heldBefore={}", blocked,
                          heldBeforeSecs);
            cb.OnHotkeyAcceptedPressed(player, blocked, heldBeforeSecs);
        } else if (!acceptedNow && prevAccepted) {
            BOW_DEBUG_LOG("[HotkeyDetector] Tick: OnHotkeyAcceptedReleased blocked={}", blocked);
            cb.OnHotkeyAcceptedReleased(player, blocked);
        }
    }
}