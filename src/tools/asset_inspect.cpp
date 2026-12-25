#include "openmoraffs/assets/dung_loader.hpp"
#include "openmoraffs/assets/fnt_loader.hpp"
#include "openmoraffs/assets/pic_loader.hpp"
#include "openmoraffs/assets/revenge_loader.hpp"
#include "openmoraffs/assets/text_loader.hpp"
#include "openmoraffs/assets/worldmap_loader.hpp"
#include "openmoraffs/core/game_detect.hpp"
#include "openmoraffs/game/monsters.hpp"

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: moraff_inspect <game-dir> [--export-pics <out-dir>]\n";
        return 1;
    }

    const fs::path game_dir = argv[1];
    fs::path export_dir;
    for (int i = 2; i < argc; ++i) {
        if (std::string(argv[i]) == "--export-pics" && i + 1 < argc) {
            export_dir = argv[++i];
        }
    }

    const auto install = openmoraffs::detect_game_install(game_dir);
    std::cout << "Detected: " << (install.display_name.empty() ? "Unknown" : install.display_name)
              << " (" << game_dir.string() << ")\n";

    if (install.id == openmoraffs::GameId::MoraffsRevenge) {
        const auto rev = openmoraffs::load_revenge_assets(game_dir);
        std::cout << "  [REVENGE] Near primary sprites: " << rev.sprites.near_primary.size() << " slots\n";
        std::cout << "  [REVENGE] Far primary sprites:  " << rev.sprites.far_primary.size() << " slots\n";
        std::cout << "  [REVENGE] Map levels (7.NUM):   " << rev.levels.size() << " levels (20x21)\n";
        std::cout << "  [REVENGE] Help overlays (OVL):  " << rev.help_docs.size() << " documents\n";
        return 0;
    }

    // Inspect all .PIC files
    std::vector<fs::path> pics;
    for (const auto& entry : fs::directory_iterator(game_dir)) {
        if (!entry.is_regular_file()) continue;
        std::string ext = entry.path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), ::toupper);
        if (ext == ".PIC") pics.push_back(entry.path());
    }
    std::sort(pics.begin(), pics.end());

    if (!export_dir.empty()) {
        fs::create_directories(export_dir);
    }

    size_t total_images = 0;
    for (const auto& p : pics) {
        const auto arch = openmoraffs::load_pic_archive(p);
        total_images += arch.images.size();
        std::cout << "  [PIC] " << arch.source_name << ": " << arch.images.size()
                  << " images (" << arch.bytes_consumed << "/" << arch.total_bytes << " bytes)\n";
        if (!export_dir.empty()) {
            for (size_t idx = 0; idx < arch.images.size(); ++idx) {
                const fs::path out = export_dir / (p.stem().string() + "_" + std::to_string(idx) + ".ppm");
                openmoraffs::save_pic_ppm(arch.images[idx], out);
            }
        }
    }
    std::cout << "Total .PIC images decoded: " << total_images << "\n";

    for (const char* fnt_name : {"320X200.FNT", "360X480.FNT", "EHOUT.FNT"}) {
        if (const auto p = install.find_file_ci(fnt_name); !p.empty()) {
            const auto fnt = openmoraffs::load_font_file(p);
            std::cout << "  [FNT] " << fnt.source_name << ": " << fnt.banks.size() << " bank(s)";
            for (const auto& b : fnt.banks) {
                std::cout << " [h=" << b.height << ", bits=" << b.row_bits << ", adv=" << b.advance_x << "]";
            }
            std::cout << "\n";
        }
    }

    for (const char* dung_name : {"DUNG.BIN", "UNFDUNG.BIN"}) {
        if (const auto p = install.find_file_ci(dung_name); !p.empty()) {
            const auto dung = openmoraffs::load_dungeon_map(p);
            auto [sx, sy] = dung.find_start_cell(0);
            std::cout << "  [MAP] " << p.filename().string() << ": " << dung.raw_bytes.size()
                      << " bytes, " << dung.active_levels << " active levels, L0 start=(" << sx << "," << sy << ")\n";
        }
    }

    if (const auto p = install.find_file_ci("WORLDMAP.BIN"); !p.empty()) {
        const auto wm = openmoraffs::load_world_map(p);
        int land = 0;
        for (int y = 0; y < openmoraffs::WorldMap::kHeight; ++y) {
            for (int x = 0; x < openmoraffs::WorldMap::kWidth; ++x) {
                if (wm.tile(x, y) != openmoraffs::OverworldTile::Ocean) ++land;
            }
        }
        std::cout << "  [OVERWORLD] WORLDMAP.BIN: 64x64 (" << land << " land tiles)\n";
    }

    if (const auto p = install.find_file_ci("MD.BIN"); !p.empty()) {
        openmoraffs::MonsterDatabase mdb;
        mdb.load_unforgiven_md_bin(p);
        std::cout << "  [MONSTERS] MD.BIN: " << mdb.size() << " monsters across 20 sections\n";
    }

    for (const char* sp_name : {"SPELLS.HLP", "USPELLS.HLP"}) {
        if (const auto p = install.find_file_ci(sp_name); !p.empty()) {
            const auto spells = openmoraffs::load_spells_help(p);
            std::cout << "  [SPELLS] " << p.filename().string() << ": " << spells.size() << " spells\n";
        }
    }

    return 0;
}
