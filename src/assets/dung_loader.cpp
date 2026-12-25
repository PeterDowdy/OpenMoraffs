#include "openmoraffs/assets/dung_loader.hpp"

#include <fstream>
#include <stdexcept>

namespace openmoraffs {

bool DungeonMap::in_bounds(int level, int x, int y) const {
    return level >= 0 && level < kMaxLevels &&
           x >= 0 && x < kWidth &&
           y >= 0 && y < kLevelHeight;
}

DungeonCell DungeonMap::cell(int level, int x, int y) const {
    if (!in_bounds(level, x, y)) {
        return DungeonCell{0xFF};
    }
    const size_t idx = static_cast<size_t>(level * kLevelHeight + y) * kWidth + x;
    if (idx >= raw_bytes.size()) {
        return DungeonCell{0xFF};
    }
    return DungeonCell{raw_bytes[idx]};
}

WallType DungeonMap::effective_wall(int level, int x, int y, Direction d) const {
    const WallType local = cell(level, x, y).wall(d);
    if (local != WallType::Open) {
        return local;
    }
    const int nx = x + dir_dx(d);
    const int ny = y + dir_dy(d);
    if (!in_bounds(level, nx, ny)) {
        return WallType::Solid;
    }
    return cell(level, nx, ny).wall(dir_opposite(d));
}

std::pair<int, int> DungeonMap::find_start_cell(int level) const {
    // Prefer a carved cell near the center that has at least one open exit.
    int best_x = 8;
    int best_y = 8;
    int best_score = -10000;

    for (int y = 0; y < kLevelHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            const auto c = cell(level, x, y);
            if (!c.is_carved()) continue;
            int exits = 0;
            for (int d = 0; d < 4; ++d) {
                if (effective_wall(level, x, y, static_cast<Direction>(d)) == WallType::Open) {
                    ++exits;
                }
            }
            const int dist_center = std::abs(x - 8) + std::abs(y - 8);
            const int score = exits * 20 - dist_center;
            if (score > best_score) {
                best_score = score;
                best_x = x;
                best_y = y;
            }
        }
    }
    return {best_x, best_y};
}

DungeonMap decode_dungeon_map(const std::vector<uint8_t>& data) {
    DungeonMap map;
    map.raw_bytes = data;
    map.active_levels = 0;

    const int max_lvl = std::min(DungeonMap::kMaxLevels,
                                 static_cast<int>(data.size() / (DungeonMap::kWidth * DungeonMap::kLevelHeight)));
    for (int lvl = 0; lvl < max_lvl; ++lvl) {
        bool any = false;
        const size_t base = static_cast<size_t>(lvl) * DungeonMap::kLevelHeight * DungeonMap::kWidth;
        for (size_t i = 0; i < DungeonMap::kLevelHeight * DungeonMap::kWidth; ++i) {
            if (data[base + i] != 0) {
                any = true;
                break;
            }
        }
        if (any) {
            map.active_levels = lvl + 1;
        }
    }
    return map;
}

DungeonMap load_dungeon_map(const std::filesystem::path& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        throw std::runtime_error("Failed to open dungeon file: " + path.string());
    }
    std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return decode_dungeon_map(data);
}

} // namespace openmoraffs
