#pragma once

#include "openmoraffs/core/types.hpp"

#include <cstdint>
#include <filesystem>
#include <vector>

namespace openmoraffs {

enum class WallType : uint8_t {
    Open = 0,
    Door = 1,
    Secret = 2,
    Solid = 3,
};

struct DungeonCell {
    uint8_t raw = 0;

    WallType wall(Direction d) const {
        switch (d) {
            case Direction::North: return static_cast<WallType>((raw >> 6) & 3);
            case Direction::East:  return static_cast<WallType>((raw >> 4) & 3);
            case Direction::South: return static_cast<WallType>((raw >> 2) & 3);
            case Direction::West:  return static_cast<WallType>((raw >> 0) & 3);
        }
        return WallType::Open;
    }

    bool is_carved() const { return raw != 0; }
};

struct DungeonMap {
    static constexpr int kWidth = 16;
    static constexpr int kLevelHeight = 16;
    static constexpr int kTotalRows = 800;
    static constexpr int kMaxLevels = kTotalRows / kLevelHeight; // 50

    std::vector<uint8_t> raw_bytes; // 12800 bytes
    int active_levels = 0;

    DungeonCell cell(int level, int x, int y) const;
    // Check wall between (x, y) and neighbor in direction d (checks both sides).
    WallType effective_wall(int level, int x, int y, Direction d) const;
    bool in_bounds(int level, int x, int y) const;

    // Find a good carved starting cell on a given level.
    std::pair<int, int> find_start_cell(int level) const;
};

DungeonMap load_dungeon_map(const std::filesystem::path& path);
DungeonMap decode_dungeon_map(const std::vector<uint8_t>& data);

} // namespace openmoraffs
