#pragma once

#include <array>
#include <cstdint>
#include <utility>

namespace openmoraffs {

enum class Direction : uint8_t {
    North = 0,
    East = 1,
    South = 2,
    West = 3,
};

constexpr int dir_dx(Direction d) {
    switch (d) {
        case Direction::East: return 1;
        case Direction::West: return -1;
        default: return 0;
    }
}

constexpr int dir_dy(Direction d) {
    switch (d) {
        case Direction::North: return -1;
        case Direction::South: return 1;
        default: return 0;
    }
}

constexpr Direction dir_opposite(Direction d) {
    return static_cast<Direction>((static_cast<uint8_t>(d) + 2) & 3);
}

constexpr Direction dir_left(Direction d) {
    return static_cast<Direction>((static_cast<uint8_t>(d) + 3) & 3);
}

constexpr Direction dir_right(Direction d) {
    return static_cast<Direction>((static_cast<uint8_t>(d) + 1) & 3);
}

constexpr const char* dir_name(Direction d) {
    switch (d) {
        case Direction::North: return "NORTH";
        case Direction::East: return "EAST";
        case Direction::South: return "SOUTH";
        case Direction::West: return "WEST";
    }
    return "?";
}

struct RGBA {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    uint8_t a = 255;

    constexpr uint32_t pack_rgba() const {
        return (static_cast<uint32_t>(r) << 24) |
               (static_cast<uint32_t>(g) << 16) |
               (static_cast<uint32_t>(b) << 8) |
               static_cast<uint32_t>(a);
    }

    constexpr bool operator==(const RGBA&) const = default;
};

enum class VideoModePreset : uint8_t {
    Mode640x400 = 0,
    Mode320x200,
    Mode360x480,
    Mode800x600,
};

constexpr std::pair<int, int> video_mode_dimensions(VideoModePreset mode) {
    switch (mode) {
        case VideoModePreset::Mode640x400: return {640, 400};
        case VideoModePreset::Mode320x200: return {320, 200};
        case VideoModePreset::Mode360x480: return {360, 480};
        case VideoModePreset::Mode800x600: return {800, 600};
    }
    return {640, 400};
}

constexpr const char* video_mode_name(VideoModePreset mode) {
    switch (mode) {
        case VideoModePreset::Mode640x400: return "640x400 EGA/VGA";
        case VideoModePreset::Mode320x200: return "320x200 MCGA";
        case VideoModePreset::Mode360x480: return "360x480 Mode X";
        case VideoModePreset::Mode800x600: return "800x600 SVGA";
    }
    return "640x400 EGA/VGA";
}

// 32-color palette: 0..15 standard EGA/VGA colors, 16..31 extended palette for .PIC sprites.
const std::array<RGBA, 32>& default_palette();

// Authentic per-game 32-color palette indexed by GameId integer value:
//   0 / 1 / 4 (Moraff's World / Beginner's): classic EGA/VGA palette
//   2 (Dungeons of the Unforgiven): vibrant VGA palette
//   3 (Moraff's Revenge): authentic CGA cyan/magenta/white palette
const std::array<RGBA, 32>& palette_for_game(int game_id_int);

} // namespace openmoraffs
