#pragma once
#include <Geode/Geode.hpp>

namespace cleaner {
    // Writes the game to disk. Returns false if the game reports a failure.
    bool saveGame();
    // Saves, then copies the save files into the mod's backup folder.
    geode::Result<std::string> createBackup();
}
