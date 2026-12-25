#include "openmoraffs/core/types.hpp"

namespace openmoraffs {

const std::array<RGBA, 32>& default_palette() {
    static const std::array<RGBA, 32> kPal = {{
        // Standard EGA/VGA 16-color palette
        {  0,   0,   0, 255}, // 0  Black (transparent in .PIC sprites)
        {  0,   0, 170, 255}, // 1  Blue
        {  0, 170,   0, 255}, // 2  Green
        {  0, 170, 170, 255}, // 3  Cyan
        {170,   0,   0, 255}, // 4  Red
        {170,   0, 170, 255}, // 5  Magenta
        {170,  85,   0, 255}, // 6  Brown
        {170, 170, 170, 255}, // 7  Light Gray
        { 85,  85,  85, 255}, // 8  Dark Gray
        { 85,  85, 255, 255}, // 9  Bright Blue
        { 85, 255,  85, 255}, // 10 Bright Green
        { 85, 255, 255, 255}, // 11 Bright Cyan
        {255,  85,  85, 255}, // 12 Bright Red
        {255,  85, 255, 255}, // 13 Bright Magenta
        {255, 255,  85, 255}, // 14 Yellow
        {255, 255, 255, 255}, // 15 White
        // Extended 16 colors used by VGA 256-color / 32-color .PIC sprites
        { 64, 128,  32, 255}, // 16 Olive / dark moss
        {192, 128,  64, 255}, // 17 Tan / wood
        {128,  64,  32, 255}, // 18 Dark brown
        { 64,  64, 128, 255}, // 19 Slate blue
        {128,  64, 128, 255}, // 20 Purple
        { 64, 128, 128, 255}, // 21 Teal
        {192, 192, 192, 255}, // 22 Silver
        {128, 128, 128, 255}, // 23 Mid gray
        {255, 160,  64, 255}, // 24 Orange
        {255, 192, 128, 255}, // 25 Peach
        {128, 224,  64, 255}, // 26 Lime
        { 64, 224, 192, 255}, // 27 Turquoise
        {128, 160, 255, 255}, // 28 Sky blue
        {224, 128, 255, 255}, // 29 Lavender
        {255, 128, 160, 255}, // 30 Pink
        {255, 255, 192, 255}, // 31 Cream
    }};
    return kPal;
}

const std::array<RGBA, 32>& palette_for_game(int game_id_int) {
    // Classic Moraff's World EGA/VGA palette (crisp stone gray/cyan/yellow/green/red/brown)
    static const std::array<RGBA, 32> kWorldPal = {{
        {  0,   0,   0, 255}, // 0  Black (transparent in .PIC sprites)
        {  0,   0, 170, 255}, // 1  Blue
        {  0, 170,   0, 255}, // 2  Green
        {  0, 170, 170, 255}, // 3  Cyan
        {170,   0,   0, 255}, // 4  Red
        {170,   0, 170, 255}, // 5  Magenta
        {170,  85,   0, 255}, // 6  Brown
        {170, 170, 170, 255}, // 7  Stone Light Gray
        { 85,  85,  85, 255}, // 8  Stone Dark Gray
        { 85,  85, 255, 255}, // 9  Bright Blue
        { 85, 255,  85, 255}, // 10 Bright Green
        { 85, 255, 255, 255}, // 11 Bright Cyan
        {255,  85,  85, 255}, // 12 Bright Red
        {255,  85, 255, 255}, // 13 Bright Magenta
        {255, 255,  85, 255}, // 14 Yellow
        {255, 255, 255, 255}, // 15 White
        { 72, 128,  40, 255}, // 16 Moss green
        {188, 124,  64, 255}, // 17 Warm wood
        {128,  64,  28, 255}, // 18 Dark oak brown
        { 68,  76, 132, 255}, // 19 Slate blue
        {132,  64, 132, 255}, // 20 Royal purple
        { 56, 136, 136, 255}, // 21 Stone teal
        {200, 200, 200, 255}, // 22 Crisp stone silver
        {124, 124, 124, 255}, // 23 Mid stone gray
        {240, 148,  48, 255}, // 24 Torch orange
        {248, 192, 132, 255}, // 25 Sand / peach
        {128, 216,  64, 255}, // 26 Leaf lime
        { 64, 216, 192, 255}, // 27 Aqua
        {120, 160, 248, 255}, // 28 Sky blue
        {216, 128, 248, 255}, // 29 Lavender
        {248, 120, 152, 255}, // 30 Rose
        {252, 248, 192, 255}, // 31 Parchment cream
    }};

    // Dungeons of the Unforgiven vibrant VGA palette (bright cyan/yellow/green/orange/crimson)
    static const std::array<RGBA, 32> kUnforgivenPal = {{
        {  0,   0,   0, 255}, // 0  Black (transparent)
        { 24,  48, 208, 255}, // 1  Vibrant Royal Blue
        { 16, 188,  48, 255}, // 2  Emerald Green
        {  0, 204, 212, 255}, // 3  Vibrant Cyan
        {204,  20,  36, 255}, // 4  Crimson Red
        {192,  32, 196, 255}, // 5  Deep Magenta
        {212, 108,  20, 255}, // 6  Burnt Orange / Amber
        {188, 192, 200, 255}, // 7  Light Steel Gray
        { 92,  96, 108, 255}, // 8  Dark Steel Gray
        { 80, 120, 255, 255}, // 9  Electric Blue
        { 64, 255,  96, 255}, // 10 Neon Green
        { 64, 255, 255, 255}, // 11 Bright Cyan
        {255,  56,  64, 255}, // 12 Bright Crimson
        {255,  88, 248, 255}, // 13 Hot Magenta
        {255, 248,  48, 255}, // 14 Vivid Yellow
        {255, 255, 255, 255}, // 15 Pure White
        { 48, 152,  36, 255}, // 16 Jungle green
        {232, 140,  44, 255}, // 17 Golden ochre
        {148,  52,  24, 255}, // 18 Rust brown
        { 56,  72, 168, 255}, // 19 Indigo
        {152,  52, 184, 255}, // 20 Violet
        { 32, 164, 168, 255}, // 21 Deep turquoise
        {212, 216, 224, 255}, // 22 Bright silver
        {132, 136, 148, 255}, // 23 Slate gray
        {255, 136,  24, 255}, // 24 Fiery Orange
        {255, 196, 112, 255}, // 25 Warm Gold
        {144, 248,  48, 255}, // 26 Chartreuse
        { 48, 240, 200, 255}, // 27 Seafoam Cyan
        {104, 176, 255, 255}, // 28 Cerulean
        {224, 112, 255, 255}, // 29 Orchid
        {255,  96, 144, 255}, // 30 Coral Crimson
        {255, 252, 180, 255}, // 31 Bright Cream
    }};

    // Moraff's Revenge authentic CGA Palette 1 (Black / Cyan / Magenta / White)
    static const std::array<RGBA, 32> kRevengeCgaPal = {{
        {  0,   0,   0, 255}, // 0  Black
        {  0, 170, 170, 255}, // 1  Cyan
        {  0, 170, 170, 255}, // 2  Cyan
        {  0, 170, 170, 255}, // 3  Cyan
        {  0, 170, 170, 255}, // 4  Cyan
        {  0, 170, 170, 255}, // 5  Cyan
        { 85, 255, 255, 255}, // 6  Light Cyan
        { 85, 255, 255, 255}, // 7  Light Cyan
        { 85, 255, 255, 255}, // 8  Light Cyan
        { 85, 255, 255, 255}, // 9  Light Cyan
        { 85, 255, 255, 255}, // 10 Light Cyan
        { 85, 255, 255, 255}, // 11 Light Cyan
        {170,   0, 170, 255}, // 12 Magenta
        {255,  85, 255, 255}, // 13 Light Magenta
        {255,  85, 255, 255}, // 14 Light Magenta
        {255, 255, 255, 255}, // 15 White
        {  0, 170, 170, 255}, // 16 Cyan
        {  0, 170, 170, 255}, // 17 Cyan
        { 85, 255, 255, 255}, // 18 Light Cyan
        { 85, 255, 255, 255}, // 19 Light Cyan
        {170,   0, 170, 255}, // 20 Magenta
        {170,   0, 170, 255}, // 21 Magenta
        {255, 255, 255, 255}, // 22 White
        { 85, 255, 255, 255}, // 23 Light Cyan
        {255,  85, 255, 255}, // 24 Light Magenta
        {255,  85, 255, 255}, // 25 Light Magenta
        { 85, 255, 255, 255}, // 26 Light Cyan
        { 85, 255, 255, 255}, // 27 Light Cyan
        {  0, 170, 170, 255}, // 28 Cyan
        {255,  85, 255, 255}, // 29 Light Magenta
        {170,   0, 170, 255}, // 30 Magenta
        {255, 255, 255, 255}, // 31 White
    }};

    switch (game_id_int) {
        case 2:  return kUnforgivenPal;
        case 3:  return kRevengeCgaPal;
        default: return kWorldPal;
    }
}

} // namespace openmoraffs
