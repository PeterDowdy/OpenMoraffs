#pragma once

#include "openmoraffs/assets/dung_loader.hpp"
#include "openmoraffs/assets/worldmap_loader.hpp"
#include "openmoraffs/game/character.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace openmoraffs {

enum class LandmarkKind : uint8_t {
    Town,
    Castle,
    DungeonEntrance,
    Shrine,
};

struct WildernessLandmark {
    std::string name;
    LandmarkKind kind = LandmarkKind::Town;
    int wx = 0;
    int wy = 0;
    int target_dungeon_level = 0;
};

std::vector<WildernessLandmark> generate_wilderness_landmarks(const WorldMap& wm);

enum class SpecialTileKind : uint8_t {
    None,
    Trap,
    Pit,
    Spinner,
    Teleporter,
    Fountain,
};

struct SpecialTile {
    SpecialTileKind kind = SpecialTileKind::None;
    int x = 0;
    int y = 0;
    int dest_x = 0;
    int dest_y = 0;
    bool triggered = false;
};

struct TrapOutcome {
    bool triggered = false;
    int hp_delta = 0;
    int new_x = 0;
    int new_y = 0;
    bool spun = false;
    std::string message;
};

class DungeonFeatures {
public:
    void populate(const DungeonMap& map);

    SpecialTileKind tile_at(int level, int x, int y) const;

    TrapOutcome step_on(int level, int x, int y, Character& player, uint32_t& rng_seed);

    int reveal_secret_doors(const DungeonMap& map, int level, int x, int y) const;

private:
    std::vector<std::vector<SpecialTile>> level_tiles_;
};

std::vector<std::string> load_unforgiven_milestones(const std::filesystem::path& uh2_path);

} // namespace openmoraffs
