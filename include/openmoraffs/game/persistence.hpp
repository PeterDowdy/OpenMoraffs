#pragma once

#include "openmoraffs/game/character.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

namespace openmoraffs {

struct EngineConfig {
    int window_scale = 2;
    bool fullscreen = false;
    bool preserve_aspect = true;
    bool sound_enabled = true;
    float sound_volume = 0.5f;
    int brick_speed = 3;      // 1..5
    int video_mode = 0;       // 0=640x400, 1=320x200, 2=360x480
    bool textured_walls = true;
    std::string last_game_dir;
};

struct SaveGameData {
    int version = 1;
    std::string game_id_name;
    Character character;

    int dungeon_level = 1;
    int px = 0;
    int py = 0;

    bool in_wilderness = false;
    int wx = 0;
    int wy = 0;

    int turns = 0;
    int age_days = 0;

    int copper_stones = 0;
    int silver_stones = 0;
    int gold_stones = 0;
    int bank_jewels = 0;

    int equipped_weapon_id = -1;
    int equipped_armor_id = -1;
    std::vector<int> inventory_ids;

    std::vector<uint8_t> explored_bits;
    std::vector<std::tuple<int, int, int>> dug_cells;
};

struct SaveSlotInfo {
    std::filesystem::path path;
    std::string slot_name;
    std::string character_name;
    std::string game_id_name;
    int level = 0;
    int dungeon_level = 1;
    int turns = 0;
};

bool save_game(const std::filesystem::path& path, const SaveGameData& data);
std::optional<SaveGameData> load_game(const std::filesystem::path& path);

bool save_config(const std::filesystem::path& path, const EngineConfig& cfg);
EngineConfig load_config(const std::filesystem::path& path);

std::vector<SaveSlotInfo> list_save_slots(const std::filesystem::path& save_dir);

// Best-effort importer for raw DOS save files from Moraff's World / Unforgiven.
// Handles exact 2,344-byte morafwor/0 saves as well as fallback heuristic parsing.
// Safely rejects malformed, empty, or unreadable files with std::nullopt.
std::optional<SaveGameData> import_dos_save(const std::filesystem::path& path);

// Exports a SaveGameData record into the exact 2,344-byte Moraff's World DOS save format.
bool export_dos_save(const std::filesystem::path& path, const SaveGameData& data);

} // namespace openmoraffs
