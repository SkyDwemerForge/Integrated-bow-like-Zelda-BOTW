#include "Input/ModeController.h"

#include <algorithm>
#include <chrono>
#include <string_view>

#include "Config/Config.h"
#include "Input/HotkeyRuntime.h"
#include "Input/InputGate.h"
#include "Input/InputState.h"
#include "Input/InputTiming.h"
#include "Input/SyntheticInput.h"
#include "PCH.h"
#include "Patchs/HiddenItemsPatch.h"
#include "Patchs/SkipEquipController.h"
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
        // Mouse codes the game binds to each attack event by default (log of 2026-12-09: 0 = Right, 1 = Left).
        constexpr std::uint32_t kRightAttackMouseIdCode = 0;
        constexpr std::uint32_t kLeftAttackMouseIdCode = 1;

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

        RE::TESBoundObject* EquippedSpellInHand(RE::PlayerCharacter* player, bool leftHand) {
            auto* obj = player ? player->GetEquippedObject(leftHand) : nullptr;
            if (!obj || !obj->Is(RE::FormType::Spell)) return nullptr;
            return obj->As<RE::TESBoundObject>();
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

    void BowModeController::OnHotkeyAcceptedPressed(RE::PlayerCharacter* player, bool blocked) {
        hotkeyDown = true;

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
            }
            return;
        }

        if (blocked) {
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

    void BowModeController::PumpAttackHold(float dt) {
        if (!attackHold_.active.load(std::memory_order_relaxed)) return;

        if (!BowState::IsAutoAttackHeld()) {
            attackHold_.active.store(false, std::memory_order_relaxed);
            attackHold_.secs.store(0.0f, std::memory_order_relaxed);
            return;
        }

        constexpr std::uint8_t kMaxRetries = 6;
        if (!attackHold_.arrowAttachConfirmed && attackHold_.watchdogAtMs != 0 && NowMs() >= attackHold_.watchdogAtMs) {
            if (attackHold_.retryCount >= kMaxRetries) {
                StopAutoAttackDraw();
                BowState::SetAutoAttackHeld(false);
                attackHold_.watchdogAtMs = 0;
                attackHold_.retryCount = 0;
                return;
            }

            attackHold_.retryCount++;
            StopAutoAttackDraw();

            attackHold_.active.store(true, std::memory_order_relaxed);
            BowState::SetAutoAttackHeld(true);
            StartAutoAttackDraw();
            return;
        }

        float cur = attackHold_.secs.load(std::memory_order_relaxed);
        cur += dt;
        attackHold_.secs.store(cur, std::memory_order_relaxed);

        auto* ev = BowState::detail::MakeAttackButtonEvent(1.0f, cur);
        BowState::detail::DispatchAttackButtonEvent(ev);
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
                if (!IsPostExitEquipmentReady(player)) return;

                BOW_DEBUG_LOG("[GraceCancel] ready t={}", now - action.startedAtMs);
                BOW_DEBUG_LOG("[GraceCancel] press button={} shape={}", ButtonName(action.button),
                              ShapeName(action.shape));
                SendPostExitButton(1.0f, 0.0f);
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
                    SendPostExitButton(0.0f, heldSecs);
                    BOW_DEBUG_LOG("[GraceCancel] release held={}", heldMs);
                    FinishPostExitAction();
                    return;
                }

                SendPostExitButton(1.0f, heldSecs);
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
            SendPostExitButton(0.0f, std::max(static_cast<float>(heldMs) / 1000.0f, 0.001f));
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
            SendPostExitButton(0.0f, std::max(static_cast<float>(heldMs) / 1000.0f, 0.001f));
            BOW_DEBUG_LOG("[GraceCancel] superseded held={}", heldMs);
            BOW_DEBUG_LOG("[GraceCancel] idle");
            action = {};
        }
    }

    void BowModeController::SendPostExitButton(float buttonValue, float heldSecs) const {
        static const RE::BSFixedString rightUe{"Right Attack/Block"};
        static const RE::BSFixedString leftUe{"Left Attack/Block"};

        const auto& action = postExitAction_;
        const bool left = action.button == PostExitButton::Left;

        // The game resolves the action by the user event; keep the mouse code when the click came from the mouse.
        std::uint32_t idCode = left ? kLeftAttackMouseIdCode : kRightAttackMouseIdCode;
        if (action.srcDevice == RE::INPUT_DEVICE::kMouse) idCode = action.srcIdCode;

        auto* ev = BowState::detail::MakeGenericButtonEvent(RE::INPUT_DEVICE::kMouse, left ? leftUe : rightUe, idCode,
                                                            buttonValue, heldSecs);
        BowState::detail::EnqueueSyntheticEvent(ev);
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

        if (tag == "EnableBumper"sv) {
            BowState::SetBowEquipped(true);

            const bool waiting = BowState::IsWaitingAutoAfterEquip();
            const bool usingBow = BowState::IsUsingBow();
            const bool autoDraw = IsAutoDrawEnabled();
            const bool hkDown = hotkeyDown;
            const bool holdMode = mode_.holdMode;

            if (waiting && usingBow && holdMode && autoDraw && hkDown) {
                BowState::SetWaitingAutoAfterEquip(false);
                if (!BowState::IsAutoAttackHeld()) {
                    BowState::SetAutoAttackHeld(true);
                    StartAutoAttackDraw();
                }
            }

        } else if (tag == "WeaponSheathe"sv) {
            OnWeaponSheathe(player);

        } else if (tag == "bowReset"sv) {
            const bool autoDraw = IsAutoDrawEnabled();
            const bool autoHeld = BowState::IsAutoAttackHeld();
            const bool hkDown = hotkeyDown;

            if (autoDraw && autoHeld && hkDown) {
                StopAutoAttackDraw();
                BowState::SetAutoAttackHeld(true);
                StartAutoAttackDraw();
            }
        } else if (tag == "arrowAttach"sv) {
            attackHold_.arrowAttachConfirmed = true;
            attackHold_.watchdogAtMs = 0;
            attackHold_.retryCount = 0;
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

        BowState::ClearPrevExtraEquipped();
        BowState::ClearPrevAmmo();
        BowState::SetAutoAttackHeld(false);
        BowState::SetWaitingAutoAfterEquip(false);
        BowState::SetBowEquipped(false);

        pendingRestoreAfterSheathe.store(false, std::memory_order_relaxed);
        sheathRequestedByPlayer.store(false, std::memory_order_relaxed);

        fakeEnableBumperAtMs = 0;
        attackHold_.active.store(false, std::memory_order_relaxed);
        attackHold_.secs.store(0.0f, std::memory_order_relaxed);

        exit_.pending = false;
        exit_.waitForEquip = false;
        exit_.waitEquipTimer = 0.0f;
        exit_.delayTimer = 0.0f;
        exit_.delayMs = 0;

        hotkeyDown = false;
        ResetSmartState();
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

        if (!BowState::EnsureChosenBowInInventory()) return;

        if (const RE::TESObjectWEAP* bow = st.chosenBow.base ? st.chosenBow.base->As<RE::TESObjectWEAP>() : nullptr;
            !bow) {
            return;
        }

        if (mode_.holdMode) {
            if (!st.isUsingBow) {
                EnterBowMode(player, equipMgr, st);
                return;
            }
            if (IsAutoDrawEnabled()) {
                if (BowState::IsBowEquipped()) {
                    BowState::SetAutoAttackHeld(true);
                    StartAutoAttackDraw();
                } else {
                    ScheduleAutoAttackDraw();
                }
            }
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

        const bool autoDraw = IsAutoDrawEnabled();
        const auto delayMs = static_cast<int>(GetSheathedDelayMs() + 0.5f);

        if (autoDraw && BowState::IsAutoAttackHeld()) {
            StopAutoAttackDraw();
            BowState::SetAutoAttackHeld(false);
        }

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

        // A spell is not an inventory item, so a hand holding one has no entry: record the spell itself.
        auto* rightBase = rightEntry ? rightEntry->object : EquippedSpellInHand(player, false);
        auto* leftBase = leftEntry ? leftEntry->object : EquippedSpellInHand(player, true);

        BOW_DEBUG_LOG("[Equip] enter capture hand=right kind={} form={:08X} name='{}'",
                      rightEntry ? "item" : (rightBase ? "spell" : "empty"), FormIDOf(rightBase),
                      rightBase ? rightBase->GetName() : "");
        BOW_DEBUG_LOG("[Equip] enter capture hand=left kind={} form={:08X} name='{}'",
                      leftEntry ? "item" : (leftBase ? "spell" : "empty"), FormIDOf(leftBase),
                      leftBase ? leftBase->GetName() : "");

        BowState::SetPrevWeapons(rightBase, GetPrimaryExtra(rightEntry), leftBase, GetPrimaryExtra(leftEntry));

        const bool alreadyDrawn = IsWeaponDrawn(player);
        st.wasCombatPosed = alreadyDrawn;
        st.isEquipingBow = true;
        st.isUsingBow = false;

        auto const& cfg = IntegratedBow::GetBowConfig();

        if (cfg.skipEquipBowAnimationPatch.load(std::memory_order_relaxed)) {
            IntegratedBow::SkipEquipController::EnableAndArmDisable(player, kDisableSkipEquipDelayMs);
        }

        BowState::LogEquipCall("enter", true, bow, bowExtra);
        equipMgr->EquipObject(player, bow, bowExtra, 1, nullptr, true, false, true, false);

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
            }
        }

        if (!alreadyDrawn) SetWeaponDrawn(player, true);

        BowState::SetAutoAttackHeld(false);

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
    }

    void BowModeController::ScheduleAutoAttackDraw() {
        if (!RE::PlayerCharacter::GetSingleton()) return;
        if (!BowState::Get().isUsingBow) return;
        BowState::SetWaitingAutoAfterEquip(true);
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

        ResetSmartState();
    }

    void BowModeController::StartAutoAttackDraw() {
        auto& ctrl = Get();
        ctrl.attackHold_.active.store(true, std::memory_order_relaxed);
        ctrl.attackHold_.secs.store(0.0f, std::memory_order_relaxed);
        ctrl.attackHold_.arrowAttachConfirmed = false;
        ctrl.attackHold_.watchdogAtMs = NowMs() + 400;
        ctrl.sheathRequestedByPlayer.store(false, std::memory_order_relaxed);

        auto* ev = BowState::detail::MakeAttackButtonEvent(1.0f, 0.0f);
        BowState::detail::DispatchAttackButtonEvent(ev);
    }

    void BowModeController::StopAutoAttackDraw() {
        auto& ctrl = Get();

        float held = ctrl.attackHold_.secs.load(std::memory_order_relaxed);
        if (held <= 0.0f) held = 0.1f;

        auto* ev = BowState::detail::MakeAttackButtonEvent(0.0f, held);
        BowState::detail::DispatchAttackButtonEvent(ev);

        ctrl.attackHold_.active.store(false, std::memory_order_relaxed);
        ctrl.attackHold_.secs.store(0.0f, std::memory_order_relaxed);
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
                auto const& cfg = IntegratedBow::GetBowConfig();
                const bool isMouse = (dev == RE::INPUT_DEVICE::kMouse);
                const bool isGp = (dev == RE::INPUT_DEVICE::kGamepad);

                if ((isMouse || isGp) && InputGate::IsAttackEvent(ue) &&
                    postExitAction_.stage != PostExitStage::Idle) {
                    OnPostExitFreshPress(btn, ue);
                    continue;
                }

                if (cfg.cancelHoldExitDelayOnAttackPatch.load(std::memory_order_relaxed) && (isMouse || isGp) &&
                    InputGate::IsAttackEvent(ue) && IsInHoldAutoExitDelay() &&
                    !attackHold_.active.load(std::memory_order_relaxed) &&
                    postExitAction_.stage == PostExitStage::Idle) {
                    StartGraceCancel(player, btn, ue);
                    rt.suppressUntilReleased = true;
                }
            }
        }
    }

    void BowModeController::ResetSmartState() {
        mode_.smartPending = false;
        mode_.smartTimer = 0.0f;
        mode_.smartImmediatePressStarted = false;
        mode_.smartPromotedToHold = false;
    }
}