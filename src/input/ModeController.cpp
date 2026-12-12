#include "Input/ModeController.h"

#include <algorithm>
#include <chrono>
#include <string_view>

#include "Config/Config.h"
#include "Input/AttackDelivery.h"
#include "Input/AutoAttackController.h"
#include "Input/BowTrace.h"
#include "Input/HotkeyRuntime.h"
#include "Input/InputGate.h"
#include "Input/InputState.h"
#include "Input/InputTiming.h"
#include "PCH.h"
#include "Patchs/HiddenItemsPatch.h"
#include "Patchs/SkipEquipController.h"
#include "State/BowSets.h"
#include "State/ChosenBow.h"
#include "State/LoadoutRestore.h"
#include "State/SessionState.h"

using namespace BowInput::Timing;

using namespace std::literals;

namespace BowInput {
    namespace {
        constexpr float kSmartClickThreshold = 0.15f;

        inline std::uint64_t NowMs() noexcept {
            using clock = std::chrono::steady_clock;
            return static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::milliseconds>(clock::now().time_since_epoch()).count());
        }

        inline bool IsAutoDrawEnabled() {
            return IntegratedBow::GetBowConfig().autoDrawEnabled.load(std::memory_order_relaxed);
        }

        inline float GetSheathedDelayMs() {
            float secs = IntegratedBow::GetBowConfig().sheathedDelaySeconds.load(std::memory_order_relaxed);
            if (secs < 0.0f) secs = 0.0f;
            return secs * 1000.0f;
        }

        inline bool PlayerHasSpellEquipped(RE::PlayerCharacter const* player) noexcept {
            if (!player) return false;
            auto const* right = player->GetEquippedObject(false);
            auto const* left = player->GetEquippedObject(true);
            const auto isSpell = [](RE::TESForm const* obj) {
                using enum RE::FormType;
                if (!obj) return false;
                return obj->Is(Spell) || obj->Is(Shout) || obj->Is(Scroll);
            };
            return isSpell(right) || isSpell(left);
        }

        inline bool HasTransformArchetype(const RE::MagicItem* item) {
            if (!item) return false;
            using ArchetypeID = RE::EffectArchetypes::ArchetypeID;
            return std::ranges::any_of(item->effects, [](const auto* effect) {
                if (!effect || !effect->baseEffect) return false;
                const auto arch = effect->baseEffect->GetArchetype();
                return arch == ArchetypeID::kWerewolf || arch == ArchetypeID::kVampireLord;
            });
        }

        inline const std::vector<RE::SpellItem*>& GetTransformPowers() {
            static std::vector<RE::SpellItem*> s_powers;  // NOSONAR
            if (!s_powers.empty()) return s_powers;
            auto* dh = RE::TESDataHandler::GetSingleton();
            if (!dh) return s_powers;
            auto const& spells = dh->GetFormArray<RE::SpellItem>();
            s_powers.reserve(spells.size());
            for (auto* spell : spells) {
                if (!spell) continue;
                if (spell->GetSpellType() != RE::MagicSystem::SpellType::kPower) continue;
                if (HasTransformArchetype(spell)) s_powers.push_back(spell);
            }
            return s_powers;
        }

        inline bool IsCurrentTransformPower(RE::Actor* actor) {
            if (!actor) return false;
            for (auto* power : GetTransformPowers())
                if (actor->IsCurrentShout(power)) return true;
            return false;
        }

        constexpr std::uint64_t kWaitLogIntervalMs = 100;

        [[maybe_unused]] constexpr std::string_view ActionKindName(ActionKind kind) noexcept {
            switch (kind) {
                case ActionKind::Accepted:
                    return "accepted";
                case ActionKind::Refused:
                    return "refused";
                default:
                    return "none";
            }
        }

        bool IsHotkeyButton(RE::INPUT_DEVICE dev, std::uint32_t idCode) {
            const int unified = InputUtil::ToUnifiedIndex(dev, static_cast<int>(idCode));
            if (unified < 0) return false;
            return BindingContains(GetActivationBinding(), unified);
        }

        [[maybe_unused]] constexpr const char* ButtonName(PostExitButton b) noexcept {
            return b == PostExitButton::Left ? "Left" : "Right";
        }

        [[maybe_unused]] constexpr const char* ShapeName(PostExitShape s) noexcept {
            return s == PostExitShape::Mirror ? "Mirror" : "Tap";
        }

        [[maybe_unused]] constexpr const char* StageName(PostExitStage s) noexcept {
            switch (s) {
                case PostExitStage::WaitingReady:
                    return "WaitingReady";
                case PostExitStage::Pressed:
                    return "Pressed";
                case PostExitStage::Draining:
                    return "Draining";
                default:
                    return "Idle";
            }
        }

        [[maybe_unused]] constexpr const char* DeviceName(RE::INPUT_DEVICE dev) noexcept {
            switch (dev) {
                case RE::INPUT_DEVICE::kMouse:
                    return "mouse";
                case RE::INPUT_DEVICE::kGamepad:
                    return "gamepad";
                case RE::INPUT_DEVICE::kKeyboard:
                    return "keyboard";
                default:
                    return "other";
            }
        }

        [[maybe_unused]] constexpr const char* GraphBoolText(int v) noexcept {
            if (v < 0) return "?";
            return v ? "1" : "0";
        }

        [[maybe_unused]] RE::FormID FormIDOf(RE::TESForm const* form) noexcept {
            return form ? form->GetFormID() : 0;
        }

        // -1 when the variable does not exist in the player's behavior graph.
        int ReadGraphBool(RE::PlayerCharacter const* player, const RE::BSFixedString& name) {
            bool out = false;
            if (!player || !player->GetGraphVariableBool(name, out)) return -1;
            return out ? 1 : 0;
        }

        bool IsHandHolding(RE::PlayerCharacter* player, RE::TESBoundObject const* desired, bool leftHand) {
            auto* cur = player->GetEquippedObject(leftHand);
            auto const* curBase = cur ? cur->As<RE::TESBoundObject>() : nullptr;
            if (desired) return curBase == desired;
            // No weapon or spell expected in this hand: a shield or torch (worn items restored separately) is fine,
            // only a weapon (the bow) or a spell means the swap has not happened yet.
            return !cur || !(cur->Is(RE::FormType::Weapon) || cur->Is(RE::FormType::Spell));
        }

        bool IsPostExitSourceDown(const PostExitActionState& action) {
            if (action.srcUnified < 0 || action.srcUnified >= kMaxCode) return false;
            return Inputs().down[static_cast<std::size_t>(action.srcUnified)].load(std::memory_order_relaxed);
        }

        bool IsKnownSpellOrItem(RE::PlayerCharacter* player, RE::TESBoundObject* base) {
            if (!base || !base->Is(RE::FormType::Spell)) return true;
            auto* spell = base->As<RE::SpellItem>();
            return player && spell && player->HasSpell(spell);
        }

        // What RestorePrevWeaponsAndAmmo will put in this hand: same lookup it uses, and nothing for a spell the
        // player no longer knows (it will not come back).
        RE::TESBoundObject* ResolveDesiredHand(RE::PlayerCharacter* player, const BowState::ChosenInstance& prev,
                                               RE::FormID prevFormID) {
            auto* base = prev.base;
            if (!base && prevFormID != 0) base = RE::TESForm::LookupByID<RE::TESBoundObject>(prevFormID);
            return IsKnownSpellOrItem(player, base) ? base : nullptr;
        }

        // Spells and scrolls have no hand entry (GetEquippedEntryData): read them from the hand itself. A scroll is an
        // inventory item and comes back through EquipObject (spec 009, research R9).
        RE::TESBoundObject* EquippedMagicInHand(RE::PlayerCharacter* player, bool leftHand) {
            auto* obj = player ? player->GetEquippedObject(leftHand) : nullptr;
            if (!obj || !(obj->Is(RE::FormType::Spell) || obj->Is(RE::FormType::Scroll))) return nullptr;
            return obj->As<RE::TESBoundObject>();
        }

        const char* CaptureKind(bool hasEntry, RE::TESBoundObject const* base) {
            if (hasEntry) return "item";
            if (!base) return "empty";
            return base->Is(RE::FormType::Scroll) ? "scroll" : "spell";
        }
    }

    BowModeController& BowModeController::Get() noexcept {
        static BowModeController s;  // NOSONAR
        return s;
    }

    bool BowModeController::IsHotkeyDown() const noexcept { return hotkeyDown; }

    bool BowModeController::IsInHoldAutoExitDelay() const noexcept {
        if (!mode_.holdMode) return false;
        if (!exit_.pending) return false;
        if (exit_.delayMs <= 0) return false;
        if (hotkeyDown) return false;
        if (!IsAutoDrawEnabled()) return false;

        const auto target = static_cast<float>(exit_.delayMs);
        return exit_.delayTimer < target;
    }

    void BowModeController::UpdateUnequipGate() noexcept {
        if (allowUnequip.load(std::memory_order_relaxed)) return;

        const std::uint64_t until = allowUnequipReenableMs.load(std::memory_order_relaxed);
        if (until != 0 && NowMs() >= until) {
            allowUnequip.store(true, std::memory_order_relaxed);
        }
    }

    void BowModeController::OnHotkeyAcceptedPressed(RE::PlayerCharacter* player, bool blocked, float heldBeforeSecs) {
        hotkeyDown = true;
        releasedOverMenu_ = false;

        if (!mode_.smartMode) {
            if (!blocked) {
                OnKeyPressed(player);
            }
            return;
        }

        ResetSmartState();

        if (blocked) {
            return;
        }

        mode_.smartPending = true;
        // The click/hold threshold counts from when the combo was completed, so the exclusive confirmation wait runs
        // in parallel with it instead of before it (UpdateSmartMode adds this frame's dt).
        mode_.smartTimer = heldBeforeSecs;
        auto const& st = BowState::Get();
        if (!st.isUsingBow) {
            mode_.holdMode = false;
            OnKeyPressed(player);
            mode_.smartImmediatePressStarted = true;
        }
    }

    void BowModeController::OnHotkeyAcceptedReleased(RE::PlayerCharacter* player, bool blocked) {
        hotkeyDown = false;

        if (!mode_.smartMode) {
            if (!blocked) {
                OnKeyReleased();
            } else {
                releasedOverMenu_ = BowState::IsUsingBow();
            }
            return;
        }

        if (blocked) {
            // Smart: only a long press (already in hold mode) ends with the release; a click is dropped as before.
            releasedOverMenu_ = mode_.holdMode && !mode_.smartPending && BowState::IsUsingBow();
            ResetSmartState();
            return;
        }

        if (mode_.smartPending) {
            mode_.smartPending = false;
            mode_.smartTimer = 0.0f;
            mode_.holdMode = false;

            if (!mode_.smartImmediatePressStarted) {
                OnKeyPressed(player);
            }
        }

        OnKeyReleased();
        ResetSmartState();
    }

    void BowModeController::ApplyReleaseHeldOverMenu(bool blocked) {
        if (!releasedOverMenu_ || blocked) return;
        releasedOverMenu_ = false;
        if (hotkeyDown || !BowState::IsUsingBow()) return;
        BOW_TRACE("mode release-over-menu");
        OnKeyReleased();
    }

    void BowModeController::UpdateSmartMode(RE::PlayerCharacter* player, float dt) {
        if (!mode_.smartMode || !mode_.smartPending || !hotkeyDown) return;

        mode_.smartTimer += dt;

        if (mode_.smartTimer < kSmartClickThreshold) {
            return;
        }

        mode_.smartPending = false;
        mode_.smartTimer = 0.0f;
        mode_.holdMode = true;
        mode_.smartPromotedToHold = true;

        if (InputGate::IsInputBlockedByMenus()) {
            return;
        }

        OnKeyPressed(player);
    }

    bool BowModeController::UpdateExitPending(float dt) {
        if (!exit_.pending) return false;

        if (exit_.waitForEquip && !BowState::IsBowEquipped()) {
            UpdateExitEquipWait(dt);
            return false;
        }

        if (IsExitDelayReady(dt)) {
            CompleteExit();
            return true;
        }

        return false;
    }

    void BowModeController::PumpPostExitAction(RE::PlayerCharacter* player, bool inputBlocked) {
        auto& action = postExitAction_;
        const std::uint64_t now = NowMs();

        switch (action.stage) {
            case PostExitStage::Idle:
                return;

            case PostExitStage::Draining:
                if (!IsPostExitSourceDown(action)) {
                    BOW_DEBUG_LOG("[GraceCancel] idle");
                    action = {};
                }
                return;

            case PostExitStage::WaitingReady: {
                if (inputBlocked) {
                    CancelPostExitAction("blocked");
                    return;
                }
                if (now - action.startedAtMs >= kPostExitReadyTimeoutMs) {
                    CancelPostExitAction("timeout");
                    return;
                }
                // Block button: a quick tap only cancels bow mode; blocking needs the button still held.
                if (action.shape == PostExitShape::Mirror && !IsPostExitSourceDown(action)) {
                    CancelPostExitAction("released");
                    return;
                }
                // G7: after a refusal, the next Press waits for a change of state.
                if (action.waitSignal) {
                    if (!postExitSignal_) return;
                    action.waitSignal = false;
                    ++action.retries;
                    BOW_DEBUG_LOG("[GraceCancel] retry n={} t={}", action.retries, now - action.startedAtMs);
                }
                if (!IsPostExitEquipmentReady(player)) return;

                BOW_DEBUG_LOG("[GraceCancel] ready t={}", now - action.startedAtMs);
                const AttackCommand cmd = SendPostExitButton(AttackPhase::Press, 0.0f);
                BOW_DEBUG_LOG("[GraceCancel] press cmd={} button={} shape={} result={} action={}", cmd.id,
                              ButtonName(action.button), ShapeName(action.shape),
                              cmd.delivery.delivered ? "delivered" : ReasonName(cmd.delivery.reason),
                              ActionKindName(cmd.action.kind));
                if (!cmd.delivery.delivered) {
                    // Research R3: every not-delivered reason is permanent.
                    CancelPostExitAction(ReasonName(cmd.delivery.reason));
                    return;
                }
                if (cmd.action.kind == ActionKind::Refused) {
                    action.waitSignal = true;
                    return;
                }
                // Accepted, or no attack action linked (a block may run another action): the press is done.
                action.pressedAtMs = now;
                action.stage = PostExitStage::Pressed;
                return;
            }

            case PostExitStage::Pressed: {
                const std::uint64_t heldMs = now - action.pressedAtMs;
                const float heldSecs = std::max(static_cast<float>(heldMs) / 1000.0f, 0.001f);

                const bool release = inputBlocked || (action.shape == PostExitShape::Tap
                                                          ? heldMs >= kPostExitTapMs
                                                          : !IsPostExitSourceDown(action));
                if (release) {
                    const AttackCommand cmd = SendPostExitButton(AttackPhase::Release, heldSecs);
                    BOW_DEBUG_LOG("[GraceCancel] release cmd={} held={}", cmd.id, heldMs);
                    FinishPostExitAction();
                    return;
                }

                SendPostExitButton(AttackPhase::Hold, heldSecs);
                return;
            }
        }
    }

    void BowModeController::OnObservations(std::span<const Observation> observations) {
        postExitSignal_ = false;
        if (postExitAction_.stage != PostExitStage::WaitingReady) return;
        for (const auto& obs : observations) {
            const bool signal = (obs.kind == ObservationKind::Annotation && !obs.duplicate) ||
                                (obs.kind == ObservationKind::Clip && obs.clipPhase == ClipPhase::Deactivate) ||
                                (obs.kind == ObservationKind::GraphNotify && obs.accepted);
            if (signal) {
                postExitSignal_ = true;
                return;
            }
        }
    }

    bool BowModeController::ShouldSwallowButton(RE::INPUT_DEVICE dev, std::uint32_t idCode,
                                                std::string_view ue) const {
        const auto& action = postExitAction_;
        if (action.stage == PostExitStage::Idle) return false;
        if (dev == action.srcDevice && idCode == action.srcIdCode) return true;
        return action.stage == PostExitStage::WaitingReady && InputGate::IsAttackEvent(ue);
    }

    void BowModeController::CancelPostExitAction([[maybe_unused]] std::string_view reason) {
        auto& action = postExitAction_;
        if (action.stage == PostExitStage::Idle || action.stage == PostExitStage::Draining) return;

        if (action.stage == PostExitStage::Pressed) {
            const auto heldMs = NowMs() - action.pressedAtMs;
            SendPostExitButton(AttackPhase::Release, std::max(static_cast<float>(heldMs) / 1000.0f, 0.001f));
        } else if (action.handlerHeld) {
            // A refused Press is still held by the handler: clear it without letting a release action run (G4).
            SendPostExitButton(AttackPhase::Release, 0.1f, true);
        }

        BOW_DEBUG_LOG("[GraceCancel] discard reason={} stage={}", reason, StageName(action.stage));
        FinishPostExitAction();
    }

    void BowModeController::FinishPostExitAction() {
        auto& action = postExitAction_;
        if (IsPostExitSourceDown(action)) {
            action.stage = PostExitStage::Draining;
            return;
        }
        BOW_DEBUG_LOG("[GraceCancel] idle");
        action = {};
    }

    void BowModeController::StartGraceCancel(RE::PlayerCharacter* player, const RE::ButtonEvent* btn,
                                             std::string_view ue) {
        auto& action = postExitAction_;
        auto const& bowSt = BowState::Get();

        action = {};
        action.button = InputGate::IsLeftAttackEvent(ue) ? PostExitButton::Left : PostExitButton::Right;
        // Attack: one plain attack. Block (left button): mirror the physical button while it stays down.
        action.shape = action.button == PostExitButton::Left ? PostExitShape::Mirror : PostExitShape::Tap;
        action.srcDevice = btn->GetDevice();
        action.srcIdCode = btn->idCode;
        action.srcUnified = InputUtil::ToUnifiedIndex(action.srcDevice, static_cast<int>(action.srcIdCode));
        // Read before CompleteExit: the restore clears prevRight/prevLeft.
        action.desiredRight = ResolveDesiredHand(player, bowSt.prevRight, bowSt.prevRightFormID);
        action.desiredLeft = ResolveDesiredHand(player, bowSt.prevLeft, bowSt.prevLeftFormID);

        BOW_DEBUG_LOG(
            "[GraceCancel] start button={} shape={} device={} idCode={} userEvent={} desiredRight={:08X} "
            "desiredLeft={:08X}",
            ButtonName(action.button), ShapeName(action.shape), DeviceName(action.srcDevice), action.srcIdCode, ue,
            FormIDOf(action.desiredRight), FormIDOf(action.desiredLeft));

        CompleteExit(ExitReason::AttackOrBlock);
        BOW_DEBUG_LOG("[GraceCancel] exit reason=AttackOrBlock path=immediate");

        action.startedAtMs = NowMs();
        action.stage = PostExitStage::WaitingReady;
    }

    // A new attack/block press after bow mode ended. Before the weapon is ready the game would still act with the bow,
    // so the press replaces the pending one (the latest intent wins) and is sent when ready. Once the replayed press is
    // out, a new press of the same button goes straight to the game: the mod never delays the player's own clicks.
    void BowModeController::OnPostExitFreshPress(const RE::ButtonEvent* btn, std::string_view ue) {
        auto& action = postExitAction_;
        const auto dev = btn->GetDevice();
        const std::uint32_t idCode = btn->idCode;

        if (action.stage == PostExitStage::WaitingReady) {
            action.button = InputGate::IsLeftAttackEvent(ue) ? PostExitButton::Left : PostExitButton::Right;
            action.shape = action.button == PostExitButton::Left ? PostExitShape::Mirror : PostExitShape::Tap;
            action.srcDevice = dev;
            action.srcIdCode = idCode;
            action.srcUnified = InputUtil::ToUnifiedIndex(dev, static_cast<int>(idCode));
            BOW_DEBUG_LOG("[GraceCancel] rearm button={} shape={} t={}", ButtonName(action.button),
                          ShapeName(action.shape), NowMs() - action.startedAtMs);
            return;
        }

        if (action.stage == PostExitStage::Pressed && dev == action.srcDevice && idCode == action.srcIdCode) {
            const auto heldMs = NowMs() - action.pressedAtMs;
            SendPostExitButton(AttackPhase::Release, std::max(static_cast<float>(heldMs) / 1000.0f, 0.001f));
            BOW_DEBUG_LOG("[GraceCancel] superseded held={}", heldMs);
            BOW_DEBUG_LOG("[GraceCancel] idle");
            action = {};
        }
    }

    AttackCommand BowModeController::SendPostExitButton(AttackPhase phase, float heldSecs, bool suppress) {
        auto& action = postExitAction_;

        AttackCommand cmd;
        cmd.hand = action.button == PostExitButton::Left ? AttackHand::Left : AttackHand::Right;
        cmd.phase = phase;
        cmd.origin = AttackOrigin::PostExit;
        cmd.suppressRelease = suppress;

        bool traceLine = true;
        if (phase == AttackPhase::Hold) {
            if (action.holdFrames == 0) action.holdCmdId = NextAttackCommandId();
            cmd.id = action.holdCmdId;
            traceLine = action.holdFrames == 0;
            ++action.holdFrames;
        } else {
            EndPostExitHoldTrace();
            cmd.id = NextAttackCommandId();
        }

        const bool delivered = AttackDelivery::Deliver(cmd, heldSecs, traceLine);
        if (delivered && phase == AttackPhase::Press) action.handlerHeld = true;
        if (delivered && phase == AttackPhase::Release) action.handlerHeld = false;
        return cmd;
    }

    void BowModeController::EndPostExitHoldTrace() {
        auto& action = postExitAction_;
        if (action.holdFrames != 0) {
            BOW_TRACE("cmd={} deliver hand={} phase=Hold last n={} origin=PostExit", action.holdCmdId,
                      action.button == PostExitButton::Left ? "L" : "R", action.holdFrames);
        }
        action.holdCmdId = 0;
        action.holdFrames = 0;
    }

    bool BowModeController::IsPostExitEquipmentReady(RE::PlayerCharacter* player) {
        if (!player) return false;
        auto& action = postExitAction_;

        const bool rightOK = IsHandHolding(player, action.desiredRight, false);
        // A two-handed weapon is reported in both hands: with it, the "empty" left hand holds the same weapon
        // (log of 2026-12-10 17:24, Iron Greatsword: leftOK stayed 0 until the timeout).
        const bool leftOK = IsHandHolding(player, action.desiredLeft, true) ||
                            (!action.desiredLeft && action.desiredRight &&
                             IsHandHolding(player, action.desiredRight, true));

        auto const* actorState = player->AsActorState();
        const auto weaponState = actorState ? actorState->GetWeaponState() : RE::WEAPON_STATE::kSheathed;

        static const RE::BSFixedString isEquippingVar{"IsEquipping"};
        static const RE::BSFixedString isUnequippingVar{"IsUnequipping"};
        const int isEquipping = ReadGraphBool(player, isEquippingVar);
        const int isUnequipping = ReadGraphBool(player, isUnequippingVar);

        const bool swapping =
            weaponState != RE::WEAPON_STATE::kDrawn || isEquipping == 1 || isUnequipping == 1;
        if (swapping) action.sawSwap = true;

        const auto now = NowMs();
        const auto elapsed = now - action.startedAtMs;

        if (now - action.lastWaitLogMs >= kWaitLogIntervalMs) {
            action.lastWaitLogMs = now;
            BOW_DEBUG_LOG(
                "[GraceCancel] wait t={} rightOK={} leftOK={} weaponState={} isEquipping={} isUnequipping={} "
                "sawSwap={} sawEquipOut={} finalizeExtras={}",
                elapsed, rightOK ? 1 : 0, leftOK ? 1 : 0, static_cast<int>(weaponState), GraphBoolText(isEquipping),
                GraphBoolText(isUnequipping), action.sawSwap ? 1 : 0, action.sawEquipOut ? 1 : 0,
                BowState::Get().pendingFinalizeExtras ? 1 : 0);
        }

        // In the exit frame the hands already report the new weapon and the state is still "drawn" (the bow was),
        // but the equip animation has not started: an attack sent then is dropped by the game (log 2026-12-10).
        if (elapsed < kPostExitMinSettleMs) return false;
        if (!rightOK || !leftOK) return false;

        // A block needs the shield, which comes back after the weapons (UpdateDeferredFinalize).
        if (action.shape == PostExitShape::Mirror && BowState::Get().pendingFinalizeExtras) return false;

        // Fast path: the game reported the draw done (WeapEquip_Out / EnableBumper). IsEquipping lags ~250 ms
        // behind it, and waiting for it was the delay seen in the log of 2026-12-10 17:25.
        if (action.sawEquipOut && weaponState == RE::WEAPON_STATE::kDrawn) return true;

        // Fallback: wait for the swap to start and end; without any swap, wait a fixed settle time.
        if (swapping) return false;
        return action.sawSwap || elapsed >= kPostExitNoSwapSettleMs;
    }

    void BowModeController::OnAnimEvent(std::string_view tag, RE::PlayerCharacter* player) {
        if (postExitAction_.stage == PostExitStage::WaitingReady || postExitAction_.stage == PostExitStage::Pressed) {
            BOW_DEBUG_LOG("[GraceCancel] anim tag={} t={} stage={}", tag, NowMs() - postExitAction_.startedAtMs,
                          StageName(postExitAction_.stage));
            if (postExitAction_.stage == PostExitStage::WaitingReady &&
                (tag == "WeapEquip_Out"sv || tag == "EnableBumper"sv)) {
                postExitAction_.sawEquipOut = true;
            }
        }

        // The auto attack itself lives in AutoAttackController (spec 004), which reads the bow state on its own.
        if (tag == "EnableBumper"sv) {
            BowState::SetBowEquipped(true);
            BowState::SetWaitingAutoAfterEquip(false);
        } else if (tag == "WeaponSheathe"sv) {
            OnWeaponSheathe(player);
        }
    }

    void BowModeController::OnWeaponSheathe(RE::PlayerCharacter* player) {
        const bool pendingRestore = pendingRestoreAfterSheathe.load(std::memory_order_relaxed);
        const bool sheathReq = sheathRequestedByPlayer.load(std::memory_order_relaxed);

        if (!pendingRestore && !sheathReq) return;
        if (!player) return;

        auto& st = BowState::Get();
        auto* equipMgr = RE::ActorEquipManager::GetSingleton();

        BOW_DEBUG_LOG("[ModeController] OnWeaponSheathe: pendingRestore={} sheathReq={} isUsingBow={}", pendingRestore,
                      sheathReq, st.isUsingBow);

        if (!equipMgr) {
            BOW_DEBUG_LOG("[ModeController] OnWeaponSheathe: no equipMgr, clearing state");
            pendingRestoreAfterSheathe.store(false, std::memory_order_relaxed);
            st.isUsingBow = false;
            BowState::ClearPrevWeapons();
            BowState::ClearPrevExtraEquipped();
            BowState::ClearPrevAmmo();
            BowState::SetBowEquipped(false);
            return;
        }

        if (pendingRestore) {
            BOW_DEBUG_LOG("[ModeController] OnWeaponSheathe: immediate restore via pendingRestoreAfterSheathe");
            pendingRestoreAfterSheathe.store(false, std::memory_order_relaxed);
            BowState::SetBowEquipped(false);
            BowState::RestorePrevWeaponsAndAmmo(player, equipMgr, st);
            return;
        }

        sheathRequestedByPlayer.store(false, std::memory_order_relaxed);

        if (sheathReq && st.isUsingBow) {
            sheathRestoreAtMs = NowMs() + 2000;
            BOW_DEBUG_LOG("[ModeController] OnWeaponSheathe: scheduling sheathRestoreAtMs={} now={}", sheathRestoreAtMs,
                          NowMs());
        } else {
            BOW_DEBUG_LOG("[ModeController] OnWeaponSheathe: sheathReq path skipped isUsingBow={}", st.isUsingBow);
        }
    }

    void BowModeController::ForceImmediateExit() {
        CancelPostExitAction("force");

        auto& st = BowState::Get();

        st.chosenBow.extra = nullptr;
        st.prevRight.base = nullptr;
        st.prevRight.extra = nullptr;
        st.prevLeft.base = nullptr;
        st.prevLeft.extra = nullptr;
        st.prevRightFormID = 0;
        st.prevLeftFormID = 0;
        st.wasCombatPosed = false;
        st.isEquipingBow = false;
        st.isUsingBow = false;
        st.modeBow = {};
        st.modeAmmo = nullptr;

        BowState::ClearPrevExtraEquipped();
        BowState::ClearPrevAmmo();
        BowState::SetAutoAttackHeld(false);
        BowState::SetWaitingAutoAfterEquip(false);
        BowState::SetBowEquipped(false);

        pendingRestoreAfterSheathe.store(false, std::memory_order_relaxed);
        sheathRequestedByPlayer.store(false, std::memory_order_relaxed);

        fakeEnableBumperAtMs = 0;
        AutoAttackController::Get().RequestReset("force-exit");

        exit_.pending = false;
        exit_.waitForEquip = false;
        exit_.waitEquipTimer = 0.0f;
        exit_.delayTimer = 0.0f;
        exit_.delayMs = 0;

        hotkeyDown = false;
        ResetSmartState();
    }

    bool BowModeController::ExitForWheel() {
        [[maybe_unused]] const bool usingBow = BowState::IsUsingBow();
        [[maybe_unused]] const bool equipping = BowState::IsEquipingBow();
        [[maybe_unused]] const bool exitPending = exit_.pending;
        if (!usingBow && !equipping && !exitPending) return false;

        // 1. The string goes slack without a shot (FR-025): the auto attack's own cancel when it holds the attack;
        //    otherwise a manual draw (Press or Smart mode, or auto draw off) gets the same suppressed release.
        auto& autoAttack = AutoAttackController::Get();
        const bool autoControlling = autoAttack.IsControlling();
        (void)autoAttack.BeginCancel();

        bool manualCancelled = false;
        if (!autoControlling) {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (const auto* actorState = player ? player->AsActorState() : nullptr) {
                using enum RE::ATTACK_STATE_ENUM;
                const auto attack = actorState->GetAttackState();
                if (attack == kBowDraw || attack == kBowAttached || attack == kBowDrawn) {
                    AttackCommand cmd;
                    cmd.id = NextAttackCommandId();
                    cmd.hand = AttackHand::Right;
                    cmd.phase = AttackPhase::Release;
                    cmd.origin = AttackOrigin::Cancel;
                    cmd.suppressRelease = true;
                    (void)AttackDelivery::Deliver(cmd, 0.1f);
                    manualCancelled = true;
                }
            }
        }

        // 2. and 3. The normal exit, now: a delayed exit loses its delay (keeping the wait for the bow to equip).
        CancelPostExitAction("wheel");
        if (exit_.pending) {
            exit_.delayMs = 0;
        } else {
            ScheduleExitBowMode(!BowState::IsBowEquipped(), 0);
        }

        // 4. Holding the activation hotkey does not bring the mode back (FR-026).
        hotkeyDown = false;
        GetHotkeyRuntimeMut().suppressUntilReleased = true;

        BOW_DEBUG_LOG("[Wheel] exit bow mode for the wheel (using={}, equipping={}, exitPending={}, manualDraw={})",
                      usingBow, equipping, exitPending, manualCancelled);
        return manualCancelled;
    }

    void BowModeController::OnKeyPressed(RE::PlayerCharacter* player) {
        lastHotkeyPressMs.store(NowMs(), std::memory_order_relaxed);

        CancelPostExitAction("hotkey");

        auto* equipMgr = RE::ActorEquipManager::GetSingleton();

        if (mode_.holdMode && exit_.pending) {
            ResetExitState();
        }

        if (!equipMgr) return;

        auto& st = BowState::Get();

        // Spec 007 (research R1): the active set's bow came back to the inventory after the mirror was cleared.
        BowState::BowSets::EnsureMirror();
        if (!BowState::EnsureChosenBowInInventory()) return;

        if (const RE::TESObjectWEAP* bow = st.chosenBow.base ? st.chosenBow.base->As<RE::TESObjectWEAP>() : nullptr;
            !bow) {
            return;
        }

        if (mode_.holdMode) {
            // Already in bow mode (hotkey pressed again during the exit delay): AutoAttackController draws again on
            // its own while the hotkey is held.
            if (!st.isUsingBow) EnterBowMode(player, equipMgr, st);
        } else {
            if (st.isUsingBow) {
                ScheduleExitBowMode(!BowState::IsBowEquipped(), 0);
            } else {
                EnterBowMode(player, equipMgr, st);
            }
        }
    }

    void BowModeController::OnKeyReleased() {
        if (!mode_.holdMode) return;
        if (!RE::ActorEquipManager::GetSingleton()) return;
        if (!BowState::Get().isUsingBow) return;

        // AutoAttackController sees the hotkey released and fires in this same frame.
        const auto delayMs = static_cast<int>(GetSheathedDelayMs() + 0.5f);

        ScheduleExitBowMode(!BowState::IsBowEquipped(), delayMs);
    }

    void BowModeController::EnterBowMode(RE::PlayerCharacter* player, RE::ActorEquipManager* equipMgr,
                                         BowState::IntegratedBowState& st) {
        auto& ctrl = Get();
        ctrl.sheathRequestedByPlayer.store(false, std::memory_order_relaxed);
        ctrl.pendingRestoreAfterSheathe.store(false, std::memory_order_relaxed);

        if (!player || !equipMgr) return;

        BowState::DumpInventoryUniqueIDs("enter");

        BowState::SetPrevAmmo(player->GetCurrentAmmo());

        std::vector<BowState::ExtraEquippedItem> wornBefore;
        BowState::CaptureWornArmorSnapshot(wornBefore);

        auto* bow = st.chosenBow.base ? st.chosenBow.base->As<RE::TESObjectWEAP>() : nullptr;
        auto* bowExtra = st.chosenBow.extra;
        if (!bow) return;

        auto* rightEntry = player->GetEquippedEntryData(false);
        auto* leftEntry = player->GetEquippedEntryData(true);

        // A spell or a scroll in a hand has no entry: record the form itself.
        auto* rightBase = rightEntry ? rightEntry->object : EquippedMagicInHand(player, false);
        auto* leftBase = leftEntry ? leftEntry->object : EquippedMagicInHand(player, true);

        BOW_DEBUG_LOG("[Equip] enter capture hand=right kind={} form={:08X} name='{}'",
                      CaptureKind(rightEntry != nullptr, rightBase), FormIDOf(rightBase),
                      rightBase ? rightBase->GetName() : "");
        BOW_DEBUG_LOG("[Equip] enter capture hand=left kind={} form={:08X} name='{}'",
                      CaptureKind(leftEntry != nullptr, leftBase), FormIDOf(leftBase),
                      leftBase ? leftBase->GetName() : "");
#ifdef INTEGRATEDBOW_DEBUG
        BOW_TRACE("enter last1h={}", BowState::LastOneHandItemsText(player));
#endif

        BowState::SetPrevWeapons(rightBase, GetPrimaryExtra(rightEntry), leftBase, GetPrimaryExtra(leftEntry));

        const bool alreadyDrawn = IsWeaponDrawn(player);
        st.wasCombatPosed = alreadyDrawn;
        st.isEquipingBow = true;
        st.isUsingBow = false;

        auto const& cfg = IntegratedBow::GetBowConfig();

        if (cfg.skipEquipBowAnimationPatch.load(std::memory_order_relaxed)) {
            IntegratedBow::SkipEquipController::EnableAndArmDisable(player, kDisableSkipEquipDelayMs, "bow-enter");
        }

        BowState::LogEquipCall("enter", true, bow, bowExtra);
        equipMgr->EquipObject(player, bow, bowExtra, 1, nullptr, true, false, true, false);
        // Spec 007 (research R6): the restore unequips what the mode really equipped, not the mirror, which the wheel
        // may change while the exit is still running.
        st.modeBow = {st.chosenBow.base, bowExtra};
        st.modeAmmo = nullptr;

        st.isUsingBow = true;
        st.isEquipingBow = false;

        std::vector<BowState::ExtraEquippedItem> wornAfter;
        BowState::CaptureWornArmorSnapshot(wornAfter);
        BowState::SetPrevExtraEquipped(BowState::DiffArmorSnapshot(wornBefore, wornAfter));

        if (HiddenItemsPatch::IsEnabled()) {
            BowState::ApplyHiddenItemsPatch(player, equipMgr, HiddenItemsPatch::GetHiddenFormIDs());
        }

        if (auto* preferred = BowState::GetPreferredArrow()) {
            auto inv = player->GetInventory([preferred](RE::TESBoundObject const& obj) { return &obj == preferred; });
            if (!inv.empty()) {
                BowState::LogEquipCall("enter", true, preferred, nullptr);
                equipMgr->EquipObject(player, preferred, nullptr, 1, nullptr, true, false, true, false);
                st.modeAmmo = preferred;
            }
        }

        if (!alreadyDrawn) SetWeaponDrawn(player, true);

        const bool shouldWaitAuto = ctrl.mode_.holdMode && IsAutoDrawEnabled() && ctrl.hotkeyDown;
        BowState::SetWaitingAutoAfterEquip(shouldWaitAuto);

        ctrl.allowUnequip.store(false, std::memory_order_relaxed);
        ctrl.allowUnequipReenableMs.store(NowMs() + 2000, std::memory_order_relaxed);

        if (shouldWaitAuto && cfg.skipEquipBowAnimationPatch.load(std::memory_order_relaxed) && alreadyDrawn) {
            ctrl.fakeEnableBumperAtMs = NowMs() + kFakeEnableBumperDelayMs;
        } else {
            ctrl.fakeEnableBumperAtMs = 0;
        }
    }

    void BowModeController::ExitBowMode(RE::PlayerCharacter* player, RE::ActorEquipManager* equipMgr,
                                        BowState::IntegratedBowState& st, ExitReason reason) {
        auto& ctrl = Get();
        if (!player || !equipMgr) return;

        ctrl.fakeEnableBumperAtMs = 0;

        BOW_DEBUG_LOG("[ModeController] ExitBowMode: reason={} wasCombatPosed={} inCombat={} isUsingBow={}",
                      reason == ExitReason::AttackOrBlock ? "AttackOrBlock" : "Normal", st.wasCombatPosed,
                      player->IsInCombat(), st.isUsingBow);

        // An attack or block during the grace period means the player wants to fight: never sheathe in that case.
        if (reason == ExitReason::Normal && !st.wasCombatPosed && !player->IsInCombat()) {
            BOW_DEBUG_LOG("[ModeController] ExitBowMode: pendingRestoreAfterSheathe path");
            ctrl.pendingRestoreAfterSheathe.store(true, std::memory_order_relaxed);
            st.isUsingBow = false;
            SetWeaponDrawn(player, false);
            return;
        }

        BOW_DEBUG_LOG("[ModeController] ExitBowMode: immediate restore path");
        BowState::RestorePrevWeaponsAndAmmo(player, equipMgr, st);
    }

    void BowModeController::ScheduleExitBowMode(bool waitForEquip, int delayMs) {
        exit_.pending = true;
        exit_.waitForEquip = waitForEquip;
        exit_.waitEquipTimer = 0.0f;
        exit_.delayTimer = 0.0f;
        exit_.delayMs = delayMs;
        graceHeld_ = false;
    }

    void BowModeController::UpdateExitEquipWait(float dt) {
        if (!exit_.waitForEquip || BowState::IsBowEquipped()) return;

        exit_.waitEquipTimer += dt;

        if (exit_.waitEquipTimer >= exit_.waitEquipMax) {
            exit_.waitForEquip = false;
            exit_.waitEquipTimer = 0.0f;
        }
    }

    bool BowModeController::IsExitDelayReady(float dt) {
        if (exit_.delayMs <= 0) return true;

        // Spec 008 (FR-009, G12): the grace period does not run while the crossbow reloads, so it never ends in the
        // middle of the reload. IsInHoldAutoExitDelay stays true meanwhile (FR-010).
        auto const& autoAttack = AutoAttackController::Get();
        if (autoAttack.IsCrossbowReloading()) {
            if (!graceHeld_) {
                graceHeld_ = true;
                BOW_TRACE("grace hold reason={} timerMs={}",
                          autoAttack.State() == AutoAttackState::Reloading ? "reloading" : "game-reload",
                          static_cast<int>(exit_.delayTimer));
            }
            return false;
        }
        if (graceHeld_) {
            graceHeld_ = false;
            BOW_TRACE("grace resume timerMs={}", static_cast<int>(exit_.delayTimer));
        }

        exit_.delayTimer += dt * 1000.0f;
        return exit_.delayTimer >= static_cast<float>(exit_.delayMs);
    }

    void BowModeController::CompleteExit(ExitReason reason) {
        if (auto* equipMgr = RE::ActorEquipManager::GetSingleton()) {
            if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                auto& bowSt = BowState::Get();
                ExitBowMode(player, equipMgr, bowSt, reason);
            }
        }

        ResetExitState();
    }

    void BowModeController::ResetExitState() {
        exit_.pending = false;
        exit_.waitForEquip = false;
        exit_.waitEquipTimer = 0.0f;
        exit_.delayTimer = 0.0f;
        exit_.delayMs = 0;
        graceHeld_ = false;

        ResetSmartState();
    }

    bool BowModeController::IsWeaponDrawn(RE::Actor const* actor) {
        if (!actor) return false;
        auto const* st = actor->AsActorState();
        return st && st->IsWeaponDrawn();
    }

    void BowModeController::SetWeaponDrawn(RE::Actor* actor, bool drawn) {
        if (actor) actor->DrawWeaponMagicHands(drawn);
    }

    RE::ExtraDataList* BowModeController::GetPrimaryExtra(RE::InventoryEntryData const* entry) {
        if (!entry || !entry->extraLists) return nullptr;
        for (auto* xList : *entry->extraLists) {
            if (xList) return xList;
        }
        return nullptr;
    }

    void BowModeController::ProcessSpecialEvents(RE::InputEvent* const* a_events, RE::PlayerCharacter* player) {
        if (!a_events || !player) return;
        auto& rt = BowInput::GetHotkeyRuntimeMut();

        for (auto* e = *a_events; e; e = e->next) {
            const auto* btn = e->AsButtonEvent();
            if (!btn || !btn->IsDown()) continue;

            const auto dev = btn->GetDevice();
            const auto& ue = btn->QUserEvent();

            if (ue == "Shout"sv && IsCurrentTransformPower(player)) {
                ForceImmediateExit();
                rt.suppressUntilReleased = true;
                continue;
            }

            if (ue == "Ready Weapon"sv) {
                const auto& bowSt = BowState::Get();
                const auto now = NowMs();
                const auto lastHotkey = lastHotkeyPressMs.load(std::memory_order_relaxed);
                const bool nearHotkey = (lastHotkey != 0) && (now - lastHotkey) < 250;

                if (const bool isKbOrGp = (dev == RE::INPUT_DEVICE::kKeyboard || dev == RE::INPUT_DEVICE::kGamepad);
                    isKbOrGp && bowSt.isUsingBow && !hotkeyDown && !nearHotkey && BowState::IsBowEquipped() &&
                    !bowSt.isEquipingBow) {
                    sheathRequestedByPlayer.store(true, std::memory_order_relaxed);
                }
                continue;
            }

            {
                const bool isMouse = (dev == RE::INPUT_DEVICE::kMouse);
                const bool isGp = (dev == RE::INPUT_DEVICE::kGamepad);
                if (!(isMouse || isGp) || !InputGate::IsAttackEvent(ue)) continue;
                // A hotkey bound to an attack button is the hotkey, not a click.
                if (IsHotkeyButton(dev, btn->idCode)) continue;

                if (postExitAction_.stage != PostExitStage::Idle) {
                    OnPostExitFreshPress(btn, ue);
                    continue;
                }

                // FR-016/FR-023: in Hold with Auto Attack, a real attack or block ends bow mode at any moment, also
                // with the bow drawn, and never fires. Runs before the hotkey of this frame is read: the click wins.
                if (CanCancelBowMode()) {
                    [[maybe_unused]] const bool grace = IsInHoldAutoExitDelay();
                    [[maybe_unused]] const AutoAttackState from = AutoAttackController::Get().BeginCancel();
                    BOW_TRACE("cancel source={} device={} while={}", InputGate::IsLeftAttackEvent(ue) ? "L" : "R",
                              DeviceName(dev),
                              grace && from == AutoAttackState::Idle ? "Grace"sv : AutoAttackStateName(from));
                    StartGraceCancel(player, btn, ue);
                    // FR-022: bow mode does not come back while the hotkey stays held.
                    rt.suppressUntilReleased = true;
                }
            }
        }
    }

    bool BowModeController::CanCancelBowMode() const {
        if (!mode_.holdMode || !IsAutoDrawEnabled()) return false;
        return BowState::IsUsingBow() || IsInHoldAutoExitDelay();
    }

    void BowModeController::ResetSmartState() {
        mode_.smartPending = false;
        mode_.smartTimer = 0.0f;
        mode_.smartImmediatePressStarted = false;
        mode_.smartPromotedToHold = false;
    }
}