#include "openmoraffs/assets/revenge_loader.hpp"

#include "openmoraffs/core/types.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <string>

namespace openmoraffs {

namespace {

constexpr uint8_t kBsaveMagic = 0xFD;
constexpr uint8_t kDosEof = 0x1A;
constexpr size_t kBsaveHeaderSize = 7;

// CGA 2-bit color indices mapped to OpenMoraffs default_palette() indices:
// 0 = black (0), 1 = bright cyan (11), 2 = bright magenta (13), 3 = white (15).
constexpr std::array<uint8_t, 4> kCgaPaletteMap = {0, 11, 13, 15};

uint16_t read_u16_le(const std::vector<uint8_t>& data, size_t off) {
    return static_cast<uint16_t>(data[off] | (static_cast<uint16_t>(data[off + 1]) << 8));
}

int16_t read_i16_le(const std::vector<uint8_t>& data, size_t off) {
    return static_cast<int16_t>(read_u16_le(data, off));
}

std::filesystem::path resolve_file_ci(const std::filesystem::path& dir, const std::string& name) {
    const auto direct = dir / name;
    if (std::filesystem::exists(direct)) {
        return direct;
    }

    std::string lower = name;
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const auto lower_path = dir / lower;
    if (std::filesystem::exists(lower_path)) {
        return lower_path;
    }

    return {};
}

std::vector<uint8_t> read_binary_file(const std::filesystem::path& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        throw std::runtime_error("Failed to open file: " + path.string());
    }
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)),
                                std::istreambuf_iterator<char>());
}

std::vector<uint8_t> load_bsave_if_present(const std::filesystem::path& dir, const std::string& name) {
    const auto p = resolve_file_ci(dir, name);
    if (p.empty()) {
        return {};
    }
    return decode_bsave(read_binary_file(p));
}

std::string strip_line_endings(std::string s) {
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n' ||
                          static_cast<unsigned char>(s.back()) == kDosEof)) {
        s.pop_back();
    }
    return s;
}

} // namespace

std::vector<uint8_t> decode_bsave(const std::vector<uint8_t>& raw) {
    if (raw.size() < kBsaveHeaderSize) {
        throw std::runtime_error("BSAVE buffer too small for 7-byte header");
    }
    if (raw[0] != kBsaveMagic) {
        throw std::runtime_error("Invalid BSAVE magic byte (expected 0xFD)");
    }

    const uint16_t payload_len = read_u16_le(raw, 5);
    const size_t available = raw.size() - kBsaveHeaderSize;
    size_t len = std::min<size_t>(payload_len, available);

    // If the file did not include payload_len bytes beyond the header and ends with
    // a DOS EOF marker (0x1A), strip that trailing marker.
    if (payload_len > available && len > 0 && raw[kBsaveHeaderSize + len - 1] == kDosEof) {
        --len;
    }

    return std::vector<uint8_t>(raw.begin() + static_cast<std::ptrdiff_t>(kBsaveHeaderSize),
                                raw.begin() + static_cast<std::ptrdiff_t>(kBsaveHeaderSize + len));
}

double decode_mbf32(const uint8_t b[4]) {
    if (b[3] == 0) {
        return 0.0;
    }
    const int exponent = static_cast<int>(b[3]) - 128;
    const bool negative = (b[2] & 0x80) != 0;
    const uint32_t mantissa =
        (static_cast<uint32_t>((b[2] & 0x7F) | 0x80) << 16) |
        (static_cast<uint32_t>(b[1]) << 8) |
        static_cast<uint32_t>(b[0]);
    const double val = std::ldexp(static_cast<double>(mantissa), exponent - 24);
    return negative ? -val : val;
}

PicImage decode_cga_sprite(const std::vector<uint8_t>& payload, size_t offset) {
    PicImage img;
    img.width = 0;
    img.height = 0;
    img.min_x = 0;
    img.min_y = 0;
    img.max_x = -1;
    img.max_y = -1;

    if (offset + 4 > payload.size()) {
        return img;
    }

    const uint16_t width_bits = read_u16_le(payload, offset);
    const uint16_t height = read_u16_le(payload, offset + 2);
    if (width_bits == 0 || height == 0) {
        return img;
    }

    const int width_px = static_cast<int>(width_bits / 2);
    const size_t row_bytes = (static_cast<size_t>(width_bits) + 7) / 8;
    const size_t data_offset = offset + 4;
    if (width_px <= 0 || data_offset + row_bytes * height > payload.size()) {
        return img;
    }

    img.width = width_px;
    img.height = static_cast<int>(height);
    img.pixels.assign(static_cast<size_t>(img.width) * img.height, 0);
    img.min_x = img.width;
    img.min_y = img.height;
    img.max_x = -1;
    img.max_y = -1;

    for (int y = 0; y < img.height; ++y) {
        const size_t row_base = data_offset + static_cast<size_t>(y) * row_bytes;
        for (int x = 0; x < img.width; ++x) {
            const uint8_t byte = payload[row_base + static_cast<size_t>(x >> 2)];
            const int shift = 6 - 2 * (x & 3);
            const uint8_t cga_px = static_cast<uint8_t>((byte >> shift) & 0x03);
            const uint8_t color = kCgaPaletteMap[cga_px];
            img.pixels[static_cast<size_t>(y) * img.width + x] = color;
            if (color != 0) {
                img.min_x = std::min(img.min_x, x);
                img.max_x = std::max(img.max_x, x);
                img.min_y = std::min(img.min_y, y);
                img.max_y = std::max(img.max_y, y);
            }
        }
    }

    return img;
}

std::vector<RevengeNearSprite> decode_revenge_near_sprites(const std::vector<uint8_t>& payload) {
    std::vector<RevengeNearSprite> sprites(RevengeSpriteSet::kNearSlots);
    for (int slot = 0; slot < RevengeSpriteSet::kNearSlots; ++slot) {
        const size_t base = static_cast<size_t>(slot) * RevengeSpriteSet::kNearSlotBytes;
        if (base >= payload.size()) {
            break;
        }
        sprites[static_cast<size_t>(slot)].scale_large = decode_cga_sprite(payload, base);
        sprites[static_cast<size_t>(slot)].scale_small = decode_cga_sprite(payload, base + 250);
    }
    return sprites;
}

std::vector<RevengeFarSprite> decode_revenge_far_sprites(const std::vector<uint8_t>& payload) {
    std::vector<RevengeFarSprite> sprites(RevengeSpriteSet::kFarSlots);
    for (int slot = 0; slot < RevengeSpriteSet::kFarSlots; ++slot) {
        const size_t base = static_cast<size_t>(slot) * RevengeSpriteSet::kFarSlotBytes;
        if (base >= payload.size()) {
            break;
        }
        sprites[static_cast<size_t>(slot)].scale_large = decode_cga_sprite(payload, base);
        sprites[static_cast<size_t>(slot)].scale_medium = decode_cga_sprite(payload, base + 90);
        sprites[static_cast<size_t>(slot)].scale_small = decode_cga_sprite(payload, base + 180);
    }
    return sprites;
}

std::vector<int> decode_revenge_sprite_table(const std::vector<uint8_t>& payload) {
    const size_t count = payload.size() / 4;
    std::vector<int> table;
    table.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        const double v = decode_mbf32(payload.data() + i * 4);
        table.push_back(static_cast<int>(std::llround(v)));
    }
    return table;
}

std::vector<RevengeMapLevel> decode_revenge_map_levels(const std::vector<uint8_t>& payload,
                                                       bool bit_means_blocked) {
    const size_t total_floats = payload.size() / 4;
    const size_t num_levels = std::min<size_t>(
        RevengeMapLevel::kMaxLevels,
        total_floats / RevengeMapLevel::kHeight);

    std::vector<RevengeMapLevel> levels(num_levels);
    for (size_t lvl = 0; lvl < num_levels; ++lvl) {
        auto& map = levels[lvl];
        for (int row = 0; row < RevengeMapLevel::kHeight; ++row) {
            const size_t float_idx = lvl * RevengeMapLevel::kHeight + static_cast<size_t>(row);
            const double val = decode_mbf32(payload.data() + float_idx * 4);
            const uint32_t mask = (val > 0.0)
                                      ? static_cast<uint32_t>(std::llround(val))
                                      : 0u;
            map.row_masks[row] = mask;
            for (int col = 0; col < RevengeMapLevel::kWidth; ++col) {
                const bool bit_set = ((mask >> col) & 1u) != 0;
                map.walkable[row][col] = bit_means_blocked ? !bit_set : bit_set;
            }
        }
    }
    return levels;
}

RevengeSpawnTable decode_revenge_spawn_table(const std::vector<uint8_t>& pos_payload,
                                             const std::vector<uint8_t>& hp_payload) {
    RevengeSpawnTable table;
    const size_t pos_count = pos_payload.size() / 2;
    const size_t hp_count = hp_payload.size() / 2;

    for (int lvl = 0; lvl < RevengeSpawnTable::kLevels; ++lvl) {
        for (int i = 0; i < RevengeSpawnTable::kEntriesPerLevel; ++i) {
            const size_t idx = static_cast<size_t>(lvl) * RevengeSpawnTable::kEntriesPerLevel +
                               static_cast<size_t>(i);
            auto& entry = table.levels[static_cast<size_t>(lvl)][static_cast<size_t>(i)];
            if (idx < pos_count) {
                entry.position = read_i16_le(pos_payload, idx * 2);
            }
            if (idx < hp_count) {
                entry.strength = read_i16_le(hp_payload, idx * 2);
            }
        }
    }
    return table;
}

HelpDocument load_revenge_help_document(const std::filesystem::path& path) {
    HelpDocument doc;
    doc.filename = path.filename().string();

    std::ifstream f(path, std::ios::binary);
    if (!f) {
        return doc;
    }

    const auto& pal = default_palette();
    const RGBA normal_color = pal[15];    // White
    const RGBA highlight_color = pal[14]; // Yellow

    std::string line;
    while (std::getline(f, line)) {
        line = strip_line_endings(std::move(line));
        RGBA color = normal_color;
        if (!line.empty() && line[0] == '~') {
            color = highlight_color;
            line.erase(0, 1);
        }
        doc.lines.push_back(ColoredLine{color, std::move(line)});
    }
    return doc;
}

RevengeAssets load_revenge_assets(const std::filesystem::path& dir) {
    RevengeAssets assets;

    const auto p1 = load_bsave_if_present(dir, "1.NUM");
    const auto p2 = load_bsave_if_present(dir, "2.NUM");
    if (!p1.empty() || !p2.empty()) {
        assets.spawns = decode_revenge_spawn_table(p1, p2);
    }

    const auto p3 = load_bsave_if_present(dir, "3.NUM");
    if (!p3.empty()) {
        assets.sprites.near_primary_map = decode_revenge_sprite_table(p3);
    }
    const auto p3a = load_bsave_if_present(dir, "3A.NUM");
    if (!p3a.empty()) {
        assets.sprites.near_alternate_map = decode_revenge_sprite_table(p3a);
    }

    const auto p4 = load_bsave_if_present(dir, "4.NUM");
    if (!p4.empty()) {
        assets.sprites.near_primary = decode_revenge_near_sprites(p4);
    }
    const auto p4a = load_bsave_if_present(dir, "4A.NUM");
    if (!p4a.empty()) {
        assets.sprites.near_alternate = decode_revenge_near_sprites(p4a);
    }

    const auto p5 = load_bsave_if_present(dir, "5.NUM");
    if (!p5.empty()) {
        assets.sprites.far_primary_map = decode_revenge_sprite_table(p5);
    }
    const auto p5a = load_bsave_if_present(dir, "5A.NUM");
    if (!p5a.empty()) {
        assets.sprites.far_alternate_map = decode_revenge_sprite_table(p5a);
    }

    const auto p6 = load_bsave_if_present(dir, "6.NUM");
    if (!p6.empty()) {
        assets.sprites.far_primary = decode_revenge_far_sprites(p6);
    }
    const auto p6a = load_bsave_if_present(dir, "6A.NUM");
    if (!p6a.empty()) {
        assets.sprites.far_alternate = decode_revenge_far_sprites(p6a);
    }

    const auto p7 = load_bsave_if_present(dir, "7.NUM");
    if (!p7.empty()) {
        assets.levels = decode_revenge_map_levels(p7, /*bit_means_blocked=*/true);
    }

    const auto p1bin = load_bsave_if_present(dir, "1.BIN");
    if (!p1bin.empty()) {
        assets.explored = decode_revenge_map_levels(p1bin, /*bit_means_blocked=*/false);
    }

    for (int i = 1; i <= 8; ++i) {
        const auto hp = resolve_file_ci(dir, "H" + std::to_string(i) + ".OVL");
        if (!hp.empty()) {
            assets.help_docs.push_back(load_revenge_help_document(hp));
        }
    }

    return assets;
}

DungeonMap revenge_to_dungeon_map(const RevengeAssets& assets) {
    DungeonMap map;
    map.raw_bytes.assign(static_cast<size_t>(DungeonMap::kTotalRows) * DungeonMap::kWidth, 0);

    const int num_levels = std::min<int>(
        DungeonMap::kMaxLevels,
        static_cast<int>(assets.levels.size()));
    map.active_levels = num_levels;

    for (int lvl = 0; lvl < num_levels; ++lvl) {
        const auto& src = assets.levels[static_cast<size_t>(lvl)];
        for (int y = 0; y < DungeonMap::kLevelHeight; ++y) {
            for (int x = 0; x < DungeonMap::kWidth; ++x) {
                const size_t idx = static_cast<size_t>(lvl * DungeonMap::kLevelHeight + y) *
                                       DungeonMap::kWidth +
                                   static_cast<size_t>(x);
                if (!src.walkable[y][x]) {
                    map.raw_bytes[idx] = 0;
                    continue;
                }

                uint8_t cell_byte = 0;
                auto wall_for = [&](Direction d) -> uint8_t {
                    const int nx = x + dir_dx(d);
                    const int ny = y + dir_dy(d);
                    if (nx < 0 || nx >= DungeonMap::kWidth ||
                        ny < 0 || ny >= DungeonMap::kLevelHeight ||
                        !src.walkable[ny][nx]) {
                        return static_cast<uint8_t>(WallType::Solid);
                    }
                    return static_cast<uint8_t>(WallType::Open);
                };

                cell_byte |= static_cast<uint8_t>(wall_for(Direction::North) << 6);
                cell_byte |= static_cast<uint8_t>(wall_for(Direction::East) << 4);
                cell_byte |= static_cast<uint8_t>(wall_for(Direction::South) << 2);
                cell_byte |= static_cast<uint8_t>(wall_for(Direction::West) << 0);
                map.raw_bytes[idx] = cell_byte;
            }
        }
    }

    return map;
}

} // namespace openmoraffs
