#pragma once

#include "openmoraffs/game/character.hpp"
#include "openmoraffs/game/monsters.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace openmoraffs {

struct StatusEffects {
    bool poisoned = false;
    bool diseased = false;
    int paralyzed_turns = 0;
    int blind_turns = 0;
    int invisible_turns = 0;
    int feather_turns = 0;
    int shield_bonus = 0;
    int body_armor_bonus = 0;
    int drained_levels = 0;
};

struct CombatOutcome {
    bool player_hit = false;
    int player_damage = 0;
    bool monster_defeated = false;
    int exp_gained = 0;
    int copper_loot = 0;
    int silver_loot = 0;
    int jewel_loot = 0;
    bool monster_hit = false;
    int monster_damage = 0;
    MonsterSpecial status_inflicted = MonsterSpecial::None;
    bool leveled_up = false;
    std::vector<std::string> log_lines;
};

class CombatResolver {
public:
    // Resolves a player's attack round against target, including Moraff's World
    // timing/fighting mechanics, Monk unarmed scaling, monster counterattack,
    // loot drops, XP gain (applied to player.exp), jewel loot (applied to
    // player.jewel_pieces), and automatic level-up checks.
    static CombatOutcome resolve_player_attack(
        Character& player,
        StatusEffects& status,
        MonsterInstance& target,
        int weapon_min_dmg,
        int weapon_max_dmg,
        int weapon_speed,
        int armor_ac,
        int armor_weight,
        uint32_t& rng_seed);

    // Resolves a single monster attack/special ability turn against the player.
    static CombatOutcome resolve_monster_turn(
        Character& player,
        StatusEffects& status,
        const MonsterInstance& attacker,
        int armor_ac,
        uint32_t& rng_seed);

    // Total cumulative experience required to advance from current_level to current_level + 1.
    static int exp_for_next_level(CharacterClass cls, int current_level);

    // Advances player.level by 1 and applies class/stat-based HP, SP, and stat gains.
    static void apply_level_up(Character& player, uint32_t& rng_seed);
};

} // namespace openmoraffs
