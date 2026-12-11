#include "Persistence/SaveBowDB.h"

#include <cctype>
#include <fstream>
#include <nlohmann/json.hpp>

#include "Config/ConfigPath.h"
#include "PCH.h"

namespace {
    // A non negative integer field, or 0 when missing or not a number.
    std::uint32_t ReadU32(const nlohmann::json& obj, const char* key) {
        const auto it = obj.find(key);
        if (it == obj.end()) return 0;
        if (it->is_number_unsigned()) return it->get<std::uint32_t>();
        if (it->is_number_integer()) return static_cast<std::uint32_t>(it->get<std::int64_t>());
        return 0;
    }
}

namespace IntegratedBow {

    SaveBowDB& SaveBowDB::Get() {
        static SaveBowDB inst;  // NOSONAR
        return inst;
    }

    std::filesystem::path SaveBowDB::JsonPath() { return GetThisDllDir() / "SaveBows.json"; }

    std::string SaveBowDB::NormalizeKey(std::string key) {
        for (char& c : key) {
            if (c == '/') c = '\\';
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        return key;
    }

    std::string SaveBowDB::NormalizeKeyCopy(std::string_view key) { return NormalizeKey(std::string{key}); }

    void SaveBowDB::LoadFromDisk() {
        std::scoped_lock lk(_mtx);
        _bySave.clear();
        _loadOK = true;

        std::ifstream f(JsonPath());
        if (!f.is_open()) {
            return;
        }

        nlohmann::json j;
        try {
            f >> j;
        } catch (const std::exception& e) {
            _loadOK = false;
            spdlog::error("[INTEGRATEDBOW][SaveBowDB] Failed to parse {}: {}", JsonPath().string(), e.what());
            return;
        } catch (...) {
            _loadOK = false;
            spdlog::error("[INTEGRATEDBOW][SaveBowDB] Failed to parse {}: unknown exception", JsonPath().string());
            return;
        }

        auto parseEntry = [&](std::string_view key, const nlohmann::json& val) {
            SaveBowPrefs prefs{};

            if (val.is_object()) {
                prefs.bow = ReadU32(val, "bow");
                prefs.bowUniqueID = static_cast<std::uint16_t>(ReadU32(val, "bowUniqueID"));
                prefs.arrow = ReadU32(val, "arrow");

                // Spec 007 (contract savebows-json.md, Leitura): missing sets are empty, sets beyond 8 are ignored,
                // missing or non numeric fields are 0; `active` out of 0..7 is 0.
                if (auto it = val.find("sets"); it != val.end() && it->is_array()) {
                    prefs.hasSets = true;
                    std::size_t i = 0;
                    for (const auto& entry : *it) {
                        if (i >= prefs.sets.size()) {
                            break;
                        }
                        if (entry.is_object()) {
                            prefs.sets[i].bow = ReadU32(entry, "bow");
                            prefs.sets[i].bowUniqueID = static_cast<std::uint16_t>(ReadU32(entry, "bowUniqueID"));
                            prefs.sets[i].arrow = ReadU32(entry, "arrow");
                        }
                        ++i;
                    }
                    const std::uint32_t active = ReadU32(val, "active");
                    prefs.active = active < prefs.sets.size() ? static_cast<std::uint8_t>(active) : 0;
                }
            } else if (val.is_number()) {
                prefs.bow = val.get<std::uint32_t>();
                prefs.arrow = 0;
            } else {
                return;
            }

            _bySave.try_emplace(NormalizeKey(std::string{key}), prefs);
        };

        if (auto itSaves = j.find("saves"); itSaves != j.end() && itSaves->is_object()) {
            for (auto it = itSaves->begin(); it != itSaves->end(); ++it) {
                parseEntry(it.key(), it.value());
            }
            return;
        }

        if (j.is_object()) {
            for (auto it = j.begin(); it != j.end(); ++it) {
                parseEntry(it.key(), it.value());
            }
        }
    }

    void SaveBowDB::SaveToDisk() {
        nlohmann::json j;
        {
            std::scoped_lock lk(_mtx);
            if (!_loadOK) {
                spdlog::warn(
                    "[INTEGRATEDBOW][SaveBowDB] Not saving SaveBows.json because last LoadFromDisk() failed. "
                    "Fix/restore the file to avoid data loss.");
                return;
            }
        }
        {
            std::scoped_lock lk(_mtx);

            nlohmann::json saves = nlohmann::json::object();
            for (auto const& [k, v] : _bySave) {
                // Spec 007: always the 8 sets, including those beyond N (FR-005); the top-level pair is the active set.
                nlohmann::json sets = nlohmann::json::array();
                for (const auto& set : v.sets) {
                    sets.push_back(nlohmann::json{
                        {"bow", set.bow},
                        {"bowUniqueID", set.bowUniqueID},
                        {"arrow", set.arrow},
                    });
                }
                saves[k] = nlohmann::json{
                    {"bow", v.bow},
                    {"bowUniqueID", v.bowUniqueID},
                    {"arrow", v.arrow},
                    {"sets", std::move(sets)},
                    {"active", v.active},
                };
            }

            j["version"] = 4;
            j["saves"] = std::move(saves);
        }

        std::ofstream f(JsonPath());
        if (!f.is_open()) {
            return;
        }
        f << j.dump(2);
    }

    void SaveBowDB::Upsert(std::string_view saveKey, const SaveBowPrefs& prefs) {
        const std::string norm = NormalizeKeyCopy(saveKey);
        std::scoped_lock lk(_mtx);
        _bySave[norm] = prefs;
    }

    bool SaveBowDB::TryGet(std::string_view saveKey, SaveBowPrefs& outPrefs) const {
        const std::string norm = NormalizeKeyCopy(saveKey);
        return TryGetNormalized(norm, outPrefs);
    }

    bool SaveBowDB::TryGetNormalized(std::string_view normalizedKey, SaveBowPrefs& outPrefs) const {
        std::scoped_lock lk(_mtx);

        auto it = _bySave.find(normalizedKey);
        if (it == _bySave.end()) {
            return false;
        }

        outPrefs = it->second;
        return true;
    }

    void SaveBowDB::Erase(std::string_view saveKey) {
        const std::string norm = NormalizeKeyCopy(saveKey);
        EraseNormalized(norm);
    }

    void SaveBowDB::EraseNormalized(std::string_view normalizedKey) {
        std::scoped_lock lk(_mtx);
        _bySave.erase(normalizedKey);
    }

    bool SaveBowDB::IsLoadOK() const {
        std::scoped_lock lk(_mtx);
        return _loadOK;
    }
}