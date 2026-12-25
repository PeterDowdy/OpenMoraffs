#include "openmoraffs/core/game_detect.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <unordered_set>

namespace openmoraffs {

namespace {

std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

} // namespace

std::filesystem::path GameInstall::find_file_ci(const std::string& filename) const {
    if (root_dir.empty() || !std::filesystem::exists(root_dir)) {
        return {};
    }
    const auto direct = root_dir / filename;
    if (std::filesystem::exists(direct)) {
        return direct;
    }
    const std::string needle = to_lower(filename);
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(root_dir, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        if (to_lower(entry.path().filename().string()) == needle) {
            return entry.path();
        }
    }
    return {};
}

GameInstall detect_game_install(const std::filesystem::path& dir) {
    GameInstall info;
    info.root_dir = dir;

    if (!std::filesystem::exists(dir) || !std::filesystem::is_directory(dir)) {
        return info;
    }

    if (!info.find_file_ci("UNFDUNG.BIN").empty() || !info.find_file_ci("UNF.EXE").empty()) {
        info.id = GameId::DungeonsOfTheUnforgiven;
        info.display_name = "Moraff's Dungeons of the Unforgiven (1993)";
    } else if (!info.find_file_ci("DUNG.BIN").empty() &&
               (!info.find_file_ci("SWORLD.PIC").empty() || !info.find_file_ci("ENDGAME.EXE").empty())) {
        info.id = GameId::MoraffsWorldBeginners;
        info.display_name = "Moraff's World Beginner's Version (1993)";
    } else if (!info.find_file_ci("WORLD.PIC").empty() || !info.find_file_ci("WORLDMAP.BIN").empty()) {
        info.id = GameId::MoraffsWorld;
        info.display_name = "Moraff's World (1991)";
    } else if (!info.find_file_ci("DUNSMALL.EXE").empty() || !info.find_file_ci("BRUN30.EXE").empty()) {
        info.id = GameId::MoraffsRevenge;
        info.display_name = "Moraff's Revenge (1988)";
    }

    return info;
}

std::vector<GameInstall> discover_game_installs(
    const std::vector<std::filesystem::path>& extra_roots) {
    std::vector<GameInstall> results;
    std::unordered_set<std::string> seen_paths;

    auto try_dir = [&](const std::filesystem::path& candidate) {
        std::error_code ec;
        if (candidate.empty() || !std::filesystem::exists(candidate, ec) ||
            !std::filesystem::is_directory(candidate, ec)) {
            return;
        }
        const auto canon = std::filesystem::weakly_canonical(candidate, ec);
        const std::string key = ec ? candidate.lexically_normal().string() : canon.string();
        if (!seen_paths.insert(key).second) {
            return;
        }
        GameInstall inst = detect_game_install(ec ? candidate : canon);
        if (inst.id != GameId::Unknown) {
            results.push_back(std::move(inst));
        }
    };

    auto scan_root_and_subdirs = [&](const std::filesystem::path& root) {
        std::error_code ec;
        if (root.empty() || !std::filesystem::exists(root, ec) ||
            !std::filesystem::is_directory(root, ec)) {
            return;
        }
        try_dir(root);
        for (const auto& entry : std::filesystem::directory_iterator(root, ec)) {
            if (entry.is_directory(ec)) {
                try_dir(entry.path());
            }
        }
    };

    if (const char* env_dir = std::getenv("OPENMORAFFS_GAME_DIR");
        env_dir != nullptr && env_dir[0] != '\0') {
        scan_root_and_subdirs(std::filesystem::path(env_dir));
    }

    for (const auto& root : extra_roots) {
        scan_root_and_subdirs(root);
    }

    scan_root_and_subdirs(std::filesystem::path("."));
    scan_root_and_subdirs(std::filesystem::path("./data"));
    scan_root_and_subdirs(std::filesystem::path("./games"));

    return results;
}

} // namespace openmoraffs
