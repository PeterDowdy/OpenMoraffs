#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace openmoraffs {

enum class GameId {
    Unknown,
    MoraffsWorld,
    DungeonsOfTheUnforgiven,
    MoraffsRevenge,
    MoraffsWorldBeginners,
};

struct GameInstall {
    GameId id = GameId::Unknown;
    std::filesystem::path root_dir;
    std::string display_name;

    std::filesystem::path find_file_ci(const std::string& filename) const;
};

GameInstall detect_game_install(const std::filesystem::path& dir);

std::vector<GameInstall> discover_game_installs(
    const std::vector<std::filesystem::path>& extra_roots = {});

} // namespace openmoraffs
