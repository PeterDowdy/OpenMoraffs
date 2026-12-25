#pragma once

#include "openmoraffs/assets/dung_loader.hpp"
#include "openmoraffs/assets/pic_loader.hpp"
#include "openmoraffs/assets/text_loader.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace openmoraffs {

// Strip a 7-byte QuickBASIC BSAVE header (0xFD, uint16 LE seg, off, len)
// and trailing DOS EOF byte (0x1A), returning the raw payload bytes.
std::vector<uint8_t> decode_bsave(const std::vector<uint8_t>& raw);

// Decode a 4-byte Microsoft Binary Format (MBF32) single-precision float.
double decode_mbf32(const uint8_t b[4]);

// Decode a single QuickBASIC CGA 2bpp GET/PUT sprite (4-byte header:
// uint16 LE width_bits, uint16 LE height; followed by MSB-first 2bpp rows)
// into an indexed PicImage (CGA 0..3 -> palette indices 0, 11, 13, 15).
PicImage decode_cga_sprite(const std::vector<uint8_t>& payload, size_t offset);

struct RevengeNearSprite {
    PicImage scale_large; // 36x24 (+0)
    PicImage scale_small; // 27x19 (+250)
};

struct RevengeFarSprite {
    PicImage scale_large;  // 20x14 (+0)
    PicImage scale_medium; // 15x11 (+90)
    PicImage scale_small;  // 12x9  (+180)
};

struct RevengeSpriteSet {
    static constexpr int kNearSlots = 16; // slots 0..15 (1..15 populated)
    static constexpr int kFarSlots = 19;  // slots 0..18 (1..18 populated)
    static constexpr size_t kNearSlotBytes = 500;
    static constexpr size_t kFarSlotBytes = 270;

    std::vector<RevengeNearSprite> near_primary;   // 4.NUM
    std::vector<RevengeNearSprite> near_alternate; // 4A.NUM
    std::vector<RevengeFarSprite> far_primary;     // 6.NUM
    std::vector<RevengeFarSprite> far_alternate;   // 6A.NUM

    // Monster-type -> sprite slot index tables (23 MBF32 entries each).
    std::vector<int> near_primary_map;   // 3.NUM
    std::vector<int> near_alternate_map; // 3A.NUM
    std::vector<int> far_primary_map;    // 5.NUM
    std::vector<int> far_alternate_map;  // 5A.NUM
};

struct RevengeMapLevel {
    static constexpr int kWidth = 20;
    static constexpr int kHeight = 21;
    static constexpr int kMaxLevels = 71;

    // 20x21 grid: for 7.NUM, true = walkable (bit 0), false = blocked (bit 1);
    // for 1.BIN explored bitmask, true = explored (bit 1), false = unexplored (bit 0).
    bool walkable[kHeight][kWidth]{};

    // Raw 20-bit column bitmask per row as decoded from MBF32 floats.
    uint32_t row_masks[kHeight]{};

    bool in_bounds(int x, int y) const {
        return x >= 0 && x < kWidth && y >= 0 && y < kHeight;
    }

    bool is_walkable(int x, int y) const {
        return in_bounds(x, y) && walkable[y][x];
    }
};

struct RevengeSpawnEntry {
    int16_t position = 0; // From 1.NUM
    int16_t strength = 0; // From 2.NUM (monster HP / strength)
};

struct RevengeSpawnTable {
    static constexpr int kLevels = 70;
    static constexpr int kEntriesPerLevel = 40;

    std::array<std::array<RevengeSpawnEntry, kEntriesPerLevel>, kLevels> levels{};

    RevengeSpawnEntry entry(int level, int index) const {
        if (level < 0 || level >= kLevels || index < 0 || index >= kEntriesPerLevel) {
            return RevengeSpawnEntry{};
        }
        return levels[static_cast<size_t>(level)][static_cast<size_t>(index)];
    }
};

struct RevengeAssets {
    RevengeSpriteSet sprites;
    std::vector<RevengeMapLevel> levels;   // 7.NUM (71 levels x 21 rows)
    std::vector<RevengeMapLevel> explored; // 1.BIN (71 levels x 21 rows)
    RevengeSpawnTable spawns;              // 1.NUM + 2.NUM (70 levels x 40 entries)
    std::vector<HelpDocument> help_docs;   // H1.OVL .. H8.OVL
};

std::vector<RevengeNearSprite> decode_revenge_near_sprites(const std::vector<uint8_t>& payload);
std::vector<RevengeFarSprite> decode_revenge_far_sprites(const std::vector<uint8_t>& payload);
std::vector<int> decode_revenge_sprite_table(const std::vector<uint8_t>& payload);
std::vector<RevengeMapLevel> decode_revenge_map_levels(const std::vector<uint8_t>& payload,
                                                       bool bit_means_blocked = true);
RevengeSpawnTable decode_revenge_spawn_table(const std::vector<uint8_t>& pos_payload,
                                             const std::vector<uint8_t>& hp_payload);
HelpDocument load_revenge_help_document(const std::filesystem::path& path);

RevengeAssets load_revenge_assets(const std::filesystem::path& dir);

// Convert the first 50 levels (cropping 20x21 to 16x16) into a DungeonMap
// with proper wall bits for the shared 3D dungeon explorer.
DungeonMap revenge_to_dungeon_map(const RevengeAssets& assets);

} // namespace openmoraffs
