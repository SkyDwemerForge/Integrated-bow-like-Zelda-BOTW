#include "Input/AttackDelivery.h"

#include <array>

#include "Input/BowTrace.h"
#include "Input/InputGate.h"
#include "PCH.h"

namespace BowInput {

    namespace AttackDelivery {
        namespace {
            // Mouse codes the game binds to each attack event by default (log of 2026-12-09: 0 = Right, 1 = Left).
            // The handler resolves the action by the user event (research R1).
            constexpr std::uint32_t kRightAttackMouseIdCode = 0;
            constexpr std::uint32_t kLeftAttackMouseIdCode = 1;

            struct Record {
                AttackCommand cmd;
                bool waiting = false;
            };

            constexpr std::size_t kRemembered = 32;

            struct DeliveryState {
                std::array<Record, kRemembered> records{};
                std::size_t next = 0;
            };

            DeliveryState& State() noexcept {
                static DeliveryState s;  // NOSONAR
                return s;
            }

            // One event per hand, created once and rewritten on every delivery. It never enters the game's input
            // queue, so nothing else frees it (research R1).
            RE::ButtonEvent* EventFor(AttackHand hand) {
                static RE::ButtonEvent* s_right = nullptr;  // NOSONAR
                static RE::ButtonEvent* s_left = nullptr;   // NOSONAR
                auto*& ev = hand == AttackHand::Left ? s_left : s_right;
                if (!ev) {
                    static const RE::BSFixedString rightUe{"Right Attack/Block"};
                    static const RE::BSFixedString leftUe{"Left Attack/Block"};
                    const bool left = hand == AttackHand::Left;
                    ev = RE::ButtonEvent::Create(RE::INPUT_DEVICE::kMouse, left ? leftUe : rightUe,
                                                 left ? kLeftAttackMouseIdCode : kRightAttackMouseIdCode, 0.0f, 0.0f);
                }
                return ev;
            }

            // Research R3, in this order; the first one that fails is the reason.
            NotDeliveredReason CheckControls(RE::PlayerControls* controls) {
                if (!controls || !controls->attackBlockHandler || !RE::PlayerCharacter::GetSingleton()) {
                    return NotDeliveredReason::HandlerUnavailable;
                }
                if (!controls->attackBlockHandler->IsInputEventHandlingEnabled()) {
                    return NotDeliveredReason::HandlerDisabled;
                }
                if (auto const* map = RE::ControlMap::GetSingleton(); !map || !map->IsFightingControlsEnabled()) {
                    return NotDeliveredReason::FightingDisabled;
                }
                if (InputGate::IsInputBlockedByMenus()) return NotDeliveredReason::Menu;
                if (auto* ui = RE::UI::GetSingleton(); ui && ui->GameIsPaused()) return NotDeliveredReason::Paused;
                return NotDeliveredReason::None;
            }

            Record* FindRecord(std::uint32_t id) noexcept {
                if (id == 0) return nullptr;
                for (auto& r : State().records) {
                    if (r.cmd.id == id) return &r;
                }
                return nullptr;
            }

            void Remember(const AttackCommand& cmd, bool waiting) noexcept {
                auto& st = State();
                st.records[st.next] = Record{cmd, waiting};
                st.next = (st.next + 1) % kRemembered;
            }

            [[maybe_unused]] std::string_view ActionKindText(const ActionResult& r) noexcept {
                if (r.suppressed) return "suppressed";
                switch (r.kind) {
                    case ActionKind::Accepted:
                        return "accepted";
                    case ActionKind::Refused:
                        return "refused";
                    case ActionKind::None:
                    default:
                        return "none";
                }
            }
        }

        std::string_view ExpectedAction(const AttackCommand& cmd) noexcept {
            const bool left = cmd.hand == AttackHand::Left;
            switch (cmd.phase) {
                case AttackPhase::Press:
                    return left ? "LeftAttack" : "RightAttack";
                case AttackPhase::Release:
                    return left ? "LeftRelease" : "RightRelease";
                case AttackPhase::Hold:
                default:
                    return {};
            }
        }

        GraphCommand SendGraphEvent(RE::PlayerCharacter* player, std::string_view a_event,
                                    [[maybe_unused]] std::string_view a_why) {
            GraphCommand out;
            out.id = NextAttackCommandId();
            if (player) {
                // The scope tags the notify (src=mod) and any clip the graph activates inside the call (research R2).
                DeliveryScope scope(out.id, false);
                if (scope.Valid()) out.accepted = player->NotifyAnimationGraph(RE::BSFixedString(a_event));
            }
            BOW_TRACE("cmd={} graph '{}' why={} result={}", out.id, a_event, a_why, out.accepted ? 1 : 0);
            return out;
        }

        bool Deliver(AttackCommand& cmd, float heldSecs, [[maybe_unused]] bool traceLine) {
            cmd.frame = BowTrace::Frame();
            cmd.delivery = {};
            cmd.action = {};

            auto* controls = RE::PlayerControls::GetSingleton();
            NotDeliveredReason reason = CheckControls(controls);

            RE::ButtonEvent* ev = nullptr;
            if (reason == NotDeliveredReason::None) {
                ev = EventFor(cmd.hand);
                if (!ev) {
                    reason = NotDeliveredReason::HandlerUnavailable;
                } else {
                    const bool pressed = cmd.phase != AttackPhase::Release;
                    float held = cmd.phase == AttackPhase::Press ? 0.0f : heldSecs;
                    // A release needs a held time above zero, or the game reads it as neither down nor up.
                    if (cmd.phase != AttackPhase::Press && held <= 0.0f) held = 0.001f;
                    ev->GetRuntimeData().value = pressed ? 1.0f : 0.0f;
                    ev->GetRuntimeData().heldDownSecs = held;
                    if (!controls->attackBlockHandler->CanProcess(ev)) reason = NotDeliveredReason::CannotProcess;
                }
            }

            const std::string_view expected = ExpectedAction(cmd);

            if (reason == NotDeliveredReason::None) {
                DeliveryScope scope(cmd.id, cmd.suppressRelease);
                if (!scope.Valid()) {
                    reason = NotDeliveredReason::CannotProcess;  // G3
                } else {
                    controls->attackBlockHandler->ProcessButton(ev, &controls->data);
                    cmd.delivery.delivered = true;

                    // The action runs synchronously inside ProcessButton (research R5): take the expected one.
                    for (std::size_t i = 0; i < scope.ActionCount(); ++i) {
                        const auto& r = scope.Action(i);
                        if (!expected.empty() && ActionName(r.action) == expected) {
                            cmd.action = r;
                            cmd.action.link = ActionLink::InScope;
                            break;
                        }
                    }
                }
            }
            cmd.delivery.reason = reason;

            if (traceLine) {
                BOW_TRACE("cmd={} deliver hand={} phase={} origin={} suppress={} result={} reason={}", cmd.id,
                          HandName(cmd.hand), PhaseName(cmd.phase), OriginName(cmd.origin),
                          cmd.suppressRelease ? 1 : 0, cmd.delivery.delivered ? "delivered" : "not-delivered",
                          ReasonName(reason));
            }

            const bool linked = cmd.action.link == ActionLink::InScope && !expected.empty();
            if (linked) {
                BOW_TRACE("cmd={} linked {} -> {}", cmd.id, expected, ActionKindText(cmd.action));
            }
            // A delivered Press or Release without its action yet keeps the window open until the end of the next
            // frame (linked-late).
            const bool waiting = cmd.delivery.delivered && !expected.empty() && !linked;
            if (cmd.phase != AttackPhase::Hold) Remember(cmd, waiting);

            return cmd.delivery.delivered;
        }

        void OnObservations(std::span<const Observation> observations) {
            auto& st = State();

            for (const auto& obs : observations) {
                if (obs.kind != ObservationKind::Action || obs.source == ObservationSource::Mod) continue;
                const std::string_view name = ActionName(obs.action.action);
                if (name.empty()) continue;

                // The most recent waiting command expecting this action, delivered at most one frame before.
                Record* best = nullptr;
                for (auto& r : st.records) {
                    if (!r.waiting || ExpectedAction(r.cmd) != name) continue;
                    if (obs.frame < r.cmd.frame || obs.frame > r.cmd.frame + 1) continue;
                    if (!best || r.cmd.id > best->cmd.id) best = &r;
                }
                if (!best) continue;

                best->cmd.action = obs.action;
                best->cmd.action.link = ActionLink::LinkedLate;
                best->waiting = false;
                BOW_TRACE("cmd={} linked {} -> {} late", best->cmd.id, name, ActionKindText(best->cmd.action));
            }

            const std::uint64_t now = BowTrace::Frame();
            for (auto& r : st.records) {
                if (!r.waiting || r.cmd.frame + 1 >= now) continue;
                r.waiting = false;
                r.cmd.action = {};
                r.cmd.action.kind = ActionKind::None;
                BOW_TRACE("cmd={} action none", r.cmd.id);
            }
        }

        const AttackCommand* Find(std::uint32_t id) noexcept {
            const Record* r = FindRecord(id);
            return r ? &r->cmd : nullptr;
        }

        bool IsWaitingForAction(std::uint32_t id) noexcept {
            const Record* r = FindRecord(id);
            return r && r->waiting;
        }

        bool HasCommandsWaitingForAction() noexcept {
            for (const auto& r : State().records) {
                if (r.waiting) return true;
            }
            return false;
        }

    }

}
