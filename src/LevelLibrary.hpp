#pragma once
#include <Geode/Geode.hpp>
#include <set>
#include <string>
#include <vector>

namespace cleaner {
    enum class Source { Saved, Daily, Gauntlet, Editor };

    // One stored object. A level may have several (saved, daily, gauntlet, editor copies).
    struct Instance {
        geode::Ref<GJGameLevel> level;
        Source source;
    };

    // All instances of the same level, identified by level ID.
    struct LevelGroup {
        std::string key;
        int levelID = 0;
        std::string name;
        std::string creator;
        bool favorite = false;
        std::vector<Instance> remove;  // will be deleted
        int keptCopies = 0;            // editor copies protected from deletion
        bool manualOnly = false;       // created level: never bulk selected
    };

    struct ScanInfo {
        int downloaded = 0;
        int created = 0;
    };
    // How many stored objects the last search read.
    ScanInfo lastScan();

    // Case-insensitive name search. An empty query returns nothing, on purpose.
    std::vector<LevelGroup> search(std::string const& query);

    struct DeleteResult {
        int removed = 0;
        int missing = 0;
        int failed = 0;
    };

    // Deletes only objects that are both in `groups` and in `confirmed`.
    DeleteResult remove(std::vector<LevelGroup> const& groups, std::set<GJGameLevel*> const& confirmed);

    bool canUndo();
    // Puts the last deleted batch back. Only lasts while the game is open.
    int undoLast();
}
