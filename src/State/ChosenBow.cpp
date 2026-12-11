#include "State/ChosenBow.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Config/Config.h"
#include "PCH.h"
#include "State/BowSets.h"
#include "State/SessionState.h"

namespace BowState {
    namespace {
        constexpr std::array<std::string_view, 6> kQualityTags{"fine",     "superior", "exquisite",
                                                               "flawless", "epic",     "legendary"};

        constexpr const char* kChosenTag = " (chosen)";
        constexpr std::size_t kTagLen = 9;

        void TrimTrailingSpaces(std::string& s) {
#ifdef INTEGRATEDBOW_DEBUG
            const auto before = s.size();
#endif
            while (!s.empty() && s.back() == ' ') {
                s.pop_back();
            }
            BOW_DEBUG_LOG("[ChosenBow] TrimTrailingSpaces before='{}' after='{}' removed={}",
                          std::string(s.c_str(), before <= s.size() ? s.size() : s.size()), s, before - s.size());
        }

        bool IsTemperingTag(std::string_view inside) {
            BOW_DEBUG_LOG("[ChosenBow] IsTemperingTag checking '{}'", inside);

            for (auto q : kQualityTags) {
                if (inside.size() != q.size()) {
                    continue;
                }

                bool match = true;
                for (std::size_t i = 0; i < q.size(); ++i) {
                    if (static_cast<char>(std::tolower(static_cast<unsigned char>(inside[i]))) != q[i]) {
                        match = false;
                        break;
                    }
                }

                if (match) {
                    BOW_DEBUG_LOG("[ChosenBow] IsTemperingTag matched '{}'", q);
                    return true;
                }
            }

            BOW_DEBUG_LOG("[ChosenBow] IsTemperingTag no match for '{}'", inside);
            return false;
        }

        void RemoveChosenTagInplace(std::string& s) {
            constexpr std::string_view tag{" (chosen)"};

            BOW_DEBUG_LOG("[ChosenBow] RemoveChosenTagInplace input='{}'", s);

            for (;;) {
                auto pos = s.find(tag);
                if (pos == std::string::npos) {
                    break;
                }

                BOW_DEBUG_LOG("[ChosenBow] RemoveChosenTagInplace removing at pos={}", pos);
                s.erase(pos, tag.size());
            }

            TrimTrailingSpaces(s);
            BOW_DEBUG_LOG("[ChosenBow] RemoveChosenTagInplace output='{}'", s);
        }

        void StripTemperingSuffixes(std::string& name) {
            BOW_DEBUG_LOG("[ChosenBow] StripTemperingSuffixes input='{}'", name);

            TrimTrailingSpaces(name);
            for (;;) {
                if (name.size() < 3 || name.back() != ')') {
                    break;
                }

                const auto open = name.rfind('(');
                if (open == std::string::npos || open == 0 || name[open - 1] != ' ') {
                    break;
                }

                const std::string_view inside{name.data() + open + 1, name.size() - open - 2};
                BOW_DEBUG_LOG("[ChosenBow] StripTemperingSuffixes candidate suffix='{}'", inside);

                if (!IsTemperingTag(inside)) {
                    break;
                }

                BOW_DEBUG_LOG("[ChosenBow] StripTemperingSuffixes removing suffix='{}'", inside);
                name.erase(open - 1);
                TrimTrailingSpaces(name);
            }

            TrimTrailingSpaces(name);
            BOW_DEBUG_LOG("[ChosenBow] StripTemperingSuffixes output='{}'", name);
        }

        void RemoveChosenTag(RE::TESBoundObject const* base, RE::ExtraDataList* extra) {
            BOW_DEBUG_LOG("[ChosenBow] RemoveChosenTag begin base={} extra={}", static_cast<const void*>(base),
                          static_cast<void*>(extra));

            if (!base || !extra) {
                BOW_DEBUG_LOG("[ChosenBow] RemoveChosenTag early return: base or extra null");
                return;
            }

            auto* tdd = extra->GetExtraTextDisplayData();
            if (!tdd) {
                BOW_DEBUG_LOG("[ChosenBow] RemoveChosenTag no ExtraTextDisplayData");
                return;
            }

            const char* cstr = tdd->displayName.c_str();
            if (!cstr || !*cstr) {
                BOW_DEBUG_LOG("[ChosenBow] RemoveChosenTag empty display name, removing TextDisplayData");
                extra->RemoveByType(RE::ExtraDataType::kTextDisplayData);
                return;
            }

            std::string name{cstr};
            BOW_DEBUG_LOG("[ChosenBow] RemoveChosenTag original display name='{}'", name);

            RemoveChosenTagInplace(name);
            StripTemperingSuffixes(name);

            if (name.empty()) {
                BOW_DEBUG_LOG("[ChosenBow] RemoveChosenTag final name empty, removing TextDisplayData");
                extra->RemoveByType(RE::ExtraDataType::kTextDisplayData);
            } else {
                BOW_DEBUG_LOG("[ChosenBow] RemoveChosenTag setting display name to '{}'", name);
                tdd->SetName(name.c_str());
            }
        }

        void RemoveTagFromAnyTaggedInstance(RE::TESBoundObject* base) {
            BOW_DEBUG_LOG("[ChosenBow] RemoveTagFromAnyTaggedInstance begin base={}", static_cast<void*>(base));

            if (!base) {
                BOW_DEBUG_LOG("[ChosenBow] RemoveTagFromAnyTaggedInstance early return: base null");
                return;
            }

            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                BOW_DEBUG_LOG("[ChosenBow] RemoveTagFromAnyTaggedInstance early return: player null");
                return;
            }

            auto inventory = player->GetInventory();
            BOW_DEBUG_LOG("[ChosenBow] RemoveTagFromAnyTaggedInstance inventory entries={}", inventory.size());

            for (auto const& [obj, data] : inventory) {
                BOW_DEBUG_LOG("[ChosenBow] RemoveTagFromAnyTaggedInstance scanning obj={} targetBase={}",
                              static_cast<const void*>(obj), static_cast<void*>(base));

                if (obj != base) {
                    continue;
                }

                auto const* entry = data.second.get();
                if (!entry) {
                    BOW_DEBUG_LOG("[ChosenBow] RemoveTagFromAnyTaggedInstance entry null");
                    return;
                }

                if (!entry->extraLists) {
                    BOW_DEBUG_LOG("[ChosenBow] RemoveTagFromAnyTaggedInstance entry has no extraLists");
                    return;
                }

                BOW_DEBUG_LOG("[ChosenBow] RemoveTagFromAnyTaggedInstance found entry extraLists size={}",
                              entry->extraLists->size());

                for (auto* x : *entry->extraLists) {
                    BOW_DEBUG_LOG("[ChosenBow] RemoveTagFromAnyTaggedInstance examining extra={}",
                                  static_cast<void*>(x));

                    if (!x) {
                        continue;
                    }

                    const char* disp = x->GetDisplayName(base);
                    if (!disp) {
                        BOW_DEBUG_LOG("[ChosenBow] RemoveTagFromAnyTaggedInstance display name null");
                        continue;
                    }

                    BOW_DEBUG_LOG("[ChosenBow] RemoveTagFromAnyTaggedInstance display='{}'", disp);

                    const std::size_t len = std::strlen(disp);
                    if (len >= kTagLen && std::memcmp(disp + (len - kTagLen), kChosenTag, kTagLen) == 0) {
                        BOW_DEBUG_LOG("[ChosenBow] RemoveTagFromAnyTaggedInstance found tagged instance extra={}",
                                      static_cast<void*>(x));
                        RemoveChosenTag(base, x);
                    }
                }

                BOW_DEBUG_LOG("[ChosenBow] RemoveTagFromAnyTaggedInstance finished target base");
                return;
            }

            BOW_DEBUG_LOG("[ChosenBow] RemoveTagFromAnyTaggedInstance target base not found in inventory");
        }

        RE::InventoryEntryData* FindLiveInventoryEntryForBase(RE::TESBoundObject const* base) {
            BOW_DEBUG_LOG("[ChosenBow] FindLiveInventoryEntryForBase begin base={}", static_cast<const void*>(base));

            if (!base) {
                BOW_DEBUG_LOG("[ChosenBow] FindLiveInventoryEntryForBase early return: base null");
                return nullptr;
            }

            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                BOW_DEBUG_LOG("[ChosenBow] FindLiveInventoryEntryForBase early return: player null");
                return nullptr;
            }

            auto const* changes = player->GetInventoryChanges();
            BOW_DEBUG_LOG("[ChosenBow] FindLiveInventoryEntryForBase changes={}", static_cast<const void*>(changes));

            if (!changes || !changes->entryList) {
                BOW_DEBUG_LOG("[ChosenBow] FindLiveInventoryEntryForBase early return: changes or entryList null");
                return nullptr;
            }

            BOW_DEBUG_LOG("[ChosenBow] FindLiveInventoryEntryForBase entryList={} size={}",
                          static_cast<const void*>(changes->entryList), changes->entryList->size());

            for (auto* entry : *changes->entryList) {
                BOW_DEBUG_LOG("[ChosenBow] FindLiveInventoryEntryForBase scanning entry={} object={} extraLists={}",
                              static_cast<void*>(entry), entry ? static_cast<void*>(entry->object) : nullptr,
                              entry ? static_cast<const void*>(entry->extraLists) : nullptr);

                if (!entry || !entry->object) {
                    continue;
                }

                if (entry->object == base) {
                    BOW_DEBUG_LOG("[ChosenBow] FindLiveInventoryEntryForBase matched entry={}",
                                  static_cast<void*>(entry));
                    return entry;
                }
            }

            BOW_DEBUG_LOG("[ChosenBow] FindLiveInventoryEntryForBase no entry found for base={}",
                          static_cast<const void*>(base));
            return nullptr;
        }

        RE::ExtraDataList* EnsureInstanceExtraForBase(RE::TESBoundObject* base) {
            BOW_DEBUG_LOG("[ChosenBow] EnsureInstanceExtraForBase begin base={}", static_cast<void*>(base));

            if (!base) {
                BOW_DEBUG_LOG("[ChosenBow] EnsureInstanceExtraForBase early return: base null");
                return nullptr;
            }

            auto* entry = FindLiveInventoryEntryForBase(base);
            if (!entry) {
                BOW_DEBUG_LOG("[ChosenBow] EnsureInstanceExtraForBase early return: entry null");
                return nullptr;
            }

            BOW_DEBUG_LOG("[ChosenBow] EnsureInstanceExtraForBase entry={} extraLists={}", static_cast<void*>(entry),
                          static_cast<const void*>(entry->extraLists));

            if (entry->extraLists) {
                BOW_DEBUG_LOG("[ChosenBow] EnsureInstanceExtraForBase existing extraLists size={}",
                              entry->extraLists->size());

                for (auto* extra : *entry->extraLists) {
                    BOW_DEBUG_LOG("[ChosenBow] EnsureInstanceExtraForBase existing extra={}",
                                  static_cast<void*>(extra));

                    if (extra) {
                        BOW_DEBUG_LOG("[ChosenBow] EnsureInstanceExtraForBase reusing extra={}",
                                      static_cast<void*>(extra));
                        return extra;
                    }
                }

                BOW_DEBUG_LOG("[ChosenBow] EnsureInstanceExtraForBase extraLists exists but all entries null");
            } else {
                BOW_DEBUG_LOG("[ChosenBow] EnsureInstanceExtraForBase entry has no extraLists yet");
            }

            auto* extra = new RE::ExtraDataList();
            if (!extra) {
                BOW_DEBUG_LOG("[ChosenBow] EnsureInstanceExtraForBase failed to allocate ExtraDataList");
                return nullptr;
            }

            BOW_DEBUG_LOG("[ChosenBow] EnsureInstanceExtraForBase allocated new extra={}", static_cast<void*>(extra));

            entry->AddExtraList(extra);

            BOW_DEBUG_LOG("[ChosenBow] EnsureInstanceExtraForBase after AddExtraList extraLists={} size={}",
                          static_cast<const void*>(entry->extraLists),
                          entry->extraLists ? entry->extraLists->size() : 0);

            return extra;
        }

        RE::ExtraUniqueID* GetExtraUniqueID(RE::ExtraDataList* extra) {
            BOW_DEBUG_LOG("[ChosenBow] GetExtraUniqueID extra={}", static_cast<void*>(extra));

            if (!extra) {
                BOW_DEBUG_LOG("[ChosenBow] GetExtraUniqueID early return: extra null");
                return nullptr;
            }

            auto* uid = extra->GetByType<RE::ExtraUniqueID>();
            BOW_DEBUG_LOG("[ChosenBow] GetExtraUniqueID result={}", static_cast<void*>(uid));
            return uid;
        }

        // The game numbers item-unique-ID marks with one counter per inventory, and resolves an inventory item's
        // script (OnEquipped, OnUnequipped...) from that number. A mark that repeats another item's number makes
        // the game deliver this bow's events to that item's script (e.g. Perk Point Book's "Ancient Text").
        // Calls a_fn(object, extra, mark) for every ExtraDataList with an item-unique-ID mark in the player's
        // inventory; stops early when a_fn returns true.
        template <class Fn>
        void ForEachInventoryMark(Fn&& a_fn) {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto const* changes = player ? player->GetInventoryChanges() : nullptr;
            if (!changes || !changes->entryList) return;

            for (auto* entry : *changes->entryList) {
                if (!entry || !entry->object || !entry->extraLists) continue;
                const bool stop = std::ranges::any_of(*entry->extraLists, [&](RE::ExtraDataList* extra) {
                    auto const* xid = extra ? extra->GetByType<RE::ExtraUniqueID>() : nullptr;
                    return xid && a_fn(entry->object, extra, xid);
                });
                if (stop) return;
            }
        }

        bool IsUniqueIDUsedElsewhere(std::uint16_t uid, RE::ExtraDataList const* self) {
            bool used = false;
            ForEachInventoryMark([&](RE::TESBoundObject*, RE::ExtraDataList const* extra, RE::ExtraUniqueID const* xid) {
                used = extra != self && xid->uniqueID == uid;
                return used;
            });
            return used;
        }

        // Owner 0 only comes from older versions of this mod, which also picked the number without the game's
        // counter: such a mark is replaced even when it does not collide yet.
        const char* InvalidUniqueIDReason(RE::ExtraDataList const* extra, RE::ExtraUniqueID const* xid) {
            if (xid->baseID == 0) return "owner0";
            if (IsUniqueIDUsedElsewhere(xid->uniqueID, extra)) return "duplicate";
            return nullptr;
        }

        RE::ExtraUniqueID* EnsureExtraUniqueID(RE::TESBoundObject const* base, RE::ExtraDataList* extra) {
            if (!base || !extra) {
                BOW_DEBUG_LOG("[ChosenBow] EnsureExtraUniqueID early return: base or extra null");
                return nullptr;
            }

            auto* existing = GetExtraUniqueID(extra);
            const char* invalidReason = existing ? InvalidUniqueIDReason(extra, existing) : nullptr;

            if (existing && !invalidReason) {
                BOW_DEBUG_LOG("[UniqueID] chosen bow form={:08X} action=reused owner={:08X} uid={}",
                              base->GetFormID(), existing->baseID, existing->uniqueID);
                return existing;
            }

            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* changes = player ? player->GetInventoryChanges() : nullptr;
            if (!changes) {
                // No inventory to number against: keep what there is and retry on the next resolution.
                BOW_DEBUG_LOG("[UniqueID] chosen bow form={:08X} no inventory changes, mark not created",
                              base->GetFormID());
                return existing;
            }

            // Same owner and counter the game uses for the marks it creates in the player's inventory.
            const RE::FormID owner = player->GetFormID();
            const std::uint16_t newID = changes->GetNextUniqueID();

            if (existing) {
                // Rewritten in place: the ExtraDataList, which identifies the chosen copy (and DIII's
                // condition), stays the same.
                [[maybe_unused]] const auto oldOwner = existing->baseID;
                [[maybe_unused]] const auto oldID = existing->uniqueID;
                existing->baseID = owner;
                existing->uniqueID = newID;
                BOW_DEBUG_LOG(
                    "[UniqueID] chosen bow form={:08X} action=repaired owner={:08X} uid={} old_owner={:08X} "
                    "old_uid={} reason={}",
                    base->GetFormID(), owner, newID, oldOwner, oldID, invalidReason);
                return existing;
            }

            auto* uid = new RE::ExtraUniqueID(owner, newID);
            extra->Add(uid);
            BOW_DEBUG_LOG("[UniqueID] chosen bow form={:08X} action=created owner={:08X} uid={}", base->GetFormID(),
                          owner, newID);
            return uid;
        }

        // The chosen copy's mark number after creating, reusing or repairing it; 0 when it cannot be marked yet.
        std::uint16_t ResolveUniqueID(RE::TESBoundObject const* base, RE::ExtraDataList* extra) {
            auto const* xid = EnsureExtraUniqueID(base, extra);
            return xid ? xid->uniqueID : 0;
        }
    }

    void DumpInventoryUniqueIDs([[maybe_unused]] std::string_view reason) {
#ifdef INTEGRATEDBOW_DEBUG
        struct Mark {
            RE::TESBoundObject* object;
            RE::ExtraDataList* extra;
            RE::FormID owner;
            std::uint16_t uid;
        };
        std::vector<Mark> marks;
        ForEachInventoryMark([&](RE::TESBoundObject* object, RE::ExtraDataList* extra, RE::ExtraUniqueID const* xid) {
            marks.push_back({object, extra, xid->baseID, xid->uniqueID});
            return false;
        });

        // The game's counter is per inventory: a number used twice collides whatever the owners are.
        std::map<std::uint16_t, int> seen;
        for (auto const& m : marks) ++seen[m.uid];
        const auto duplicates = std::ranges::count_if(seen, [](auto const& kv) { return kv.second > 1; });

        BOW_DEBUG_LOG("[UniqueID] dump begin reason={} count={}", reason, marks.size());
        for (auto const& m : marks) {
            const char* name = m.extra->GetDisplayName(m.object);
            BOW_DEBUG_LOG("[UniqueID] item form={:08X} name='{}' owner={:08X} uid={}", m.object->GetFormID(),
                          name ? name : "", m.owner, m.uid);
        }
        BOW_DEBUG_LOG("[UniqueID] dump end duplicates={}", duplicates);
#endif
    }

    void LogEquipCall([[maybe_unused]] std::string_view phase, [[maybe_unused]] bool equip,
                      [[maybe_unused]] RE::TESBoundObject const* object,
                      [[maybe_unused]] RE::ExtraDataList* extra) {
#ifdef INTEGRATEDBOW_DEBUG
        if (!object) return;
        auto const* xid = extra ? extra->GetByType<RE::ExtraUniqueID>() : nullptr;
        BOW_DEBUG_LOG("[Equip] {} {} form={:08X} name='{}' extra={} uid={}", phase, equip ? "equip" : "unequip",
                      object->GetFormID(), object->GetName(), static_cast<void*>(extra), xid ? xid->uniqueID : 0);
#endif
    }

    std::uint16_t EnsureUniqueID(RE::TESBoundObject const* base, RE::ExtraDataList* extra) {
        return ResolveUniqueID(base, extra);
    }

    bool IsBowCopyAvailable(std::uint32_t formID, std::uint16_t uniqueID) {
        if (formID == 0) return false;
        auto* weap = RE::TESForm::LookupByID<RE::TESObjectWEAP>(formID);
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!weap || !player) return false;
        auto* base = weap->As<RE::TESBoundObject>();

        const auto counts = player->GetInventoryCounts([base](RE::TESBoundObject& obj) { return &obj == base; });
        if (const auto it = counts.find(base); it == counts.end() || it->second <= 0) {
            return false;
        }
        if (uniqueID == 0) return true;

        auto const* changes = player->GetInventoryChanges();
        if (!changes || !changes->entryList) return false;
        for (auto const* entry : *changes->entryList) {
            if (!entry || entry->object != base || !entry->extraLists) continue;
            for (auto* extra : *entry->extraLists) {
                auto const* xid = extra ? extra->GetByType<RE::ExtraUniqueID>() : nullptr;
                if (xid && xid->uniqueID == uniqueID) return true;
            }
        }
        return false;
    }

    RE::ExtraDataList* FindAnyInstanceExtraForBase(RE::TESBoundObject const* base) {
        BOW_DEBUG_LOG("[ChosenBow] FindAnyInstanceExtraForBase begin base={}", static_cast<const void*>(base));

        if (!base) {
            BOW_DEBUG_LOG("[ChosenBow] FindAnyInstanceExtraForBase early return: base null");
            return nullptr;
        }

        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player) {
            BOW_DEBUG_LOG("[ChosenBow] FindAnyInstanceExtraForBase early return: player null");
            return nullptr;
        }

        auto inventory = player->GetInventory([base](RE::TESBoundObject const& obj) { return &obj == base; });
        BOW_DEBUG_LOG("[ChosenBow] FindAnyInstanceExtraForBase filtered inventory entries={}", inventory.size());

        for (auto const& [obj, data] : inventory) {
            if (obj != base) {
                continue;
            }

            auto const* entry = data.second.get();
            BOW_DEBUG_LOG("[ChosenBow] FindAnyInstanceExtraForBase entry={} extraLists={}",
                          static_cast<const void*>(entry),
                          entry ? static_cast<const void*>(entry->extraLists) : nullptr);

            if (!entry || !entry->extraLists) {
                continue;
            }

            for (auto* extra : *entry->extraLists) {
                BOW_DEBUG_LOG("[ChosenBow] FindAnyInstanceExtraForBase candidate extra={}", static_cast<void*>(extra));
                if (extra) {
                    BOW_DEBUG_LOG("[ChosenBow] FindAnyInstanceExtraForBase returning extra={}",
                                  static_cast<void*>(extra));
                    return extra;
                }
            }
        }

        BOW_DEBUG_LOG("[ChosenBow] FindAnyInstanceExtraForBase none found");
        return nullptr;
    }

    RE::ExtraDataList* FindLiveExtraByUniqueID(RE::TESBoundObject const* base, std::uint16_t uniqueID) {
        BOW_DEBUG_LOG("[ChosenBow] FindLiveExtraByUniqueID begin base={} uniqueID={}", static_cast<const void*>(base),
                      uniqueID);

        if (!base || uniqueID == 0) {
            BOW_DEBUG_LOG("[ChosenBow] FindLiveExtraByUniqueID early return: base null or uniqueID zero");
            return nullptr;
        }

        auto const* entry = FindLiveInventoryEntryForBase(base);
        BOW_DEBUG_LOG("[ChosenBow] FindLiveExtraByUniqueID live entry={}", static_cast<const void*>(entry));

        if (!entry || !entry->extraLists) {
            BOW_DEBUG_LOG("[ChosenBow] FindLiveExtraByUniqueID early return: entry null or extraLists null");
            return nullptr;
        }

        BOW_DEBUG_LOG("[ChosenBow] FindLiveExtraByUniqueID extraLists={} size={}",
                      static_cast<const void*>(entry->extraLists), entry->extraLists->size());

        for (auto* extra : *entry->extraLists) {
            BOW_DEBUG_LOG("[ChosenBow] FindLiveExtraByUniqueID scanning extra={}", static_cast<void*>(extra));

            if (!extra) {
                continue;
            }

            auto const* xid = extra->GetByType<RE::ExtraUniqueID>();
            BOW_DEBUG_LOG("[ChosenBow] FindLiveExtraByUniqueID extra={} xid={} xidValue={}", static_cast<void*>(extra),
                          static_cast<const void*>(xid), xid ? xid->uniqueID : 0);

            if (xid && xid->uniqueID == uniqueID) {
                BOW_DEBUG_LOG("[ChosenBow] FindLiveExtraByUniqueID matched extra={} for uniqueID={}",
                              static_cast<void*>(extra), uniqueID);
                return extra;
            }
        }

        BOW_DEBUG_LOG("[ChosenBow] FindLiveExtraByUniqueID no extra found for uniqueID={}", uniqueID);
        return nullptr;
    }

    RE::ExtraDataList* ResolveLiveExtra(RE::TESBoundObject const* base, RE::ExtraDataList const* candidate) {
        BOW_DEBUG_LOG("[ChosenBow] ResolveLiveExtra begin base={} candidate={}", static_cast<const void*>(base),
                      static_cast<const void*>(candidate));

        if (!base || !candidate) {
            BOW_DEBUG_LOG("[ChosenBow] ResolveLiveExtra early return: base or candidate null");
            return nullptr;
        }

        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player) {
            BOW_DEBUG_LOG("[ChosenBow] ResolveLiveExtra early return: player null");
            return nullptr;
        }

        auto inventory = player->GetInventory();
        BOW_DEBUG_LOG("[ChosenBow] ResolveLiveExtra inventory entries={}", inventory.size());

        for (auto const& [obj, data] : inventory) {
            if (obj != base) {
                continue;
            }

            auto const* entry = data.second.get();
            BOW_DEBUG_LOG("[ChosenBow] ResolveLiveExtra entry={} extraLists={}", static_cast<const void*>(entry),
                          entry ? static_cast<const void*>(entry->extraLists) : nullptr);

            if (!entry || !entry->extraLists) {
                BOW_DEBUG_LOG("[ChosenBow] ResolveLiveExtra entry missing extraLists");
                return nullptr;
            }

            for (auto* x : *entry->extraLists) {
                BOW_DEBUG_LOG("[ChosenBow] ResolveLiveExtra comparing liveExtra={} candidate={}", static_cast<void*>(x),
                              static_cast<const void*>(candidate));
                if (x == candidate) {
                    BOW_DEBUG_LOG("[ChosenBow] ResolveLiveExtra matched candidate");
                    return x;
                }
            }

            BOW_DEBUG_LOG("[ChosenBow] ResolveLiveExtra base found but candidate not present");
            return nullptr;
        }

        BOW_DEBUG_LOG("[ChosenBow] ResolveLiveExtra base not found in inventory");
        return nullptr;
    }

    void LoadChosenBow(RE::TESObjectWEAP* bow, std::uint16_t uniqueID) {
        BOW_DEBUG_LOG("[ChosenBow] LoadChosenBow begin bow={} uniqueID={}", static_cast<void*>(bow), uniqueID);

        auto& st = Get();
        auto& cfg = IntegratedBow::GetBowConfig();

        st.chosenBow.base = nullptr;
        st.chosenBow.extra = nullptr;

        if (!bow) {
            BOW_DEBUG_LOG("[ChosenBow] LoadChosenBow early return: bow null");
            return;
        }

        auto* base = bow->As<RE::TESBoundObject>();
        if (!base) {
            BOW_DEBUG_LOG("[ChosenBow] LoadChosenBow early return: base null");
            return;
        }

        st.chosenBow.base = base;

        if (uniqueID != 0) {
            st.chosenBow.extra = FindLiveExtraByUniqueID(base, uniqueID);
            BOW_DEBUG_LOG("[ChosenBow] LoadChosenBow FindLiveExtraByUniqueID returned extra={}",
                          static_cast<void*>(st.chosenBow.extra));
        }

        bool usedFallback = false;
        if (!st.chosenBow.extra) {
            usedFallback = true;
            BOW_DEBUG_LOG(
                "[ChosenBow] LoadChosenBow uniqueID lookup failed, falling back to EnsureInstanceExtraForBase");
            st.chosenBow.extra = EnsureInstanceExtraForBase(base);
            BOW_DEBUG_LOG("[ChosenBow] LoadChosenBow EnsureInstanceExtraForBase returned extra={}",
                          static_cast<void*>(st.chosenBow.extra));
        }

        const std::uint16_t resolvedUniqueID = ResolveUniqueID(st.chosenBow.base, st.chosenBow.extra);

        cfg.chosenBowFormID.store(bow->GetFormID(), std::memory_order_relaxed);
        cfg.chosenBowUniqueID.store(resolvedUniqueID, std::memory_order_relaxed);
        cfg.Save();

        RemoveTagFromAnyTaggedInstance(base);

        BOW_DEBUG_LOG("[ChosenBow] LoadChosenBow end base={} extra={} resolvedUniqueID={} usedFallback={}",
                      static_cast<void*>(st.chosenBow.base), static_cast<void*>(st.chosenBow.extra), resolvedUniqueID,
                      usedFallback);
    }

    bool ClearChosenBow() {
        BOW_DEBUG_LOG("[ChosenBow] ClearChosenBow begin");

        auto& st = Get();
        auto& cfg = IntegratedBow::GetBowConfig();

        BOW_DEBUG_LOG("[ChosenBow] ClearChosenBow current base={} extra={}", static_cast<void*>(st.chosenBow.base),
                      static_cast<void*>(st.chosenBow.extra));

        const bool hadBow = st.chosenBow.base != nullptr || cfg.chosenBowFormID.load(std::memory_order_relaxed) != 0u;

        if (st.chosenBow.base && st.chosenBow.extra) {
            RemoveChosenTag(st.chosenBow.base, st.chosenBow.extra);
        }

        st.chosenBow.base = nullptr;
        st.chosenBow.extra = nullptr;
        cfg.chosenBowFormID.store(0u, std::memory_order_relaxed);
        cfg.chosenBowUniqueID.store(0u, std::memory_order_relaxed);
        cfg.Save();

        BOW_DEBUG_LOG("[ChosenBow] ClearChosenBow end hadBow={}", hadBow);
        return hadBow;
    }

    bool EnsureChosenBowInInventory() {
        BOW_DEBUG_LOG("[ChosenBow] EnsureChosenBowInInventory begin");

        auto& st = Get();
        auto& cfg = IntegratedBow::GetBowConfig();
        auto* player = RE::PlayerCharacter::GetSingleton();

        if (!player) {
            BOW_DEBUG_LOG("[ChosenBow] EnsureChosenBowInInventory early return: player null");
            return false;
        }

        BOW_DEBUG_LOG("[ChosenBow] EnsureChosenBowInInventory current base={} extra={}",
                      static_cast<void*>(st.chosenBow.base), static_cast<void*>(st.chosenBow.extra));

        if (!st.chosenBow.base) {
            const auto id = cfg.chosenBowFormID.load(std::memory_order_relaxed);
            const auto uniqueID = cfg.chosenBowUniqueID.load(std::memory_order_relaxed);
            BOW_DEBUG_LOG("[ChosenBow] EnsureChosenBowInInventory no base in state, cfg formID={:08X}", id);

            if (id != 0) {
                if (auto* form = RE::TESForm::LookupByID<RE::TESObjectWEAP>(id)) {
                    BOW_DEBUG_LOG("[ChosenBow] EnsureChosenBowInInventory loading bow from config form={}",
                                  static_cast<void*>(form));
                    LoadChosenBow(form, uniqueID);
                } else {
                    BOW_DEBUG_LOG("[ChosenBow] EnsureChosenBowInInventory LookupByID failed");
                }
            }

            if (!st.chosenBow.base) {
                BOW_DEBUG_LOG("[ChosenBow] EnsureChosenBowInInventory still no base after config load");
                return false;
            }
        }

        auto const* chosenBase = st.chosenBow.base;
        auto inventory =
            player->GetInventory([chosenBase](RE::TESBoundObject const& obj) { return &obj == chosenBase; });

        BOW_DEBUG_LOG("[ChosenBow] EnsureChosenBowInInventory filtered inventory entries={}", inventory.size());

        bool anyFound = false;
        RE::ExtraDataList* foundAnyExtra = nullptr;
        RE::ExtraDataList const* foundExact = nullptr;

        for (auto const& [obj, data] : inventory) {
            BOW_DEBUG_LOG("[ChosenBow] EnsureChosenBowInInventory loop obj={} count={}", static_cast<const void*>(obj),
                          data.first);

            if (obj != chosenBase) {
                continue;
            }

            if (data.first > 0) {
                anyFound = true;
            }

            auto const* entry = data.second.get();
            BOW_DEBUG_LOG("[ChosenBow] EnsureChosenBowInInventory entry={} extraLists={}",
                          static_cast<const void*>(entry),
                          entry ? static_cast<const void*>(entry->extraLists) : nullptr);

            if (!entry || !entry->extraLists || entry->extraLists->empty()) {
                BOW_DEBUG_LOG("[ChosenBow] EnsureChosenBowInInventory entry has no usable extraLists");
                continue;
            }

            for (auto* extra : *entry->extraLists) {
                BOW_DEBUG_LOG("[ChosenBow] EnsureChosenBowInInventory checking extra={}", static_cast<void*>(extra));

                if (!extra) {
                    continue;
                }

                if (!foundAnyExtra) {
                    foundAnyExtra = extra;
                    BOW_DEBUG_LOG("[ChosenBow] EnsureChosenBowInInventory foundAnyExtra set to {}",
                                  static_cast<void*>(foundAnyExtra));
                }

                const char* disp = extra->GetDisplayName(obj);
                if (!disp || !*disp) {
                    BOW_DEBUG_LOG("[ChosenBow] EnsureChosenBowInInventory display name missing");
                    continue;
                }

                BOW_DEBUG_LOG("[ChosenBow] EnsureChosenBowInInventory display='{}'", disp);

                if (st.chosenBow.extra && extra == st.chosenBow.extra) {
                    BOW_DEBUG_LOG("[ChosenBow] EnsureChosenBowInInventory found exact extra match");
                    foundExact = extra;
                    break;
                }
            }

            if (foundExact) {
                break;
            }
        }

        BOW_DEBUG_LOG("[ChosenBow] EnsureChosenBowInInventory summary anyFound={} foundAnyExtra={} foundExact={}",
                      anyFound, static_cast<void*>(foundAnyExtra), static_cast<const void*>(foundExact));

        if (foundExact) {
            // Also repairs a mark left by an older version of the mod (see EnsureExtraUniqueID).
            if (const auto uniqueID = ResolveUniqueID(st.chosenBow.base, st.chosenBow.extra);
                uniqueID != 0 && uniqueID != cfg.chosenBowUniqueID.load(std::memory_order_relaxed)) {
                cfg.chosenBowUniqueID.store(uniqueID, std::memory_order_relaxed);
                cfg.Save();
            }
            BOW_DEBUG_LOG("[ChosenBow] EnsureChosenBowInInventory returning true via foundExact");
            return true;
        }

        if (foundAnyExtra) {
            st.chosenBow.extra = foundAnyExtra;

            const std::uint16_t uniqueID = ResolveUniqueID(st.chosenBow.base, foundAnyExtra);

            const auto formID = st.chosenBow.base->As<RE::TESObjectWEAP>()
                                    ? st.chosenBow.base->As<RE::TESObjectWEAP>()->GetFormID()
                                    : 0u;

            BOW_DEBUG_LOG("[ChosenBow] EnsureChosenBowInInventory using foundAnyExtra={} saving formID={:08X}",
                          static_cast<void*>(foundAnyExtra), formID);

            cfg.chosenBowFormID.store(formID, std::memory_order_relaxed);
            cfg.chosenBowUniqueID.store(uniqueID, std::memory_order_relaxed);
            cfg.Save();
            // Spec 007 (research R1): another copy of the same bow; the active set follows it.
            BowSets::OnMirrorCopyChanged(formID, uniqueID);
            return true;
        }

        if (anyFound) {
            BOW_DEBUG_LOG(
                "[ChosenBow] EnsureChosenBowInInventory base found but no extra, attempting "
                "EnsureInstanceExtraForBase");

            st.chosenBow.extra = EnsureInstanceExtraForBase(st.chosenBow.base);

            BOW_DEBUG_LOG("[ChosenBow] EnsureChosenBowInInventory EnsureInstanceExtraForBase returned extra={}",
                          static_cast<void*>(st.chosenBow.extra));

            const std::uint16_t uniqueID = ResolveUniqueID(st.chosenBow.base, st.chosenBow.extra);

            if (auto const* bow = st.chosenBow.base->As<RE::TESObjectWEAP>()) {
                BOW_DEBUG_LOG("[ChosenBow] EnsureChosenBowInInventory saving bow formID={:08X}, uniqueID={}",
                              bow->GetFormID(), uniqueID);
                cfg.chosenBowFormID.store(bow->GetFormID(), std::memory_order_relaxed);
                cfg.chosenBowUniqueID.store(uniqueID, std::memory_order_relaxed);
                cfg.Save();
                BowSets::OnMirrorCopyChanged(bow->GetFormID(), uniqueID);
            }

            // A bow that only exists in the actor's base container has no InventoryChanges entry yet, so no
            // ExtraDataList can be attached. It is still in the inventory: equip it with a null extra and the
            // engine creates the entry, which the next call picks up.
            BOW_DEBUG_LOG("[ChosenBow] EnsureChosenBowInInventory returning true after anyFound path extra={}",
                          static_cast<void*>(st.chosenBow.extra));

            return true;
        }

        BOW_DEBUG_LOG("[ChosenBow] EnsureChosenBowInInventory chosen bow not found, clearing");
        ClearChosenBow();
        return false;
    }

    bool ChooseBow(RE::TESObjectWEAP* bow, RE::ExtraDataList* extra) {
        BOW_DEBUG_LOG("[ChosenBow] ChooseBow begin bow={} extra={}", static_cast<void*>(bow),
                      static_cast<void*>(extra));

        auto& st = Get();
        auto& cfg = IntegratedBow::GetBowConfig();

        const auto newBase = bow ? bow->As<RE::TESBoundObject>() : nullptr;
        if (!newBase) return false;

        BOW_DEBUG_LOG("[ChosenBow] ChooseBow current base={} extra={} newBase={}",
                      static_cast<void*>(st.chosenBow.base), static_cast<void*>(st.chosenBow.extra),
                      static_cast<const void*>(newBase));

        // Spec 006: no toggle. The same copy (or the same base with no copy given) changes nothing.
        if (st.chosenBow.base == newBase && (st.chosenBow.extra == extra || !extra)) {
            BOW_DEBUG_LOG("[ChosenBow] ChooseBow: same bow, no change");
            return false;
        }

        if (st.chosenBow.base) {
            BOW_DEBUG_LOG("[ChosenBow] ChooseBow removing existing tags from old base={}",
                          static_cast<void*>(st.chosenBow.base));
            RemoveTagFromAnyTaggedInstance(st.chosenBow.base);
        }

        st.chosenBow.base = newBase;
        st.chosenBow.extra = extra;

        BOW_DEBUG_LOG("[ChosenBow] ChooseBow assigned base={} extra={}", static_cast<void*>(st.chosenBow.base),
                      static_cast<void*>(st.chosenBow.extra));

        if (st.chosenBow.base && !st.chosenBow.extra) {
            BOW_DEBUG_LOG("[ChosenBow] ChooseBow no extra supplied, calling EnsureInstanceExtraForBase");
            st.chosenBow.extra = EnsureInstanceExtraForBase(st.chosenBow.base);
            BOW_DEBUG_LOG("[ChosenBow] ChooseBow EnsureInstanceExtraForBase returned extra={}",
                          static_cast<void*>(st.chosenBow.extra));
        }

        const std::uint16_t chosenUniqueID = ResolveUniqueID(st.chosenBow.base, st.chosenBow.extra);

        const auto formID = bow->GetFormID();
        BOW_DEBUG_LOG("[ChosenBow] ChooseBow saving chosenBowFormID={:08X}", formID);

        cfg.chosenBowFormID.store(formID, std::memory_order_relaxed);
        cfg.chosenBowUniqueID.store(chosenUniqueID, std::memory_order_relaxed);
        cfg.Save();

        BOW_DEBUG_LOG("[ChosenBow] ChooseBow end state base={} extra={}", static_cast<void*>(st.chosenBow.base),
                      static_cast<void*>(st.chosenBow.extra));
        return true;
    }

    RE::TESAmmo* GetPreferredArrow() {
        const auto id = IntegratedBow::GetBowConfig().preferredArrowFormID.load(std::memory_order_relaxed);
        BOW_DEBUG_LOG("[ChosenBow] GetPreferredArrow formID={:08X}", id);

        auto* ammo = id ? RE::TESForm::LookupByID<RE::TESAmmo>(id) : nullptr;

        BOW_DEBUG_LOG("[ChosenBow] GetPreferredArrow result={}", static_cast<void*>(ammo));
        return ammo;
    }

    bool SetPreferredArrow(RE::TESAmmo const* ammo) {
        auto& cfg = IntegratedBow::GetBowConfig();
        const auto formID = ammo ? ammo->GetFormID() : 0u;

        BOW_DEBUG_LOG("[ChosenBow] SetPreferredArrow ammo={} formID={:08X}", static_cast<const void*>(ammo), formID);

        if (cfg.preferredArrowFormID.load(std::memory_order_relaxed) == formID) {
            BOW_DEBUG_LOG("[ChosenBow] SetPreferredArrow: same ammo, no change");
            return false;
        }

        cfg.preferredArrowFormID.store(formID, std::memory_order_relaxed);
        cfg.Save();

        BOW_DEBUG_LOG("[ChosenBow] SetPreferredArrow saved");
        return true;
    }

    bool CanChangeChoice() { return !IsUsingBow() && !IsEquipingBow(); }

    void RefreshInventoryListIfOpen() {
        auto* tasks = SKSE::GetTaskInterface();
        if (!tasks) return;
        tasks->AddTask([] {
            auto* ui = RE::UI::GetSingleton();
            if (!ui || !ui->IsMenuOpen(RE::InventoryMenu::MENU_NAME)) return;
            const auto menu = ui->GetMenu<RE::InventoryMenu>();
            if (!menu) return;
            auto* list = menu->GetRuntimeData().itemList;
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!list || !player) return;
            list->Update(player);
            BOW_DEBUG_LOG("[ChosenBow] RefreshInventoryListIfOpen: inventory list updated");
        });
    }
}