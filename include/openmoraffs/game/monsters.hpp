#pragma once

#include "openmoraffs/core/types.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace openmoraffs {

enum class MonsterSpecial : uint32_t {
    None        = 0,
    Poison      = 1u << 0,
    Disease     = 1u << 1,
    LevelDrain  = 1u << 2,
    Paralyze    = 1u << 3,
    MagicAttack = 1u << 4,
    Steal       = 1u << 5,
    ShadowBoss  = 1u << 6,
};

constexpr MonsterSpecial operator|(MonsterSpecial a, MonsterSpecial b) {
    return static_cast<MonsterSpecial>(
        static_cast<uint32_t>(a) | static_cast<uint32_t>(b));
}

constexpr MonsterSpecial operator&(MonsterSpecial a, MonsterSpecial b) {
    return static_cast<MonsterSpecial>(
        static_cast<uint32_t>(a) & static_cast<uint32_t>(b));
}

constexpr MonsterSpecial& operator|=(MonsterSpecial& a, MonsterSpecial b) {
    a = a | b;
    return a;
}

constexpr bool has_special(MonsterSpecial flags, MonsterSpecial flag) {
    return (static_cast<uint32_t>(flags) & static_cast<uint32_t>(flag)) != 0;
}

struct MonsterTemplate {
    int id = 0;
    int section = 0; // 0..19
    std::string name;
    int level = 1;
    int max_hp = 10;
    int min_dmg = 1;
    int max_dmg = 4;
    int ac = 0;
    int exp_value = 10;
    int sprite_archive_idx = 0; // 0 = WORLD.PIC, 1..20 = UFMON1..20.PIC
    int sprite_idx = 2;
    MonsterSpecial specials = MonsterSpecial::None;
    std::string rating_text;
    std::string description;
};

struct MonsterInstance {
    int template_id = 0;
    std::string name;
    int level = 1;
    int hp = 10;
    int max_hp = 10;
    int min_dmg = 1;
    int max_dmg = 4;
    int ac = 0;
    int exp_value = 10;
    int sprite_archive_idx = 0;
    int sprite_idx = 2;
    MonsterSpecial specials = MonsterSpecial::None;
    int paralyzed_turns = 0;
    std::string rating_text;
    Direction dir = Direction::North;

    bool alive() const { return hp > 0; }
};

class MonsterDatabase {
public:
    // Populates classic Moraff's World monsters mapped to WORLD.PIC sprite indices 2..36.
    void load_world_defaults();

    // Populates classic Moraff's Revenge (1988) 22-monster roster.
    void load_revenge_defaults();

    // Parses Dungeons of the Unforgiven MD.BIN (20 sections x 1081 bytes, 29-byte name records)
    // and populates templates for all 20 sections mapped to UFMON1..20.PIC.
    bool load_unforgiven_md_bin(const std::filesystem::path& path);

    // Returns all monster templates belonging to the given section (0..19).
    std::vector<MonsterTemplate> section_info(int section) const;

    // Returns the flavor intro text for the given section (0..19), if loaded from MD.BIN.
    std::string section_intro(int section) const;

    // Spawns a monster instance scaled/selected for the given dungeon level and direction.
    MonsterInstance spawn_for_level(int dungeon_level, Direction dir, uint32_t seed) const;

    const std::vector<MonsterTemplate>& templates() const { return templates_; }
    const MonsterTemplate* find_by_id(int id) const;
    bool empty() const { return templates_.empty(); }
    std::size_t size() const { return templates_.size(); }

private:
    std::vector<MonsterTemplate> templates_;
    std::vector<std::string> section_intros_;
};

} // namespace openmoraffs
