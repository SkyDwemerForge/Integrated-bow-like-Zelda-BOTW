#include "UI/HudState.h"

#include <atomic>
#include <chrono>
#include <string>
#include <system_error>
#include <unordered_map>

#include "Config/Config.h"
#include "Input/HotkeyCombo.h"
#include "Input/InputHandler.h"
#include "PCH.h"
#include "State/BowSets.h"
#include "State/ChosenBow.h"
#include "State/SessionState.h"
#include "UI/HudIcons.h"
#include "UI/HudSnapshot.h"
#include "UI/HudStyle.h"
#include "UI/Popup.h"

namespace IntegratedBow::Hud::State {
    namespace {
        using Clock = std::chrono::steady_clock;

        constexpr auto kPreviewWindow = std::chrono::milliseconds(250);
        constexpr auto kCountRefresh = std::chrono::milliseconds(250);
        // Shown by the preview when no bow is chosen, so the player still sees the shape (research R10).
        constexpr std::int32_t kPreviewCount = 37;

        std::atomic<std::int64_t> g_previewAtMs{0};     // NOSONAR
        std::atomic_bool g_countDirty{true};            // NOSONAR
        std::atomic<std::uint32_t> g_watchedAmmo{0};    // NOSONAR
        // Spec 007: the active bow's availability (Edge Case "bow of a set left the inventory").
        std::atomic_bool g_bowDirty{true};              // NOSONAR
        std::atomic<std::uint32_t> g_watchedBow{0};     // NOSONAR
        std::uint32_t g_availBowID = 0;                 // NOSONAR
        std::uint16_t g_availBowUID = 0;                // NOSONAR
        bool g_bowAvailable = false;                    // NOSONAR
        std::chrono::steady_clock::time_point g_bowAt{};  // NOSONAR

        // Last resolved items, so icon files are looked up only when the bow or the arrow changes.
        std::uint32_t g_lastBowID = 0;      // NOSONAR
        IconKey g_bowIcon;                  // NOSONAR
        std::uint32_t g_lastAmmoID = 0;     // NOSONAR
        IconKey g_ammoIcon;                 // NOSONAR
        std::int32_t g_count = 0;           // NOSONAR
        Clock::time_point g_countAt{};      // NOSONAR

        std::int64_t NowMs() {
            return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();
        }

        class ContainerSink final : public RE::BSTEventSink<RE::TESContainerChangedEvent> {
        public:
            static ContainerSink* Get() {
                static ContainerSink sink;
                return &sink;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESContainerChangedEvent* a_event,
                                                  RE::BSTEventSource<RE::TESContainerChangedEvent>*) override {
                if (!a_event) return RE::BSEventNotifyControl::kContinue;
                constexpr RE::FormID kPlayerRefID = 0x14;
                const bool touchesPlayer = a_event->oldContainer == kPlayerRefID || a_event->newContainer == kPlayerRefID;
                const auto watched = g_watchedAmmo.load(std::memory_order_relaxed);
                if (touchesPlayer && watched != 0 && a_event->baseObj == watched) {
                    g_countDirty.store(true, std::memory_order_relaxed);
                }
                const auto watchedBow = g_watchedBow.load(std::memory_order_relaxed);
                if (touchesPlayer && watchedBow != 0 && a_event->baseObj == watchedBow) {
                    g_bowDirty.store(true, std::memory_order_relaxed);
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        // Main Menu, Loading Menu and Fader Menu: nothing is drawn, not even the preview (Integrated Magics'
        // ComputeHardBlocked).
        bool HardBlocked(RE::UI* ui) {
            static const RE::BSFixedString mainMenu{"Main Menu"};
            static const RE::BSFixedString loadingMenu{"Loading Menu"};
            static const RE::BSFixedString faderMenu{"Fader Menu"};
            return ui->IsMenuOpen(mainMenu) || ui->IsMenuOpen(loadingMenu) || ui->IsMenuOpen(faderMenu);
        }

        // Menus over which the game hides its own HUD (Integrated Magics' ComputeSoftBlocked).
        bool MenuOpen(RE::UI* ui) {
            static const RE::BSFixedString menus[] = {
                "MagicMenu"sv,       "TweenMenu"sv,        "InventoryMenu"sv,
                "StatsMenu"sv,       "MapMenu"sv,          "Journal Menu"sv,
                "ContainerMenu"sv,   "BarterMenu"sv,       "Crafting Menu"sv,
                "Lockpicking Menu"sv, "Sleep/Wait Menu"sv, "Dialogue Menu"sv,
                "Console"sv,         "Mod Configuration Menu"sv, "BestiaryMenu"sv,
                "OstimSceneMenu"sv,  "Dialogue Topic Menu"sv,
            };
            for (const auto& m : menus) {
                if (ui->IsMenuOpen(m)) return true;
            }
            return false;
        }

        // The game's own HUD is hidden: "tm", free camera, or a scene that hides the HUD menu (research R8).
        bool GameHudHidden(RE::UI* ui) {
            if (!ui->IsShowingMenus()) return true;
            if (const auto* camera = RE::PlayerCamera::GetSingleton(); camera && camera->IsInFreeCameraMode()) {
                return true;
            }
            const auto hud = ui->GetMenu<RE::HUDMenu>();
            return !hud || !hud->uiMovie || !hud->uiMovie->GetVisible();
        }

        bool RulesWantHud(const HudStyle& st, RE::PlayerCharacter* player) {
            if (st.Has(VisibilityFlag::Always)) return true;
            if (st.Has(VisibilityFlag::BowModeActive) && BowState::IsUsingBow()) return true;
            if (st.Has(VisibilityFlag::InCombat) && player->IsInCombat()) return true;
            if (st.Has(VisibilityFlag::WeaponDrawn)) {
                using enum RE::WEAPON_STATE;
                const auto ws = player->AsActorState()->GetWeaponState();
                if (ws == kDrawn || ws == kWantToDraw || ws == kDrawing) return true;
            }
            return false;
        }

        // The item's Wheeler custom icons (wheeler/resources/icons_custom), best first: its FID_ file, then the KWD_
        // files of its keywords in keyword order. No candidate: the type's default icon from wheeler/resources/icons is
        // drawn (contract hud-icons.md).
        IconKey ResolveIcon(const RE::TESForm* form, [[maybe_unused]] const char* what) {
            IconKey key;
            if (!form) return key;
            key.formID = form->GetFormID();

            if (const auto* wheeler = Icons::FindWheelerIcon(key.formID)) {
                key.candidates.push_back({IconSource::Wheeler, *wheeler});
            }
            for (auto& path : Icons::FindWheelerKeywordIcons(form)) {
                key.candidates.push_back({IconSource::WheelerKeyword, std::move(path)});
            }

            BOW_DEBUG_LOG("[HUD] icon {}={:08X} source={} candidates={}", what, key.formID,
                          key.candidates.empty()                                 ? "default"
                          : key.candidates.front().source == IconSource::Wheeler ? "wheeler FID"
                                                                                 : "wheeler KWD",
                          key.candidates.size());
            return key;
        }

        // Spec 006: the activation combo for the hint under the bow element: the keyboard and mouse combo with keyboard
        // icons, otherwise the controller combo, whatever device is in use. An empty combo draws nothing.
        void FillActivationHint(HudSnapshot& s, const HudStyle& st) {
            if (!st.activationHint.enabled) return;
            const BowInput::HotkeyBinding binding = BowInput::GetActivationBinding();
            s.activationDevice = Icons::HintDeviceOf(st.buttonIcons);
            s.activationKeys = s.activationDevice == HintDevice::Keyboard ? binding.kb : binding.gp;
        }

        std::int32_t CountInInventory(RE::PlayerCharacter* player, RE::TESAmmo* ammo) {
            if (!ammo) return 0;
            const auto counts =
                player->GetInventoryCounts([ammo](RE::TESBoundObject& obj) { return &obj == ammo; });
            const auto it = counts.find(ammo);
            return it == counts.end() ? 0 : std::max(0, it->second);
        }

        // Spec 007: icons of the sets' items, resolved once per form (research R9).
        const IconKey& CachedIcon(const RE::TESForm* form, const char* what) {
            static std::unordered_map<std::uint32_t, IconKey> cache;  // NOSONAR: main thread only
            const auto id = form->GetFormID();
            if (const auto it = cache.find(id); it != cache.end()) return it->second;
            return cache.emplace(id, ResolveIcon(form, what)).first->second;
        }

        // Spec 007 (Edge Case "bow of a set left the inventory", research R1): the active bow counts only while it is
        // in the inventory. Checked when it changes, on a container change of its form and every 250 ms.
        bool ActiveBowAvailable(std::uint32_t bowID) {
            const auto uid = IntegratedBow::GetBowConfig().chosenBowUniqueID.load(std::memory_order_relaxed);
            const auto now = Clock::now();
            if (bowID != g_availBowID || uid != g_availBowUID || g_bowDirty.exchange(false, std::memory_order_relaxed) ||
                now - g_bowAt >= kCountRefresh) {
                g_availBowID = bowID;
                g_availBowUID = uid;
                g_watchedBow.store(bowID, std::memory_order_relaxed);
                g_bowAvailable = bowID != 0 && BowState::IsBowCopyAvailable(bowID, uid);
                g_bowAt = now;
            }
            return g_bowAvailable;
        }
    }

    void MarkPreview() { g_previewAtMs.store(NowMs(), std::memory_order_relaxed); }

    void RegisterSinks() {
        if (auto* holder = RE::ScriptEventSourceHolder::GetSingleton()) {
            holder->AddEventSink<RE::TESContainerChangedEvent>(ContainerSink::Get());
            spdlog::info("[HUD] container change sink registered");
        }
    }

    void OnFrame() {
        HudSnapshot s;

        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* ui = RE::UI::GetSingleton();
        if (!player || !ui || HardBlocked(ui)) {
            Snapshot::Publish(s);
            return;
        }

        const HudStyle st = Style::Snapshot();
        s.preview = NowMs() - g_previewAtMs.load(std::memory_order_relaxed) < kPreviewWindow.count();

        // The chosen bow (FR-001, FR-004).
        const auto bowID = IntegratedBow::GetBowConfig().chosenBowFormID.load(std::memory_order_relaxed);
        const auto* bow = bowID ? RE::TESForm::LookupByID<RE::TESObjectWEAP>(bowID) : nullptr;
        // Spec 007: an active bow out of the inventory is "no bow" (the HUD hides, unless ShowWithoutItems).
        if (bow && !ActiveBowAvailable(bowID)) bow = nullptr;

        // The arrow the bow mode will use: the preferred one, otherwise the equipped one (FR-002).
        RE::TESAmmo* ammo = BowState::GetPreferredArrow();
        if (!ammo) ammo = player->GetCurrentAmmo();

        bool show = st.enabled;
        if (!s.preview) {
            show = show && (bow || st.showWithoutItems) && !MenuOpen(ui) && !GameHudHidden(ui) && RulesWantHud(st, player);
        }
        s.shouldDraw = show;

        if (bow) {
            s.bowFormID = bow->GetFormID();
            s.bowKind = bow->IsCrossbow() ? WeaponKind::Crossbow : WeaponKind::Bow;
            if (s.bowFormID != g_lastBowID) {
                g_lastBowID = s.bowFormID;
                g_bowIcon = ResolveIcon(bow, "bow");
            }
            s.bowIcon = g_bowIcon;
        } else {
            g_lastBowID = 0;
            g_bowIcon = {};
        }

        if (ammo) {
            s.ammoFormID = ammo->GetFormID();
            s.ammoKind = ammo->IsBolt() ? AmmoKind::Bolt : AmmoKind::Arrow;
            if (s.ammoFormID != g_lastAmmoID) {
                g_lastAmmoID = s.ammoFormID;
                g_ammoIcon = ResolveIcon(ammo, "ammo");
                g_watchedAmmo.store(s.ammoFormID, std::memory_order_relaxed);
                g_countDirty.store(true, std::memory_order_relaxed);
            }
            s.ammoIcon = g_ammoIcon;

            // The count (FR-003, research R7): on a container change of this ammo, when the ammo changes, and every
            // 250 ms as a safety net; only while the HUD is shown.
            const auto now = Clock::now();
            // Spec 006: also while the choose popup is open, which shows the same count.
            if ((show || Popup::IsOpen()) &&
                (g_countDirty.exchange(false, std::memory_order_relaxed) || now - g_countAt >= kCountRefresh)) {
                g_count = CountInInventory(player, ammo);
                g_countAt = now;
            }
            s.ammoCount = g_count;
        } else {
            g_lastAmmoID = 0;
            g_ammoIcon = {};
            g_watchedAmmo.store(0, std::memory_order_relaxed);
            g_count = 0;
        }

        // The preview with no bow chosen: built-in bow and arrow icons and a sample count.
        if (s.preview && !bow) {
            s.bowKind = WeaponKind::Bow;
            s.bowIcon = {};
            s.ammoKind = AmmoKind::Arrow;
            s.ammoIcon = {};
            s.ammoCount = kPreviewCount;
        }

        FillActivationHint(s, st);
        Snapshot::Publish(s);
    }

    void BuildSetsSnapshot(bool preview) {
        SetsSnapshot out;
        auto* player = RE::PlayerCharacter::GetSingleton();
        const int n = BowState::BowSets::VisibleCount();
        out.count = static_cast<std::uint8_t>(n);
        out.active = BowState::BowSets::Active();

        for (int i = 0; i < n; ++i) {
            const auto idx = static_cast<std::size_t>(i);
            const auto& set = BowState::BowSets::At(idx);
            SetView& v = out.sets[idx];
            v.empty = set.IsEmpty();
            v.hasBow = set.HasBow();
            v.available = player && BowState::BowSets::IsAvailable(idx);

            if (const auto* bow = set.bowFormID ? RE::TESForm::LookupByID<RE::TESObjectWEAP>(set.bowFormID) : nullptr) {
                v.bowFormID = bow->GetFormID();
                v.bowKind = bow->IsCrossbow() ? WeaponKind::Crossbow : WeaponKind::Bow;
                v.bowIcon = CachedIcon(bow, "bow");
                v.bowName = bow->GetName();
            }
            if (auto* ammo = set.arrowFormID ? RE::TESForm::LookupByID<RE::TESAmmo>(set.arrowFormID) : nullptr) {
                v.ammoFormID = ammo->GetFormID();
                v.ammoKind = ammo->IsBolt() ? AmmoKind::Bolt : AmmoKind::Arrow;
                v.ammoIcon = CachedIcon(ammo, "ammo");
                v.ammoCount = player ? CountInInventory(player, ammo) : 0;
                v.ammoName = ammo->GetName();
            }
            if (preview && v.empty) {
                v.sample = true;
                v.available = true;
                v.ammoCount = kPreviewCount;
            }
        }
        Snapshot::PublishSets(out);
    }
}
