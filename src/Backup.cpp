#include "Backup.hpp"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <vector>

using namespace geode::prelude;
namespace fs = std::filesystem;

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

    std::error_code error;
    fs::create_directories(target, error);
    if (error) return Err("Could not create the backup folder");

    for (auto name : { "CCGameManager.dat", "CCLocalLevels.dat" }) {
        auto from = dirs::getSaveDir() / name;
        auto to = target / name;
        fs::copy_file(from, to, error);
        if (error) return Err(fmt::format("Could not copy {}", name));
        auto copied = fs::file_size(to, error);
        if (error || copied == 0) return Err(fmt::format("Backup of {} is empty", name));
    }

    // Keep only the newest backups (names sort by timestamp).
    std::vector<fs::path> old;
    for (auto const& entry : fs::directory_iterator(root, error)) {
        if (entry.is_directory() &&
            utils::string::pathToString(entry.path().filename()).starts_with("backup-")) {
            old.push_back(entry.path());
        }
    }
    std::sort(old.begin(), old.end());
    auto keep = static_cast<size_t>(Mod::get()->getSettingValue<int64_t>("max-backups"));
    for (size_t i = 0; i + keep < old.size(); ++i) {
        fs::remove_all(old[i], error);
    }

    return Ok(utils::string::pathToString(target));
}
}
