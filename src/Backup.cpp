#include "Backup.hpp"
#include <asp/fs/fs.hpp>
#include <algorithm>
#include <chrono>
#include <vector>

using namespace geode::prelude;
namespace fs = asp::fs;

namespace cleaner {
bool saveGame() {
    bool game = GameManager::sharedState()->save(false);
    bool local = LocalLevelManager::sharedState()->save(false);
    return game && local;
}

Result<std::string> createBackup() {
    if (!saveGame()) return Err("The game could not save its data");

    auto stamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
    auto root = Mod::get()->getSaveDir() / "backups";
    auto target = root / fmt::format("backup-{}", stamp);

    if (!fs::createDirAll(target)) return Err("Could not create the backup folder");

    for (auto name : { "CCGameManager.dat", "CCLocalLevels.dat" }) {
        auto from = dirs::getSaveDir() / name;
        auto to = target / name;
        // A player who never created a level may not have this file yet.
        if (std::string_view(name) == "CCLocalLevels.dat" && !fs::exists(from)) continue;
        if (!fs::copy(from, to)) return Err(fmt::format("Could not copy {}", name));
        auto size = fs::fileSize(to);
        if (!size || size.unwrap() == 0) return Err(fmt::format("Backup of {} is empty", name));
    }

    // Keep only the newest backups (names sort by timestamp).
    std::vector<std::string> old;
    if (auto entries = utils::file::readDirectory(root)) {
        for (auto const& entry : entries.unwrap()) {
            auto path = entry.string();
            if (path.find("backup-") != std::string::npos) old.push_back(std::move(path));
        }
    }
    std::sort(old.begin(), old.end());
    auto keep = static_cast<size_t>(Mod::get()->getSettingValue<int64_t>("max-backups"));
    for (size_t i = 0; i + keep < old.size(); ++i) {
        // A failure here only leaves an extra backup behind.
        (void)fs::removeDirAll(fs::Path(std::string(old[i])), false);
    }

    return Ok(target.string());
}
}
