#include "LevelLibrary.hpp"
#include <algorithm>
#include <cctype>
#include <map>

using namespace geode::prelude;

namespace cleaner {
namespace {
    struct Removed {
        Ref<GJGameLevel> level;
        Source source;
        bool stringKey = true;
        std::string key;
        intptr_t intKey = 0;
        unsigned int index = 0;
    };

    // Never destroyed: avoids releasing cocos objects during game shutdown.
    std::vector<Removed>& lastBatch() {
        static auto* batch = new std::vector<Removed>();
        return *batch;
    }

    CCDictionary* dictFor(Source source) {
        auto glm = GameLevelManager::sharedState();
        switch (source) {
            case Source::Saved: return glm->m_onlineLevels;
            case Source::Daily: return glm->m_dailyLevels;
            case Source::Gauntlet: return glm->m_gauntletLevels;
            default: return nullptr;
        }
    }

    template <class F>
    void forEachInDict(CCDictionary* dict, F&& fn) {
        if (!dict) return;
        // HASH_ITER keeps both string and integer keys available.
        CCDictElement* element = nullptr;
        CCDictElement* temp = nullptr;
        HASH_ITER(hh, dict->m_pElements, element, temp) {
            if (auto level = typeinfo_cast<GJGameLevel*>(element->getObject())) {
                fn(level, element);
            }
        }
    }

    // Lowercase, ignoring spaces and ASCII punctuation: "bloodbath" finds "Blood Bath".
    std::string normalize(std::string const& text) {
        std::string out;
        for (unsigned char c : text) {
            if (c >= 0x80) out += static_cast<char>(c);
            else if (std::isalnum(c)) out += static_cast<char>(std::tolower(c));
        }
        return out;
    }

    ScanInfo scan;

    // Looks the object up again, so we never act on something already gone.
    bool locate(GJGameLevel* target, Source source, Removed& out) {
        out.level = target;
        out.source = source;
        if (source == Source::Editor) {
            auto list = LocalLevelManager::sharedState()->m_localLevels;
            if (!list) return false;
            for (unsigned int i = 0; i < list->count(); ++i) {
                if (list->objectAtIndex(i) == target) {
                    out.index = i;
                    return true;
                }
            }
            return false;
        }
        bool found = false;
        forEachInDict(dictFor(source), [&](GJGameLevel* level, CCDictElement* element) {
            if (level != target) return;
            found = true;
            char const* key = element->getStrKey();
            out.stringKey = key && key[0] != '\0';
            if (out.stringKey) out.key = key;
            else out.intKey = element->getIntKey();
        });
        return found;
    }
}

ScanInfo lastScan() {
    return scan;
}

std::vector<LevelGroup> search(std::string const& query) {
    scan = {};
    auto needle = normalize(query);
    if (needle.empty()) return {};

    bool includeEdited = Mod::get()->getSettingValue<bool>("include-edited-copies");

    std::map<std::string, LevelGroup> groups;
    std::map<std::string, std::vector<std::string>> originalData;

    auto keyFor = [](GJGameLevel* level) {
        int id = level->m_levelID.value();
        if (id > 0) return fmt::format("id:{}", id);
        return fmt::format("obj:{}", reinterpret_cast<uintptr_t>(level));
    };

    // 1. Downloaded levels
    for (auto source : { Source::Saved, Source::Daily, Source::Gauntlet }) {
        forEachInDict(dictFor(source), [&](GJGameLevel* level, CCDictElement*) {
            scan.downloaded++;
            auto key = keyFor(level);
            auto& group = groups[key];
            group.key = key;
            group.levelID = level->m_levelID.value();
            if (group.name.empty()) group.name = std::string(level->m_levelName);
            if (group.creator.empty()) group.creator = std::string(level->m_creatorName);
            group.favorite = group.favorite || level->m_levelFavorited;
            group.remove.push_back({ level, source });
            std::string data = level->m_levelString;
            if (!data.empty()) originalData[key].push_back(std::move(data));
        });
    }

    // 2. Editor copies, linked by original level ID (never by name alone)
    if (auto local = LocalLevelManager::sharedState()->m_localLevels) {
        for (unsigned int i = 0; i < local->count(); ++i) {
            auto level = typeinfo_cast<GJGameLevel*>(local->objectAtIndex(i));
            if (!level) continue;
            scan.created++;
            int original = level->m_originalLevel.value();
            auto key = fmt::format("id:{}", original);
            auto found = original > 0 ? groups.find(key) : groups.end();

            if (found == groups.end() || found->second.manualOnly) {
                // Not linked to a downloaded level: listed by itself, manual selection only.
                LevelGroup own;
                own.key = fmt::format("local:{}", reinterpret_cast<uintptr_t>(level));
                own.levelID = level->m_levelID.value();
                own.name = std::string(level->m_levelName);
                own.creator = "MY LEVELS";
                own.favorite = level->m_levelFavorited;
                own.manualOnly = true;
                own.remove.push_back({ level, Source::Editor });
                groups.emplace(own.key, own);
                continue;
            }

            std::string data = level->m_levelString;
            auto& originals = originalData[key];
            bool identical = !data.empty() &&
                std::find(originals.begin(), originals.end(), data) != originals.end();
            bool uploaded = level->m_isUploaded || level->m_levelID.value() > 0;

            found->second.favorite = found->second.favorite || level->m_levelFavorited;
            if (includeEdited || (identical && !uploaded)) {
                found->second.remove.push_back({ level, Source::Editor });
            } else {
                found->second.keptCopies++;
            }
        }
    }

    std::vector<LevelGroup> result;
    for (auto& [key, group] : groups) {
        if (normalize(group.name).find(needle) != std::string::npos) {
            result.push_back(std::move(group));
        }
    }
    std::sort(result.begin(), result.end(), [](auto const& a, auto const& b) {
        auto x = utils::string::toLower(a.name), y = utils::string::toLower(b.name);
        return x != y ? x < y : a.levelID < b.levelID;
    });
    return result;
}

DeleteResult remove(std::vector<LevelGroup> const& groups, std::set<GJGameLevel*> const& confirmed) {
    DeleteResult result;
    std::vector<Removed> batch;

    // Record everything before touching anything.
    for (auto const& group : groups) {
        for (auto const& item : group.remove) {
            if (!confirmed.contains(item.level.data())) continue;
            Removed record;
            if (locate(item.level.data(), item.source, record)) batch.push_back(record);
        }
    }
    result.missing = std::max(0, static_cast<int>(confirmed.size()) - static_cast<int>(batch.size()));

    auto glm = GameLevelManager::sharedState();
    for (auto const& record : batch) {
        Removed now;
        if (locate(record.level.data(), record.source, now)) {
            glm->deleteLevel(record.level.data());
        }
        // Fallback if the game's own routine left this exact object in place.
        if (locate(record.level.data(), record.source, now)) {
            if (now.source == Source::Editor) {
                LocalLevelManager::sharedState()->m_localLevels->removeObjectAtIndex(now.index, true);
            } else if (now.stringKey) {
                dictFor(now.source)->removeObjectForKey(now.key);
            } else {
                dictFor(now.source)->removeObjectForKey(now.intKey);
            }
        }
        if (locate(record.level.data(), record.source, now)) result.failed++;
        else result.removed++;
    }

    // An empty run must not discard the previous undo.
    if (!batch.empty()) lastBatch() = std::move(batch);
    return result;
}

bool canUndo() {
    return !lastBatch().empty();
}

int undoLast() {
    auto batch = lastBatch();
    std::sort(batch.begin(), batch.end(), [](auto const& a, auto const& b) {
        return a.index < b.index;
    });
    int restored = 0;
    for (auto const& record : batch) {
        if (record.source == Source::Editor) {
            auto list = LocalLevelManager::sharedState()->m_localLevels;
            if (list->containsObject(record.level.data())) continue;
            list->insertObject(record.level.data(), std::min(record.index, list->count()));
        } else {
            auto dict = dictFor(record.source);
            // Do not overwrite a level downloaded again since the deletion.
            if (record.stringKey) {
                if (dict->objectForKey(record.key)) continue;
                dict->setObject(record.level.data(), record.key);
            } else {
                if (dict->objectForKey(record.intKey)) continue;
                dict->setObject(record.level.data(), record.intKey);
            }
        }
        restored++;
    }
    lastBatch().clear();
    return restored;
}
}
