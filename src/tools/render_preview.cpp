#include "openmoraffs/game/engine.hpp"
#include "openmoraffs/render/dungeon_view.hpp"
#include "openmoraffs/render/framebuffer.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

namespace {

bool write_ppm(const std::filesystem::path& path, const openmoraffs::Framebuffer& fb) {
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        std::cerr << "Failed to open output file: " << path << "\n";
        return false;
    }

    const int w = fb.width();
    const int h = fb.height();
    out << "P6\n" << w << ' ' << h << "\n255\n";

    const size_t pixel_count = static_cast<size_t>(w) * static_cast<size_t>(h);
    const uint32_t* pixels = fb.pixels();
    std::vector<uint8_t> rgb(pixel_count * 3);

    for (size_t i = 0; i < pixel_count; ++i) {
        const uint32_t px = pixels[i];
        rgb[i * 3 + 0] = static_cast<uint8_t>((px >> 24) & 0xFFu);
        rgb[i * 3 + 1] = static_cast<uint8_t>((px >> 16) & 0xFFu);
        rgb[i * 3 + 2] = static_cast<uint8_t>((px >> 8) & 0xFFu);
    }

    out.write(reinterpret_cast<const char*>(rgb.data()), static_cast<std::streamsize>(rgb.size()));
    if (!out) {
        std::cerr << "Failed to write PPM data: " << path << "\n";
        return false;
    }
    return true;
}

void take_exploration_steps(openmoraffs::GameEngine& engine, int steps) {
    constexpr std::array<openmoraffs::Direction, 4> kDirs = {
        openmoraffs::Direction::North,
        openmoraffs::Direction::East,
        openmoraffs::Direction::South,
        openmoraffs::Direction::West,
    };

    std::optional<openmoraffs::Direction> last_dir;
    for (int step = 0; step < steps; ++step) {
        bool moved = false;

        // Prefer moving forward or turning rather than immediately backtracking.
        for (openmoraffs::Direction dir : kDirs) {
            if (last_dir.has_value() && dir == openmoraffs::dir_opposite(*last_dir)) {
                continue;
            }
            if (engine.try_move(dir)) {
                last_dir = dir;
                moved = true;
                break;
            }
        }

        // Fall back to backtracking if we are at a dead end.
        if (!moved && last_dir.has_value()) {
            const openmoraffs::Direction back = openmoraffs::dir_opposite(*last_dir);
            if (engine.try_move(back)) {
                last_dir = back;
                moved = true;
            }
        }

        if (!moved) {
            break;
        }
    }
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "Usage: moraff_preview <game-dir> <out-prefix>\n";
        return 1;
    }

    const std::filesystem::path game_dir = argv[1];
    const std::string out_prefix = argv[2];

    openmoraffs::GameEngine engine;
    if (!engine.load_game_directory(game_dir)) {
        std::cerr << "Failed to load game directory '" << game_dir.string()
                  << "': " << engine.status_message() << "\n";
        return 1;
    }

    take_exploration_steps(engine, 2);

    openmoraffs::Framebuffer fb(openmoraffs::DungeonRenderer::kLogicalWidth,
                                openmoraffs::DungeonRenderer::kLogicalHeight);
    openmoraffs::DungeonRenderer renderer;

    // 1. Main 4-way dungeon view
    renderer.render(fb, engine);
    if (!write_ppm(out_prefix + "_dungeon.ppm", fb)) {
        return 1;
    }

    // 2. Expanded map view
    engine.toggle_mode(openmoraffs::UiMode::ExpandedMap);
    renderer.render(fb, engine);
    if (!write_ppm(out_prefix + "_map.ppm", fb)) {
        return 1;
    }

    return 0;
}
