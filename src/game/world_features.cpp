#include "openmoraffs/game/world_features.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <limits>
#include <string_view>
#include <utility>

namespace openmoraffs {

namespace {

uint32_t next_rng(uint32_t& seed) {
    if (seed == 0) {
        seed = 0x9E3779B9u;
    }
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}

std::string trim_and_clean(std::string_view text) {
    std::string out;
    out.reserve(text.size());

    bool prev_space = false;
    int consecutive_newlines = 0;
    for (char ch : text) {
        if (ch == '\r') {
            continue;
        }
        if (ch == '\n') {
            while (!out.empty() && out.back() == ' ') {
                out.pop_back();
            }
            if (!out.empty() && consecutive_newlines < 2) {
                out.push_back('\n');
                ++consecutive_newlines;
            }
            prev_space = false;
            continue;
        }
        const unsigned char uch = static_cast<unsigned char>(ch);
        if (uch < 0x20 || uch > 0x7E) {
            if (!prev_space && !out.empty() && out.back() != '\n') {
                out.push_back(' ');
                prev_space = true;
            }
            continue;
        }
        if (ch == ' ') {
            if (!prev_space && !out.empty() && out.back() != '\n') {
                out.push_back(' ');
                prev_space = true;
            }
        } else {
            out.push_back(ch);
            prev_space = false;
            consecutive_newlines = 0;
        }
    }

    while (!out.empty() && (out.back() == ' ' || out.back() == '\n')) {
        out.pop_back();
    }
    return out;
}

} // namespace

std::vector<WildernessLandmark> generate_wilderness_landmarks(const WorldMap& wm) {
    struct LandmarkSpec {
        const char* name;
        LandmarkKind kind;
        int anchor_x;
        int anchor_y;
        int target_level;
        OverworldTile preferred_tile;
    };

    static constexpr std::array<LandmarkSpec, 8> kSpecs = {{
        {"Moraff Village",   LandmarkKind::Town,            16, 20,  0, OverworldTile::Coast},
        {"Northwatch Town",  LandmarkKind::Town,            32,  8,  2, OverworldTile::Coast},
        {"Eastport",         LandmarkKind::Town,            54, 30,  4, OverworldTile::Coast},
        {"Ironhold",         LandmarkKind::Town,            12, 48,  6, OverworldTile::Interior},
        {"Castle Moraff",    LandmarkKind::Castle,          32, 32, 10, OverworldTile::Interior},
        {"Shadow Keep",      LandmarkKind::Castle,          50, 12, 15, OverworldTile::Interior},
        {"Cavern of Trials", LandmarkKind::DungeonEntrance, 48, 50, 20, OverworldTile::Interior},
        {"Ancient Shrine",   LandmarkKind::Shrine,          28, 52,  8, OverworldTile::Interior},
    }};

    struct LandCell {
        int x;
        int y;
        OverworldTile tile;
        bool used = false;
    };

    std::vector<LandCell> land_cells;
    land_cells.reserve(WorldMap::kWidth * WorldMap::kHeight / 2);
    for (int y = 0; y < WorldMap::kHeight; ++y) {
        for (int x = 0; x < WorldMap::kWidth; ++x) {
            const OverworldTile t = wm.tile(x, y);
            if (t == OverworldTile::Coast || t == OverworldTile::Interior) {
                land_cells.push_back(LandCell{x, y, t, false});
            }
        }
    }

    std::vector<WildernessLandmark> landmarks;
    if (land_cells.empty()) {
        return landmarks;
    }

    landmarks.reserve(kSpecs.size());

    for (const auto& spec : kSpecs) {
        int best_idx = -1;
        int best_score = std::numeric_limits<int>::max();

        // First pass: prefer unused cells with good separation from existing landmarks.
        for (size_t i = 0; i < land_cells.size(); ++i) {
            const auto& cell = land_cells[i];
            if (cell.used) continue;

            const int dx = cell.x - spec.anchor_x;
            const int dy = cell.y - spec.anchor_y;
            int score = dx * dx + dy * dy;
            if (cell.tile != spec.preferred_tile) {
                score += 18;
            }
            for (const auto& placed : landmarks) {
                const int pdx = cell.x - placed.wx;
                const int pdy = cell.y - placed.wy;
                const int dist2 = pdx * pdx + pdy * pdy;
                if (dist2 < 16) {
                    score += (16 - dist2) * 10;
                }
            }

            if (score < best_score) {
                best_score = score;
                best_idx = static_cast<int>(i);
            }
        }

        // Fallback if the map has fewer than 8 land cells: allow reusing the closest valid land cell.
        if (best_idx < 0) {
            for (size_t i = 0; i < land_cells.size(); ++i) {
                const auto& cell = land_cells[i];
                const int dx = cell.x - spec.anchor_x;
                const int dy = cell.y - spec.anchor_y;
                const int score = dx * dx + dy * dy;
                if (score < best_score) {
                    best_score = score;
                    best_idx = static_cast<int>(i);
                }
            }
        }

        const auto& chosen = land_cells[static_cast<size_t>(best_idx)];
        land_cells[static_cast<size_t>(best_idx)].used = true;

        WildernessLandmark lm;
        lm.name = spec.name;
        lm.kind = spec.kind;
        lm.wx = chosen.x;
        lm.wy = chosen.y;
        lm.target_dungeon_level = spec.target_level;
        landmarks.push_back(std::move(lm));
    }

    return landmarks;
}

void DungeonFeatures::populate(const DungeonMap& map) {
    level_tiles_.clear();
    if (map.active_levels <= 0) {
        return;
    }

    level_tiles_.resize(static_cast<size_t>(map.active_levels));

    for (int lvl = 0; lvl < map.active_levels; ++lvl) {
        const auto start_cell = map.find_start_cell(lvl);
        std::vector<std::pair<int, int>> carved;
        carved.reserve(DungeonMap::kWidth * DungeonMap::kLevelHeight);

        for (int y = 0; y < DungeonMap::kLevelHeight; ++y) {
            for (int x = 0; x < DungeonMap::kWidth; ++x) {
                if (x == start_cell.first && y == start_cell.second) {
                    continue;
                }
                if (map.cell(lvl, x, y).is_carved()) {
                    carved.emplace_back(x, y);
                }
            }
        }

        if (carved.empty()) {
            continue;
        }

        // Deterministic Fisher-Yates shuffle seeded per level.
        uint32_t seed = 0x51A7F00Du ^ (static_cast<uint32_t>(lvl + 1) * 2654435761u);
        for (size_t i = carved.size(); i > 1; --i) {
            const size_t j = static_cast<size_t>(next_rng(seed) % static_cast<uint32_t>(i));
            std::swap(carved[i - 1], carved[j]);
        }

        // Desired mix of special tiles per level, capped to available carved cells.
        static constexpr std::array<SpecialTileKind, 8> kPattern = {{
            SpecialTileKind::Fountain,
            SpecialTileKind::Trap,
            SpecialTileKind::Pit,
            SpecialTileKind::Spinner,
            SpecialTileKind::Teleporter,
            SpecialTileKind::Trap,
            SpecialTileKind::Pit,
            SpecialTileKind::Trap,
        }};

        const size_t max_tiles = std::min(kPattern.size(), std::max<size_t>(1, carved.size() / 4));
        const size_t count = std::min(carved.size(), max_tiles);

        auto& tiles = level_tiles_[static_cast<size_t>(lvl)];
        tiles.reserve(count);

        for (size_t i = 0; i < count; ++i) {
            SpecialTile st;
            st.kind = kPattern[i];
            st.x = carved[i].first;
            st.y = carved[i].second;
            st.dest_x = st.x;
            st.dest_y = st.y;
            st.triggered = false;

            if (st.kind == SpecialTileKind::Teleporter && carved.size() >= 2) {
                // Pick a valid carved destination cell that isn't the teleporter itself.
                size_t dest_idx = (i + carved.size() / 2) % carved.size();
                if (dest_idx == i) {
                    dest_idx = (i + 1) % carved.size();
                }
                st.dest_x = carved[dest_idx].first;
                st.dest_y = carved[dest_idx].second;
            }

            tiles.push_back(st);
        }
    }
}

SpecialTileKind DungeonFeatures::tile_at(int level, int x, int y) const {
    if (level < 0 || level >= static_cast<int>(level_tiles_.size())) {
        return SpecialTileKind::None;
    }
    for (const auto& tile : level_tiles_[static_cast<size_t>(level)]) {
        if (tile.x == x && tile.y == y) {
            return tile.kind;
        }
    }
    return SpecialTileKind::None;
}

TrapOutcome DungeonFeatures::step_on(int level, int x, int y, Character& player, uint32_t& rng_seed) {
    TrapOutcome out;
    out.new_x = x;
    out.new_y = y;

    if (level < 0 || level >= static_cast<int>(level_tiles_.size())) {
        return out;
    }

    auto& tiles = level_tiles_[static_cast<size_t>(level)];
    SpecialTile* found = nullptr;
    for (auto& tile : tiles) {
        if (tile.x == x && tile.y == y) {
            found = &tile;
            break;
        }
    }

    if (found == nullptr || found->kind == SpecialTileKind::None) {
        return out;
    }

    switch (found->kind) {
        case SpecialTileKind::Trap: {
            if (found->triggered) {
                return out;
            }
            found->triggered = true;
            out.triggered = true;

            const int save_chance = std::clamp((player.stats.dex + player.stats.luck) / 2, 5, 85);
            const int roll = static_cast<int>(next_rng(rng_seed) % 100u);
            if (roll < save_chance) {
                out.hp_delta = 0;
                out.message = "You spot a dungeon trap and deftly evade it!";
            } else {
                const int dmg = 3 + level + static_cast<int>(next_rng(rng_seed) % 6u);
                const int old_hp = player.hp;
                player.hp = std::max(0, player.hp - dmg);
                out.hp_delta = player.hp - old_hp;
                out.message = "A hidden trap springs! You suffer " + std::to_string(-out.hp_delta) + " damage.";
            }
            break;
        }
        case SpecialTileKind::Pit: {
            found->triggered = true;
            out.triggered = true;

            const int dmg = 4 + level + static_cast<int>(next_rng(rng_seed) % 5u);
            const int old_hp = player.hp;
            player.hp = std::max(0, player.hp - dmg);
            out.hp_delta = player.hp - old_hp;
            out.message = "You tumble into a pit and lose " + std::to_string(-out.hp_delta) + " HP!";
            break;
        }
        case SpecialTileKind::Spinner: {
            out.triggered = true;
            out.spun = true;
            out.message = "The dungeon floor spins wildly beneath your feet!";
            break;
        }
        case SpecialTileKind::Teleporter: {
            out.triggered = true;
            out.new_x = found->dest_x;
            out.new_y = found->dest_y;
            out.message = "A glowing teleportation rune whisks you across the level!";
            break;
        }
        case SpecialTileKind::Fountain: {
            if (found->triggered) {
                out.triggered = false;
                out.message = "The healing fountain has run dry.";
            } else {
                found->triggered = true;
                out.triggered = true;
                const int old_hp = player.hp;
                const int hp_heal = std::max(5, player.max_hp / 2);
                const int sp_heal = std::max(2, player.max_sp / 2);
                player.hp = std::min(player.max_hp, player.hp + hp_heal);
                player.sp = std::min(player.max_sp, player.sp + sp_heal);
                out.hp_delta = player.hp - old_hp;
                out.message = "You drink from a cool healing fountain, restoring HP and SP!";
            }
            break;
        }
        case SpecialTileKind::None:
            break;
    }

    return out;
}

int DungeonFeatures::reveal_secret_doors(const DungeonMap& map, int level, int x, int y) const {
    if (!map.in_bounds(level, x, y)) {
        return 0;
    }
    int count = 0;
    for (int d = 0; d < 4; ++d) {
        if (map.effective_wall(level, x, y, static_cast<Direction>(d)) == WallType::Secret) {
            ++count;
        }
    }
    return count;
}

std::vector<std::string> load_unforgiven_milestones(const std::filesystem::path& uh2_path) {
    std::vector<std::string> milestones;
    std::ifstream f(uh2_path, std::ios::binary);
    if (!f) {
        return milestones;
    }

    std::string raw((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (raw.empty()) {
        return milestones;
    }

    // Normalize non-printable binary padding into newlines/spaces while preserving ASCII text.
    std::string normalized;
    normalized.reserve(raw.size());
    for (char ch : raw) {
        const unsigned char uch = static_cast<unsigned char>(ch);
        if (ch == '\r') {
            continue;
        }
        if (ch == '\n' || (uch >= 0x20 && uch <= 0x7E)) {
            normalized.push_back(ch);
        } else if (ch == '\t') {
            normalized.push_back(' ');
        } else {
            normalized.push_back('\n');
        }
    }

    static constexpr std::string_view kMarkerA = "As you reach the town";
    static constexpr std::string_view kMarkerB = "You're in town.";

    auto find_next_marker = [&](size_t from) -> size_t {
        const size_t pos_a = normalized.find(kMarkerA, from);
        const size_t pos_b = normalized.find(kMarkerB, from);
        return std::min(pos_a, pos_b);
    };

    std::vector<size_t> split_positions;
    size_t pos = find_next_marker(0);
    while (pos != std::string::npos) {
        split_positions.push_back(pos);
        pos = find_next_marker(pos + 1);
    }

    if (split_positions.empty()) {
        std::string cleaned = trim_and_clean(normalized);
        if (!cleaned.empty()) {
            milestones.push_back(std::move(cleaned));
        }
        return milestones;
    }

    if (split_positions.front() > 0) {
        std::string prefix = trim_and_clean(std::string_view(normalized).substr(0, split_positions.front()));
        if (!prefix.empty()) {
            milestones.push_back(std::move(prefix));
        }
    }

    for (size_t i = 0; i < split_positions.size(); ++i) {
        const size_t start = split_positions[i];
        const size_t end = (i + 1 < split_positions.size()) ? split_positions[i + 1] : normalized.size();
        std::string chunk = trim_and_clean(std::string_view(normalized).substr(start, end - start));
        if (!chunk.empty()) {
            milestones.push_back(std::move(chunk));
        }
    }

    return milestones;
}

} // namespace openmoraffs
