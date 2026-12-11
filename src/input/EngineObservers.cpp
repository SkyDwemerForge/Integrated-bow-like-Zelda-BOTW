#include "Input/EngineObservers.h"

#include <array>
#include <cstddef>
#include <functional>
#include <mutex>

#include "HookUtil.hpp"
#include "Input/BowTrace.h"
#include "Input/Observation.h"
#include "PCH.h"

namespace BowInput::EngineObservers {
    namespace {
        // Depth of TESActionData::Process calls for the player on this thread (research R7: a graph event sent while
        // one runs, outside a delivery scope, comes from real input).
        thread_local int t_playerProcessDepth = 0;  // NOSONAR
        thread_local bool t_realInputDispatch = false;  // NOSONAR

        [[nodiscard]] Observation MakeObservation(ObservationKind kind) noexcept {
            Observation obs;
            obs.kind = kind;
            obs.frame = BowTrace::Frame();
            obs.threadIsMain = BowTrace::IsMainThread();
            obs.threadId = ::GetCurrentThreadId();
            return obs;
        }

        [[nodiscard]] RE::Actor* ActorFromContext(const RE::hkbContext& a_context) noexcept {
            if (!a_context.character) return nullptr;
            // The hkbCharacter lives inside its BShkbAnimationGraph (characterInstance, offset 0xC0), as in
            // SkipEquipAnimation src/hook.cpp.
            const auto* graph = reinterpret_cast<const RE::BShkbAnimationGraph*>(
                reinterpret_cast<const std::byte*>(a_context.character) - 0xC0);
            return graph->holder;
        }

        // ---- Stage 3: the action the game runs for the player ---------------------------------------------------
        // Detour on the perform-action function RELOCATION_ID(40551, 41557), the one mods such as TDM call to run an
        // action (research R5, plan B, T020). Scenario 0 (2026-12-10) showed that the player's attack actions do not go
        // through the TESActionData::Process vfunc, while this function sees all of them, including the few the vfunc
        // saw (the vfunc runs inside it).
        struct ActionPerformDetour {
            using Fn = bool(RE::TESActionData*);
            static inline Fn* func{nullptr};

            static bool CallOriginal(RE::TESActionData* a_this) { return func ? func(a_this) : false; }

            static bool thunk(RE::TESActionData* a_this) {
                auto const* player = RE::PlayerCharacter::GetSingleton();
                // G5: other actors only pay a pointer compare.
                if (!a_this || !player || a_this->source.get() != player) {
                    return CallOriginal(a_this);
                }

                const bool inScope = DeliveryScope::IsActive();
                const std::uint32_t commandId = inScope ? DeliveryScope::CurrentCommandId() : 0;

                // G4, single exception (research R6, T023): the release the mod hands over to cancel a shot clears the
                // handler but never reaches the game.
                const bool suppressed =
                    inScope && DeliveryScope::SuppressRelease() && IsReleaseAction(a_this->action);

                bool ret = false;
                if (!suppressed) {
                    ++t_playerProcessDepth;
                    ret = CallOriginal(a_this);
                    --t_playerProcessDepth;
                }

                ActionResult result;
                result.kind = ret ? ActionKind::Accepted : ActionKind::Refused;
                result.action = a_this->action;
                if (!a_this->animEvent.empty()) {
                    result.animEvent.Assign(std::string_view{a_this->animEvent.c_str(), a_this->animEvent.size()});
                }
                result.result = a_this->result;
                result.link = inScope ? ActionLink::InScope : ActionLink::Unlinked;
                result.suppressed = suppressed;

                if (inScope) DeliveryScope::RecordAction(result);

                if (inScope || ObservationQueue::IsAcceptingPlayerObservations()) {
                    Observation obs = MakeObservation(ObservationKind::Action);
                    obs.commandId = commandId;
                    if (inScope) {
                        obs.source = ObservationSource::Mod;
                    } else if (t_realInputDispatch) {
                        obs.source = ObservationSource::Real;
                    }
                    obs.action = result;
                    ObservationQueue::Get().Push(obs);
                }

                return ret;
            }
        };

        // ---- Stage 4: IAnimationGraphManagerHolder::NotifyAnimationGraph (vfunc 0x01 of VTABLE_PlayerCharacter[3])

        struct NotifyAnimationGraphHook {
            using Fn = bool(RE::IAnimationGraphManagerHolder*, const RE::BSFixedString&);
            static inline std::uintptr_t func{0};

            static bool CallOriginal(RE::IAnimationGraphManagerHolder* a_this, const RE::BSFixedString& a_event) {
                return func != 0 ? reinterpret_cast<Fn*>(func)(a_this, a_event) : false;
            }

            static bool thunk(RE::IAnimationGraphManagerHolder* a_this, const RE::BSFixedString& a_event) {
                const bool ret = CallOriginal(a_this, a_event);

                auto* player = RE::PlayerCharacter::GetSingleton();
                if (!player || a_this != static_cast<RE::IAnimationGraphManagerHolder*>(player)) {
                    return ret;
                }
                if (!DeliveryScope::IsActive() && !ObservationQueue::IsAcceptingPlayerObservations()) return ret;

                Observation obs = MakeObservation(ObservationKind::GraphNotify);
                obs.accepted = ret;
                obs.text.Assign(std::string_view{a_event.c_str(), a_event.size()});
                if (DeliveryScope::IsActive()) {
                    obs.source = ObservationSource::Mod;
                    obs.commandId = DeliveryScope::CurrentCommandId();
                } else if (t_playerProcessDepth > 0) {
                    obs.source = ObservationSource::Real;
                }
                ObservationQueue::Get().Push(obs);

                return ret;
            }
        };

        // ---- Stage 5: hkbClipGenerator Activate (0x04) and Deactivate (0x07); no Update hook (research R8) -------

        void RecordClip(const RE::hkbClipGenerator* a_clip, ClipPhase a_phase) noexcept {
            // Spec 008 (research R2): a clip the graph activates inside a mod graph event (same thread, synchronous)
            // carries that command's id, so the controller knows its reload clip by id, not by file name.
            const bool inScope = DeliveryScope::IsActive();
            if (!inScope && !ObservationQueue::IsAcceptingPlayerObservations()) return;
            Observation obs = MakeObservation(ObservationKind::Clip);
            if (inScope) {
                obs.source = ObservationSource::Mod;
                obs.commandId = DeliveryScope::CurrentCommandId();
            }
            obs.clipPhase = a_phase;
            obs.text.Assign(a_clip->animationName.c_str());
            ObservationQueue::Get().Push(obs);
        }

        struct ClipActivateHook {
            using Fn = void(RE::hkbClipGenerator*, const RE::hkbContext&);
            static inline std::uintptr_t func{0};

            static void thunk(RE::hkbClipGenerator* a_this, const RE::hkbContext& a_context) {
                if (func != 0) reinterpret_cast<Fn*>(func)(a_this, a_context);

                auto const* player = RE::PlayerCharacter::GetSingleton();
                if (!a_this || !player || ActorFromContext(a_context) != player) return;
                RecordClip(a_this, ClipPhase::Activate);
            }
        };

        struct ClipDeactivateHook {
            using Fn = void(RE::hkbClipGenerator*, const RE::hkbContext&);
            static inline std::uintptr_t func{0};

            static void thunk(RE::hkbClipGenerator* a_this, const RE::hkbContext& a_context) {
                if (auto const* player = RE::PlayerCharacter::GetSingleton();
                    a_this && player && ActorFromContext(a_context) == player) {
                    RecordClip(a_this, ClipPhase::Deactivate);
                }

                if (func != 0) reinterpret_cast<Fn*>(func)(a_this, a_context);
            }
        };

        // ---- Stage 6: annotation de-duplication (FR-009) ---------------------------------------------------------

        struct RecentAnnotations {
            struct Entry {
                std::uint64_t frame = 0;
                std::size_t hash = 0;
            };

            std::mutex mutex;
            std::array<Entry, 16> entries{};
            std::size_t next = 0;

            // True when the tag was already recorded in this frame; records it otherwise.
            bool SeenThisFrame(std::uint64_t frame, std::size_t hash) noexcept {
                std::scoped_lock lk(mutex);
                for (const auto& e : entries) {
                    if (e.frame == frame && e.hash == hash) return true;
                }
                entries[next] = {frame, hash};
                next = (next + 1) % entries.size();
                return false;
            }
        };

        RecentAnnotations& GetRecentAnnotations() noexcept {
            static RecentAnnotations s;  // NOSONAR
            return s;
        }
    }

    void RecordAnnotation(std::string_view tag) noexcept {
        if (!ObservationQueue::IsAcceptingPlayerObservations()) return;
        Observation obs = MakeObservation(ObservationKind::Annotation);
        obs.text.Assign(tag);
        obs.duplicate = GetRecentAnnotations().SeenThisFrame(obs.frame, std::hash<std::string_view>{}(tag));
        ObservationQueue::Get().Push(obs);
    }

    RealInputDispatchScope::RealInputDispatchScope() noexcept : outer_(!t_realInputDispatch) {
        t_realInputDispatch = true;
    }

    RealInputDispatchScope::~RealInputDispatchScope() {
        if (outer_) t_realInputDispatch = false;
    }

    void Install() {
        // Fails the load, like every detour of the mod, if the Address Library lacks the id (spec, Assumptions).
        Hook::stl::write_detour<ActionPerformDetour>(RELOCATION_ID(40551, 41557));

        // VTABLE_PlayerCharacter[3] = IAnimationGraphManagerHolder (as in SkipEquipAnimation).
        REL::Relocation<std::uintptr_t> holderVtbl{RE::VTABLE_PlayerCharacter[3]};
        NotifyAnimationGraphHook::func = holderVtbl.write_vfunc(0x01, NotifyAnimationGraphHook::thunk);

        REL::Relocation<std::uintptr_t> clipVtbl{RE::VTABLE_hkbClipGenerator[0]};
        ClipActivateHook::func = clipVtbl.write_vfunc(0x04, ClipActivateHook::thunk);
        ClipDeactivateHook::func = clipVtbl.write_vfunc(0x07, ClipDeactivateHook::thunk);

        spdlog::info("[EngineObservers] installed action={} graph={} clip={}", ActionPerformDetour::func != nullptr,
                     NotifyAnimationGraphHook::func != 0,
                     ClipActivateHook::func != 0 && ClipDeactivateHook::func != 0);
    }

}
