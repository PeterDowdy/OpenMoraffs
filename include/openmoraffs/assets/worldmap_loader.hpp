#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

namespace openmoraffs {

enum class OverworldTile : uint8_t {
    Ocean = 0,
    Coast = 1,   // 'O'
    Interior = 2 // 'P'
};

struct WorldMap {
    static constexpr int kWidth = 64;
    static constexpr int kHeight = 64;

    std::vector<uint8_t> raw_bytes; // 4096 bytes

    OverworldTile tile(int x, int y) const;
    char raw_char(int x, int y) const;
};

WorldMap load_world_map(const std::filesystem::path& path);
WorldMap decode_world_map(const std::vector<uint8_t>& data);

} // namespace openmoraffs
