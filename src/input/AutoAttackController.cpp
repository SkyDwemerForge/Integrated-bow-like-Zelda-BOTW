#include "Input/AutoAttackController.h"

#include <algorithm>
#include <chrono>

#include "Config/Config.h"
#include "Input/BowTrace.h"
#include "Input/InputTiming.h"
#include "Input/ModeController.h"
#include "PCH.h"
#include "State/SessionState.h"

using namespace BowInput::Timing;

namespace BowInput {
    namespace {
        using ATTACK = RE::ATTACK_STATE_ENUM;

        std::uint64_t NowMs() noexcept {
            using clock = std::chrono::steady_clock;
            return static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::milliseconds>(clock::now().time_since_epoch()).count());
        }

        bool IsAutoDrawEnabled() {
            return IntegratedBow::GetBowConfig().autoDrawEnabled.load(std::memory_order_relaxed);
        }

        // -1 when the variable does not exist in the player's behavior graph.
        int ReadGraphBool(RE::PlayerCharacter const* player, const RE::BSFixedString& name) {
            bool out = false;
            if (!player || !player->GetGraphVariableBool(name, out)) return -1;
            return out ? 1 : 0;
        }

        int IsEquipping(RE::PlayerCharacter const* player) {
            static const RE::BSFixedString var{"IsEquipping"};
            return ReadGraphBool(player, var);
        }

        int IsUnequipping(RE::PlayerCharacter const* player) {
            static const RE::BSFixedString var{"IsUnequipping"};
            return ReadGraphBool(player, var);
        }

        ATTACK AttackState(RE::PlayerCharacter* player) {
            auto const* st = player ? player->AsActorState() : nullptr;
            return st ? st->GetAttackState() : ATTACK::kNone;
        }

        RE::WEAPON_STATE WeaponState(RE::PlayerCharacter* player) {
            auto const* st = player ? player->AsActorState() : nullptr;
            return st ? st->GetWeaponState() : RE::WEAPON_STATE::kSheathed;
        }

        bool RightHandHoldsBow(RE::PlayerCharacter* player) {
            auto const* obj = player ? player->GetEquippedObject(false) : nullptr;
            auto const* weap = obj ? obj->As<RE::TESObjectWEAP>() : nullptr;
            return weap && (weap->IsBow() || weap->IsCrossbow());
        }

        // Research R11: states in which the game itself holds the player (stagger, recoil, knockdown, kill move). An
        // attack is refused during them and they can last longer than the safety limit with no event in between.
        bool IsHeldByGame(RE::PlayerCharacter* player) {
            if (!player) return false;
            if (player->IsInKillMove()) return true;
            auto const* st = player->AsActorState();
            if (!st) return false;
            return st->IsStaggered() || st->actorState2.recoil != 0 ||
                   st->GetKnockState() != RE::KNOCK_STATE_ENUM::kNormal;
        }

        // Research R11: the game is still drawing or equipping the weapon; nothing has been delivered yet.
        bool IsGameDrawing(RE::PlayerCharacter* player) {
            const auto weapon = WeaponState(player);
            return weapon == RE::WEAPON_STATE::kWantToDraw || weapon == RE::WEAPON_STATE::kDrawing ||
                   IsEquipping(player) == 1;
        }

        // Research R11: equipped ammo the weapon can fire. Bolts equipped with a bow (or arrows with a crossbow) are
        // refused by the game exactly like no ammo, and no change of state makes them pass.
        bool HasUsableAmmo(RE::PlayerCharacter* player) {
            auto* ammo = player ? player->GetCurrentAmmo() : nullptr;
            if (!ammo) return false;
            auto const* obj = player->GetEquippedObject(false);
            auto const* weap = obj ? obj->As<RE::TESObjectWEAP>() : nullptr;
            if (!weap) return true;  // the bow check decides
            return weap->IsCrossbow() == ammo->IsBolt();
        }

        // Bow and crossbow share these states (research R11); the crossbow reload belongs to them too.
        bool IsReleasedAttackState(ATTACK s) noexcept {
            return s == ATTACK::kBowReleasing || s == ATTACK::kBowReleased || s == ATTACK::kBowNextAttack ||
                   s == ATTACK::kBowFollowThrough;
        }
    }

    std::string_view AutoAttackStateName(AutoAttackState s) noexcept {
        switch (s) {
            case AutoAttackState::WaitingBow:
                return "WaitingBow";
            case AutoAttackState::Arming:
                return "Arming";
            case AutoAttackState::Blocked:
                return "Blocked";
            case AutoAttackState::Drawn:
                return "Drawn";
            case AutoAttackState::Releasing:
                return "Releasing";
            case AutoAttackState::Reloading:
                return "Reloading";
            case AutoAttackState::Cancelling:
                return "Cancelling";
            case AutoAttackState::Idle:
            default:
                return "Idle";
        }
    }

    AutoAttackController& AutoAttackController::Get() noexcept {
        static AutoAttackController s;  // NOSONAR
        return s;
    }

    bool AutoAttackController::IsControlling() const noexcept {
        return state_ != AutoAttackState::Idle;
    }

    bool AutoAttackController::IsHolding() const noexcept {
        return state_ == AutoAttackState::Arming || state_ == AutoAttackState::Blocked ||
               state_ == AutoAttackState::Drawn;
    }

    bool AutoAttackController::WantsObservations() const noexcept {
        return IsControlling() || AttackDelivery::HasCommandsWaitingForAction();
    }

    void AutoAttackController::RequestReset(std::string_view) noexcept {
        resetRequested_.store(true, std::memory_order_relaxed);
    }

    bool AutoAttackController::WantsDraw() const {
        auto const& mc = BowModeController::Get();
        return mc.Mode().holdMode && IsAutoDrawEnabled() && mc.hotkeyDown && BowState::IsUsingBow();
    }

    bool AutoAttackController::IsBowReady(RE::PlayerCharacter* player) {
        if (!RightHandHoldsBow(player)) return false;
        if (WeaponState(player) != RE::WEAPON_STATE::kDrawn) return false;
        return IsEquipping(player) != 1 && IsUnequipping(player) != 1;
    }

    bool AutoAttackController::InCrossbowScope(RE::PlayerCharacter* player) {
        if (!player || !BowModeController::Get().Mode().holdMode || !IsAutoDrawEnabled() || !BowState::IsUsingBow()) {
            return false;
        }
        auto const* obj = player->GetEquippedObject(false);
        auto const* weap = obj ? obj->As<RE::TESObjectWEAP>() : nullptr;
        return weap && weap->IsCrossbow();
    }

    bool AutoAttackController::IsCrossbowReloading() const noexcept {
        return state_ == AutoAttackState::Reloading || gameReloading_;
    }

    // ---- Observations and signals ------------------------------------------------------------------------------

    void AutoAttackController::OnObservations(std::span<const Observation> observations) {
        if (!IsControlling()) return;

        auto note = [this](std::string_view name) {
            if (!signals_.any) signals_.firstName = name;
            signals_.any = true;
        };

        for (const auto& obs : observations) {
            switch (obs.kind) {
                case ObservationKind::Annotation: {
                    if (obs.duplicate) break;
                    const auto tag = obs.text.View();
                    if (tag == "arrowAttach"sv) signals_.arrowAttach = true;
                    if (tag == "arrowRelease"sv) signals_.arrowRelease = true;
                    if (tag == "bowReset"sv) signals_.bowReset = true;
                    if (tag == "WeaponSheathe"sv) signals_.weaponSheathe = true;
                    note("anno");
                    break;
                }
                case ObservationKind::Clip:
                    if (obs.clipPhase == ClipPhase::Activate) {
                        // Spec 008 (research R2): the reload clip is the one the graph activated inside the mod's
                        // reloadStart, known by the command id, not by its file name or its place in the frame.
                        if (reloadCommandId_ != 0 && reloadClipName_.Empty() && obs.source == ObservationSource::Mod &&
                            obs.commandId == reloadCommandId_) {
                            reloadClipName_ = obs.text;
                            reloadClipSeen_ = true;
                            signals_.reloadClipStarted = true;
                        }
                    } else {
                        if (reloadClipSeen_ && obs.text.View() == reloadClipName_.View()) {
                            signals_.reloadClipEnded = true;
                        }
                        note("clip-end");
                    }
                    break;
                case ObservationKind::GraphNotify:
                    if (obs.accepted) note("notify");
                    break;
                case ObservationKind::Action:
                default:
                    break;
            }
        }
    }

    void AutoAttackController::ReadStateSignals(RE::PlayerCharacter* player) {
        if (!IsControlling() || !player) {
            lastWeaponState_ = lastAttackState_ = lastEquipping_ = lastUnequipping_ = lastHeldByGame_ = -1;
            return;
        }

        auto note = [this](std::string_view name) {
            if (!signals_.any) signals_.firstName = name;
            signals_.any = true;
        };

        const int weapon = static_cast<int>(WeaponState(player));
        const int attack = static_cast<int>(AttackState(player));
        const int equipping = IsEquipping(player);
        const int unequipping = IsUnequipping(player);

        if (lastWeaponState_ != -1 && weapon != lastWeaponState_) note("weapon-state");
        if (lastAttackState_ != -1 && attack != lastAttackState_) note("attack-state");
        if ((lastEquipping_ == 1 && equipping == 0) || (lastUnequipping_ == 1 && unequipping == 0)) note("equipping");

        const int heldByGame = IsHeldByGame(player) ? 1 : 0;
        if (lastHeldByGame_ == 1 && heldByGame == 0) note("game-hold-end");
        lastHeldByGame_ = heldByGame;

        lastWeaponState_ = weapon;
        lastAttackState_ = attack;
        lastEquipping_ = equipping;
        lastUnequipping_ = unequipping;

        if (attack != static_cast<int>(ATTACK::kNone)) sawBowAttackState_ = true;
    }

    // ---- Transitions and deliveries ----------------------------------------------------------------------------

    void AutoAttackController::Enter(AutoAttackState next, [[maybe_unused]] std::string_view why) {
        BOW_TRACE("auto {} -> {} why={}", AutoAttackStateName(state_), AutoAttackStateName(next), why);
        // Spec 008 (FR-011): the hold of the hotkey a later reload belongs to.
        if (state_ == AutoAttackState::Idle && next == AutoAttackState::WaitingBow) holdStartFrame_ = NowFrame();
        // Spec 008: leaving Reloading forgets its command and clip.
        if (state_ == AutoAttackState::Reloading && next != AutoAttackState::Reloading) {
            reloadCommandId_ = 0;
            reloadClipSeen_ = false;
            reloadClipName_ = {};
        }
        state_ = next;
        enteredAtMs_ = NowMs();
        // Spec 008: the game's reload only lives inside Releasing; a new release starts with no interruption.
        gameReloading_ = false;
        if (next == AutoAttackState::Releasing) {
            sawReleased_ = false;
            interruptSent_ = false;
            interruptAccepted_ = false;
        }
        if (next == AutoAttackState::Reloading) {
            reloadClipSeen_ = false;
            reloadClipName_ = {};
            reloadAttached_ = false;
        }
        if (next == AutoAttackState::Idle) retries_ = 0;
        BowState::SetAutoAttackHeld(IsControlling());
    }

    void AutoAttackController::LeaveToIdle(std::string_view why, bool releaseIfPressed) {
        EndHoldTrace();
        // G8: leaving by any path other than the shot clears the handler without firing (research R6).
        if (releaseIfPressed && pressDelivered_ && !DeliverRelease(true)) releaseOwed_ = true;
        pressDelivered_ = false;
        Enter(AutoAttackState::Idle, why);
    }

    void AutoAttackController::DeliverOwedRelease(bool inputBlocked) {
        if (!releaseOwed_ || inputBlocked) return;
        BOW_TRACE("auto owed-release");
        // Delivered or refused for a reason a later frame will not fix: either way it is no longer owed.
        const bool delivered = DeliverRelease(true);
        if (delivered || (lastRefusal_ != "menu"sv && lastRefusal_ != "paused"sv)) releaseOwed_ = false;
    }

    bool AutoAttackController::DeliverPress() {
        AttackCommand cmd;
        cmd.id = NextAttackCommandId();
        cmd.hand = AttackHand::Right;
        cmd.phase = AttackPhase::Press;
        cmd.origin = AttackOrigin::AutoDraw;

        const bool delivered = AttackDelivery::Deliver(cmd, 0.0f);
        commandId_ = cmd.id;
        lastRefusal_ = delivered ? std::string_view{} : ReasonName(cmd.delivery.reason);
        if (delivered) {
            pressDelivered_ = true;
            sawBowAttackState_ = false;
            holdSecs_ = 0.0f;
            holdFrames_ = 0;
        }
        return delivered;
    }

    void AutoAttackController::SetReloadDeferred(bool deferred, [[maybe_unused]] std::string_view why) {
        // A line on every change, and also when a shot ends without deferring (contracts/debug-trace.md).
        [[maybe_unused]] const bool endedWithout =
            why == "no-ammo"sv || why == "arrowAttach-first"sv || why == "interrupt-refused"sv;
        if (deferred != reloadDeferred_ || endedWithout) {
            BOW_TRACE("reload deferred={} why={}", deferred ? 1 : 0, why);
        }
        reloadDeferred_ = deferred;
    }

    void AutoAttackController::DiscardStaleReload(RE::PlayerCharacter* player) {
        if (!reloadDeferred_) return;
        std::string_view why;
        if (!BowState::IsUsingBow()) {
            why = "exit";
        } else {
            auto const* obj = player ? player->GetEquippedObject(false) : nullptr;
            auto const* weap = obj ? obj->As<RE::TESObjectWEAP>() : nullptr;
            if (!weap || !weap->IsCrossbow()) why = "weapon-changed";
        }
        if (why.empty()) return;
        SetReloadDeferred(false, why);
        // Nothing is held by the mod during the reload: its end no longer matters.
        if (state_ == AutoAttackState::Reloading) Enter(AutoAttackState::Idle, why);
    }

    AutoAttackState AutoAttackController::BeginCancel() {
        const AutoAttackState from = state_;
        // Spec 008 (FR-008): a real attack or block drops the deferred reload, also from the grace period (Idle).
        if (reloadDeferred_) SetReloadDeferred(false, "cancel");
        if (!IsControlling() || state_ == AutoAttackState::Cancelling) return from;

        EndHoldTrace();
        // G8 + R6: clears the handler; the hook keeps the release action from running, so nothing is fired.
        if (pressDelivered_ && !DeliverRelease(true, AttackOrigin::Cancel)) releaseOwed_ = true;
        pressDelivered_ = false;
        // FR-022: no new draw from this hold of the hotkey.
        waitHotkeyRelease_ = true;
        Enter(AutoAttackState::Cancelling, "cancel");
        return from;
    }

    bool AutoAttackController::DeliverRelease(bool suppress, AttackOrigin origin) {
        EndHoldTrace();

        AttackCommand cmd;
        cmd.id = NextAttackCommandId();
        cmd.hand = AttackHand::Right;
        cmd.phase = AttackPhase::Release;
        cmd.origin = origin;
        cmd.suppressRelease = suppress;

        const bool delivered = AttackDelivery::Deliver(cmd, std::max(holdSecs_, 0.1f));
        commandId_ = cmd.id;
        lastRefusal_ = delivered ? std::string_view{} : ReasonName(cmd.delivery.reason);
        pressDelivered_ = false;
        holdSecs_ = 0.0f;
        return delivered;
    }

    void AutoAttackController::DeliverHold(float dt) {
        holdSecs_ += dt;
        if (holdFrames_ == 0) holdCommandId_ = NextAttackCommandId();

        AttackCommand cmd;
        cmd.id = holdCommandId_;
        cmd.hand = AttackHand::Right;
        cmd.phase = AttackPhase::Hold;
        cmd.origin = AttackOrigin::AutoDraw;

        // Research R4: the held signal goes every frame; the trace keeps only the first and last.
        AttackDelivery::Deliver(cmd, std::max(holdSecs_, 0.001f), holdFrames_ == 0);
        ++holdFrames_;
    }

    void AutoAttackController::EndHoldTrace() {
        if (holdFrames_ != 0) {
            BOW_TRACE("cmd={} deliver hand=R phase=Hold last n={} origin=AutoDraw", holdCommandId_, holdFrames_);
        }
        holdFrames_ = 0;
        holdCommandId_ = 0;
    }

    // ---- Per-state updates -------------------------------------------------------------------------------------

    void AutoAttackController::UpdateWaitingBow(RE::PlayerCharacter* player) {
        if (!WantsDraw()) {
            Enter(AutoAttackState::Idle, "hotkey-released");
            return;
        }
        // Progress of the equip or draw keeps the wait alive; the safety limit only catches a wait with no activity.
        // A draw the game still has under way counts as progress even with no event: overlapping equip animations
        // (the bow asked for while a shield is still being equipped) leave the weapon in kDrawing for seconds.
        if (signals_.any || IsGameDrawing(player)) enteredAtMs_ = NowMs();
        if (!IsBowReady(player)) return;

        // G7: a refusal no change of state can fix is not attempted at all.
        if (!HasUsableAmmo(player)) {
            if (reloadDeferred_) SetReloadDeferred(false, "no-ammo");
            waitHotkeyRelease_ = true;
            LeaveToIdle("no-ammo", false);
            return;
        }

        // Spec 008 (US2, G11): the reload deferred by the last shot runs now, once, before the draw.
        if (reloadDeferred_ && InCrossbowScope(player)) {
            const auto reload = AttackDelivery::SendGraphEvent(player, kCrossbowReloadEvent, "crossbow-reload");
            if (reload.accepted) {
                reloadCommandId_ = reload.id;
                BOW_TRACE("reload start cmd={} holdFrame={}", reload.id, holdStartFrame_);
                Enter(AutoAttackState::Reloading, "reload-on-hold");
                return;
            }
            // Refused: the game arms with no visible reload; Reloading is skipped.
            SetReloadDeferred(false, "reload-refused");
            StartArming(player, "reload-refused");
            return;
        }

        StartArming(player, "bow-ready");
    }

    bool AutoAttackController::StartArming(RE::PlayerCharacter* player, std::string_view why) {
        // G7: a refusal no change of state can fix is not attempted at all.
        if (!HasUsableAmmo(player)) {
            waitHotkeyRelease_ = true;
            LeaveToIdle("no-ammo", false);
            return false;
        }
        if (DeliverPress()) {
            Enter(AutoAttackState::Arming, why);
            return true;
        }
        // Not delivered is permanent (research R3): wait for the player.
        waitHotkeyRelease_ = true;
        LeaveToIdle(lastRefusal_, false);
        return false;
    }

    void AutoAttackController::UpdateReloading(RE::PlayerCharacter* player) {
        // The reload clip and its annotations keep the wait alive; the safety limit only catches a silent wait (T018).
        if (signals_.any || signals_.reloadClipStarted) enteredAtMs_ = NowMs();
        // G11: nothing is delivered and no second reloadStart goes while the reload runs, whatever the hotkey does.
        // The game refuses the draw until the reload animation is over: the reload ends with its clip, or when the
        // attack state is back to kNone after the bolt is attached (the clip's attackStop), whichever comes first.
        if (signals_.arrowAttach) reloadAttached_ = true;
        const bool backToIdle = reloadAttached_ && AttackState(player) == ATTACK::kNone;
        if (!signals_.reloadClipEnded && !backToIdle) return;

        SetReloadDeferred(false, "done");
        if (WantsDraw()) {
            StartArming(player, "reloaded");
        } else {
            Enter(AutoAttackState::Idle, "reloaded-hotkey-up");
        }
    }

    void AutoAttackController::UpdateArming(RE::PlayerCharacter* player) {
        if (!WantsDraw()) {
            // The player let go before the arrow was on the string: release as the player would.
            DeliverRelease(false);
            Enter(AutoAttackState::Releasing, "hotkey-released");
            return;
        }
        if (AttackDelivery::IsWaitingForAction(commandId_)) return;

        const AttackCommand* cmd = AttackDelivery::Find(commandId_);
        if (!cmd) {
            LeaveToIdle("command-lost", true);
            return;
        }

        switch (cmd->action.kind) {
            case ActionKind::Accepted: {
                const auto attack = AttackState(player);
                if (signals_.arrowAttach) {
                    Enter(AutoAttackState::Drawn, "arrowAttach");
                } else if (attack == ATTACK::kBowAttached || attack == ATTACK::kBowDrawn) {
                    Enter(AutoAttackState::Drawn, "attack-state");
                }
                return;
            }
            case ActionKind::Refused:
                // Research R11: no usable ammo is permanent (the ammo may have run out after the Press).
                if (!HasUsableAmmo(player)) {
                    waitHotkeyRelease_ = true;
                    LeaveToIdle("no-ammo", true);
                    return;
                }
                lastRefusal_ = "action-refused";
                Enter(AutoAttackState::Blocked, lastRefusal_);
                return;
            case ActionKind::None:
            default:
                // Research R11: no ammo is permanent; anything else (equipping, not drawn) passes on its own.
                if (!HasUsableAmmo(player)) {
                    waitHotkeyRelease_ = true;
                    LeaveToIdle("no-ammo", true);
                    return;
                }
                lastRefusal_ = "no-action";
                Enter(AutoAttackState::Blocked, lastRefusal_);
                return;
        }
    }

    void AutoAttackController::UpdateBlocked(RE::PlayerCharacter* player) {
        if (!WantsDraw()) {
            LeaveToIdle("hotkey-released", true);
            return;
        }
        // G7: one new attempt per observed change of state, and only with the bow ready for it.
        if (!signals_.any || !IsBowReady(player)) return;

        ++retries_;
        BOW_TRACE("auto retry cmd={} signal={} n={}", commandId_, signals_.firstName, retries_);
        if (DeliverPress()) {
            Enter(AutoAttackState::Arming, "retry");
        } else {
            waitHotkeyRelease_ = true;
            LeaveToIdle(lastRefusal_, false);
        }
    }

    void AutoAttackController::UpdateDrawn(RE::PlayerCharacter* player, float dt) {
        // Research R11, FR-015: the game ended the draw on its own; nothing is delivered.
        std::string_view cause;
        if (signals_.weaponSheathe) {
            cause = "sheathe";
        } else if (!RightHandHoldsBow(player)) {
            cause = "bow-gone";
        } else if (sawBowAttackState_ && AttackState(player) == ATTACK::kNone) {
            cause = "attack-state-none";
        }
        if (!cause.empty()) {
            EndHoldTrace();
            BOW_TRACE("auto interrupted cause={}", cause);
            pressDelivered_ = false;
            Enter(AutoAttackState::Idle, "interrupted");
            return;
        }

        if (!WantsDraw()) {
            // The only release delivered without suppression (data-model, Releasing).
            DeliverRelease(false);
            Enter(AutoAttackState::Releasing, "hotkey-released");
            return;
        }

        DeliverHold(dt);
    }

    void AutoAttackController::UpdateReleasing(RE::PlayerCharacter* player) {
        const AttackCommand* cmd = AttackDelivery::Find(commandId_);
        if (!cmd || !cmd->delivery.delivered) {
            Enter(AutoAttackState::Idle, "release-not-delivered");
            return;
        }
        if (AttackDelivery::IsWaitingForAction(commandId_)) return;
        if (cmd->action.kind != ActionKind::Accepted) {
            Enter(AutoAttackState::Idle, cmd->action.kind == ActionKind::Refused ? "release-refused" : "release-none");
            return;
        }

        const bool crossbow = InCrossbowScope(player);

        // Spec 008 (US1, G10, research R4): once the bolt is out, stop the release clip before the game's reload.
        if (crossbow && !interruptSent_) {
            if (signals_.arrowAttach) {
                // Too late (long frame, menu): the game's reload goes on as before.
                SetReloadDeferred(false, "arrowAttach-first");
                interruptSent_ = true;
            } else if (signals_.arrowRelease) {
                const auto interrupt =
                    AttackDelivery::SendGraphEvent(player, kCrossbowInterruptEvent, "crossbow-interrupt");
                interruptSent_ = true;
                interruptAccepted_ = interrupt.accepted;
                if (!interrupt.accepted) SetReloadDeferred(false, "interrupt-refused");
            }
        }

        // Spec 008 (research R4, R5): with no accepted interruption (none sent or refused by the graph), arrowAttach
        // means the game reloads inside the release clip; the grace period waits for it (FR-009).
        if (signals_.arrowAttach && !interruptAccepted_ && crossbow) gameReloading_ = true;

        const auto attack = AttackState(player);
        if (IsReleasedAttackState(attack)) sawReleased_ = true;

        // Spec 008 (US1): checked before the fired rule, which kNone would satisfy too after the interruption.
        if (interruptAccepted_ && attack == ATTACK::kNone) {
            const bool ammo = HasUsableAmmo(player);
            Enter(AutoAttackState::Idle, "reload-deferred");
            // Research R8: with no bolt left there is nothing to reload.
            if (!crossbow) {
                SetReloadDeferred(false, "exit");
            } else {
                SetReloadDeferred(ammo, ammo ? "interrupted" : "no-ammo");
            }
            return;
        }
        // Crossbow: the reload belongs to the release; Idle only when the attack state is back to kNone.
        if (signals_.bowReset || (sawReleased_ && attack == ATTACK::kNone)) {
            Enter(AutoAttackState::Idle, "fired");
        }
    }

    void AutoAttackController::CheckSafetyLimit(RE::PlayerCharacter* player) {
        std::uint64_t limit = 0;
        switch (state_) {
            case AutoAttackState::WaitingBow:
            case AutoAttackState::Arming:
            case AutoAttackState::Blocked:
                limit = kArmSafetyLimitMs;
                break;
            case AutoAttackState::Releasing:
            case AutoAttackState::Cancelling:
                limit = kReleaseSafetyLimitMs;
                break;
            case AutoAttackState::Reloading:
                limit = kReloadSafetyLimitMs;
                break;
            default:
                return;
        }

        // The game holding the player is not a stuck wait: its end is a signal (game-hold-end) that retries.
        if (limit == kArmSafetyLimitMs && lastHeldByGame_ == 1) {
            enteredAtMs_ = NowMs();
            return;
        }

        const std::uint64_t elapsed = NowMs() - enteredAtMs_;
        if (elapsed < limit) return;
        (void)player;  // only read by the trace line, which is empty in release

        BOW_TRACE("auto safety-limit state={} ms={} attackState={} weaponState={}", AutoAttackStateName(state_),
                  elapsed, static_cast<int>(AttackState(player)), static_cast<int>(WeaponState(player)));
        if (reloadDeferred_) SetReloadDeferred(false, "safety-limit");
        waitHotkeyRelease_ = true;
        // No Press is out in Releasing or Reloading: nothing to clear.
        LeaveToIdle("safety-limit", state_ != AutoAttackState::Releasing && state_ != AutoAttackState::Reloading);
    }

    void AutoAttackController::Update(RE::PlayerCharacter* player, float dt, bool inputBlocked) {
        if (resetRequested_.exchange(false, std::memory_order_relaxed)) {
            if (reloadDeferred_) SetReloadDeferred(false, "reset");
            if (IsControlling()) LeaveToIdle("reset", true);
        }

        if (!player) {
            signals_ = {};
            return;
        }

        ReadStateSignals(player);
        DiscardStaleReload(player);
        DeliverOwedRelease(inputBlocked);

        if (!BowModeController::Get().hotkeyDown) waitHotkeyRelease_ = false;

        // A menu pauses the control, as the game pauses: nothing is delivered and no limit runs. When it closes, the
        // same state goes on with the hotkey as it is then (still held: keeps the draw; released: fires).
        if (inputBlocked) {
            if (IsControlling() && blockedSinceMs_ == 0) {
                blockedSinceMs_ = NowMs();
                BOW_TRACE("auto paused state={}", AutoAttackStateName(state_));
            }
            signals_ = {};
            return;
        }
        if (blockedSinceMs_ != 0) {
            const std::uint64_t pausedMs = NowMs() - blockedSinceMs_;
            enteredAtMs_ += pausedMs;
            blockedSinceMs_ = 0;
            BOW_TRACE("auto resumed state={} pausedMs={} hotkey={}", AutoAttackStateName(state_), pausedMs,
                      BowModeController::Get().hotkeyDown ? 1 : 0);
        }

        switch (state_) {
            case AutoAttackState::Idle:
                if (WantsDraw() && !waitHotkeyRelease_) Enter(AutoAttackState::WaitingBow, "hotkey");
                break;
            case AutoAttackState::WaitingBow:
                UpdateWaitingBow(player);
                break;
            case AutoAttackState::Arming:
                UpdateArming(player);
                break;
            case AutoAttackState::Blocked:
                UpdateBlocked(player);
                break;
            case AutoAttackState::Drawn:
                UpdateDrawn(player, dt);
                break;
            case AutoAttackState::Releasing:
                UpdateReleasing(player);
                break;
            case AutoAttackState::Reloading:
                UpdateReloading(player);
                break;
            case AutoAttackState::Cancelling:
                // The exit by AttackOrBlock is immediate; Idle once bow mode is gone.
                if (!BowState::IsUsingBow()) Enter(AutoAttackState::Idle, "exit-done");
                break;
            default:
                break;
        }

        CheckSafetyLimit(player);
        signals_ = {};
    }

}
