#include "openmoraffs/assets/worldmap_loader.hpp"

#include <fstream>
#include <stdexcept>

namespace openmoraffs {

char WorldMap::raw_char(int x, int y) const {
    if (x < 0 || x >= kWidth || y < 0 || y >= kHeight) {
        return ' ';
    }
    const size_t idx = static_cast<size_t>(y) * kWidth + x;
    if (idx >= raw_bytes.size()) {
        return ' ';
    }
    return static_cast<char>(raw_bytes[idx]);
}

OverworldTile WorldMap::tile(int x, int y) const {
    switch (raw_char(x, y)) {
        case 'O': return OverworldTile::Coast;
        case 'P': return OverworldTile::Interior;
        default:  return OverworldTile::Ocean;
    }
}

WorldMap decode_world_map(const std::vector<uint8_t>& data) {
    WorldMap wm;
    wm.raw_bytes = data;
    return wm;
}

WorldMap load_world_map(const std::filesystem::path& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        throw std::runtime_error("Failed to open WORLDMAP.BIN: " + path.string());
    }
    std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return decode_world_map(data);
}

} // namespace openmoraffs
