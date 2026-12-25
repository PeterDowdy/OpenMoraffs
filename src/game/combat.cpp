#include "openmoraffs/game/combat.hpp"

#include <algorithm>
#include <cmath>

namespace openmoraffs {

namespace {

// Deterministic xorshift32 PRNG that advances rng_seed in place.
uint32_t next_u32(uint32_t& seed) {
    if (seed == 0) {
        seed = 0x9E3779B9u;
    }
    uint32_t x = seed;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    seed = x;
    return x;
}

int roll_range(uint32_t& seed, int lo, int hi) {
    if (hi <= lo) {
        return lo;
    }
    const uint32_t span = static_cast<uint32_t>(hi - lo + 1);
    return lo + static_cast<int>(next_u32(seed) % span);
}

int roll_percent(uint32_t& seed) {
    return roll_range(seed, 1, 100);
}

} // namespace

int CombatResolver::exp_for_next_level(CharacterClass cls, int current_level) {
    const int lvl = std::max(0, current_level);
    int base = 100;
    switch (cls) {
        case CharacterClass::Fighter:   base = 100; break;
        case CharacterClass::Worshiper: base = 115; break;
        case CharacterClass::Monk:      base = 125; break;
        case CharacterClass::Priest:    base = 120; break;
        case CharacterClass::Sage:      base = 130; break;
        case CharacterClass::Wizard:    base = 140; break;
        case CharacterClass::Mage:      base = 155; break;
        default:                        base = 120; break;
    }

    // Classic Moraff-style quadratic/exponential level progression.
    // Level 0->1: base, 1->2: ~2.5*base, scaling steadily upward.
    const double n = static_cast<double>(lvl + 1);
    const double required = static_cast<double>(base) * (n * n * 0.75 + n * 0.25);
    return std::max(base, static_cast<int>(std::llround(required)));
}

void CombatResolver::apply_level_up(Character& player, uint32_t& rng_seed) {
    player.level += 1;

    int hp_die = 6;
    int sp_die = 2;
    switch (player.char_class) {
        case CharacterClass::Fighter:
            hp_die = 10;
            sp_die = 1;
            break;
        case CharacterClass::Monk:
            hp_die = 8;
            sp_die = 2;
            break;
        case CharacterClass::Worshiper:
        case CharacterClass::Priest:
            hp_die = 7;
            sp_die = 4;
            break;
        case CharacterClass::Sage:
            hp_die = 6;
            sp_die = 4;
            break;
        case CharacterClass::Wizard:
            hp_die = 5;
            sp_die = 6;
            break;
        case CharacterClass::Mage:
            hp_die = 5;
            sp_die = 7;
            break;
        default:
            break;
    }

    const int con_bonus = std::max(0, (player.stats.con - 16) / 3);
    const int hp_gain = std::max(2, roll_range(rng_seed, 2, hp_die) + con_bonus);
    player.max_hp += hp_gain;
    player.hp = std::min(player.max_hp, player.hp + hp_gain);

    const int mind_bonus = std::max(0, (player.stats.intel + player.stats.wiz - 32) / 6);
    const int sp_gain = std::max(1, roll_range(rng_seed, 1, sp_die) + mind_bonus);
    player.max_sp += sp_gain;
    player.sp = std::min(player.max_sp, player.sp + sp_gain);

    // Occasional minor stat growth on level-up (capped at 35).
    if (roll_percent(rng_seed) <= 45) {
        const int stat_pick = roll_range(rng_seed, 0, 5);
        int* target_stat = &player.stats.str;
        switch (stat_pick) {
            case 0: target_stat = &player.stats.str;   break;
            case 1: target_stat = &player.stats.intel; break;
            case 2: target_stat = &player.stats.wiz;   break;
            case 3: target_stat = &player.stats.con;   break;
            case 4: target_stat = &player.stats.dex;   break;
            case 5: target_stat = &player.stats.luck;  break;
            default: break;
        }
        if (*target_stat < 35) {
            *target_stat += 1;
        }
    }
}

CombatOutcome CombatResolver::resolve_monster_turn(
    Character& player,
    StatusEffects& status,
    const MonsterInstance& attacker,
    int armor_ac,
    uint32_t& rng_seed) {
    CombatOutcome outcome;

    if (!attacker.alive()) {
        return outcome;
    }

    if (attacker.paralyzed_turns > 0) {
        outcome.log_lines.push_back(attacker.name + " IS PARALYZED AND CANNOT ATTACK!");
        return outcome;
    }

    // Effective player defense from armor, active buffs, dexterity, and invisibility.
    const int dex_evade = std::max(0, (player.stats.dex - 18) / 2);
    const int invis_bonus = (status.invisible_turns > 0) ? 8 : 0;
    const int effective_ac = armor_ac + status.shield_bonus + status.body_armor_bonus + dex_evade + invis_bonus;

    const int hit_chance = std::clamp(
        52 + attacker.level * 4 - effective_ac * 3 - (player.stats.luck - 20) / 2,
        8,
        92);

    if (roll_percent(rng_seed) <= hit_chance) {
        outcome.monster_hit = true;
        int raw_dmg = roll_range(rng_seed, std::max(1, attacker.min_dmg), std::max(1, attacker.max_dmg));

        // ShadowBoss monsters strike harder.
        if (has_special(attacker.specials, MonsterSpecial::ShadowBoss)) {
            raw_dmg += std::max(2, attacker.level / 3);
        }

        // Armor & body armor mitigate physical damage; MagicAttack partially bypasses armor.
        const int mitigation = has_special(attacker.specials, MonsterSpecial::MagicAttack)
            ? std::max(0, (armor_ac + status.body_armor_bonus) / 4)
            : std::max(0, (armor_ac + status.body_armor_bonus) / 2);

        outcome.monster_damage = std::max(1, raw_dmg - mitigation);
        player.hp = std::max(0, player.hp - outcome.monster_damage);

        outcome.log_lines.push_back(
            attacker.name + " HITS YOU FOR " + std::to_string(outcome.monster_damage) + " DAMAGE!");

        // Special monster abilities on hit.
        const int resist_bonus = std::max(0, (player.stats.con + player.stats.luck - 36) / 2);

        if (has_special(attacker.specials, MonsterSpecial::Poison) && !status.poisoned) {
            if (roll_percent(rng_seed) <= std::max(10, 30 - resist_bonus)) {
                status.poisoned = true;
                outcome.status_inflicted |= MonsterSpecial::Poison;
                outcome.log_lines.push_back("YOU HAVE BEEN POISONED!");
            }
        }
        if (has_special(attacker.specials, MonsterSpecial::Disease) && !status.diseased) {
            if (roll_percent(rng_seed) <= std::max(8, 25 - resist_bonus)) {
                status.diseased = true;
                outcome.status_inflicted |= MonsterSpecial::Disease;
                outcome.log_lines.push_back("YOU HAVE CONTRACTED A DISEASE!");
            }
        }
        if (has_special(attacker.specials, MonsterSpecial::Paralyze)) {
            if (roll_percent(rng_seed) <= std::max(8, 22 - resist_bonus)) {
                const int turns = roll_range(rng_seed, 1, 2);
                status.paralyzed_turns += turns;
                outcome.status_inflicted |= MonsterSpecial::Paralyze;
                outcome.log_lines.push_back("YOU ARE PARALYZED!");
            }
        }
        if (has_special(attacker.specials, MonsterSpecial::LevelDrain)) {
            if (player.level > 0 && roll_percent(rng_seed) <= std::max(5, 18 - resist_bonus)) {
                player.level -= 1;
                status.drained_levels += 1;
                player.max_hp = std::max(10, player.max_hp - 6);
                player.hp = std::min(player.hp, player.max_hp);
                outcome.status_inflicted |= MonsterSpecial::LevelDrain;
                outcome.log_lines.push_back("YOU FEEL YOUR EXPERIENCE DRAINED!");
            }
        }
        if (has_special(attacker.specials, MonsterSpecial::Steal) && player.jewel_pieces > 0) {
            if (roll_percent(rng_seed) <= std::max(10, 28 - resist_bonus)) {
                const int stolen = std::min(player.jewel_pieces, roll_range(rng_seed, 1, std::max(1, attacker.level)));
                player.jewel_pieces -= stolen;
                outcome.status_inflicted |= MonsterSpecial::Steal;
                outcome.log_lines.push_back(
                    attacker.name + " STOLE " + std::to_string(stolen) + " JEWEL PIECES!");
            }
        }
        if (has_special(attacker.specials, MonsterSpecial::MagicAttack)) {
            if (roll_percent(rng_seed) <= 35) {
                const int bolt_dmg = roll_range(rng_seed, 1, std::max(2, attacker.level));
                player.hp = std::max(0, player.hp - bolt_dmg);
                outcome.monster_damage += bolt_dmg;
                outcome.status_inflicted |= MonsterSpecial::MagicAttack;
                outcome.log_lines.push_back(
                    attacker.name + " BLASTS YOU WITH MAGIC FOR " + std::to_string(bolt_dmg) + " EXTRA DAMAGE!");
            }
        }
    } else {
        outcome.log_lines.push_back(attacker.name + " MISSES YOU!");
    }

    return outcome;
}

CombatOutcome CombatResolver::resolve_player_attack(
    Character& player,
    StatusEffects& status,
    MonsterInstance& target,
    int weapon_min_dmg,
    int weapon_max_dmg,
    int weapon_speed,
    int armor_ac,
    int armor_weight,
    uint32_t& rng_seed) {
    CombatOutcome outcome;

    if (!target.alive()) {
        outcome.monster_defeated = true;
        outcome.log_lines.push_back(target.name + " IS ALREADY DEFEATED.");
        return outcome;
    }

    // Handle player paralysis.
    if (status.paralyzed_turns > 0) {
        status.paralyzed_turns -= 1;
        outcome.log_lines.push_back("YOU ARE PARALYZED AND CANNOT STRIKE!");
    } else {
        const bool is_monk = (player.char_class == CharacterClass::Monk);
        const bool unarmed = (weapon_max_dmg <= 3);

        // Moraff's World timing/fighting model:
        // Faster weapon_speed and higher DEX/STR/Level improve hit chance;
        // heavy armor_weight and blindness penalize accuracy.
        const int str_bonus = (player.stats.str - 18) / 2;
        const int dex_bonus = (player.stats.dex - 18) / 2;
        const int luck_bonus = (player.stats.luck - 20) / 3;
        const int class_hit_bonus = (player.char_class == CharacterClass::Fighter) ? 10
                                  : (is_monk ? 8 + player.level : 0);
        const int speed_factor = std::clamp(weapon_speed, 1, 15) * 2;
        const int weight_penalty = std::max(0, armor_weight - player.stats.str / 2);
        const int blind_penalty = (status.blind_turns > 0) ? 25 : 0;

        const int hit_chance = std::clamp(
            55 + player.level * 3 + str_bonus * 2 + dex_bonus * 2 + luck_bonus
                + class_hit_bonus + speed_factor - weight_penalty - blind_penalty
                - target.ac * 3 - target.level * 2,
            10,
            95);

        if (roll_percent(rng_seed) <= hit_chance) {
            outcome.player_hit = true;

            int eff_min = std::max(1, weapon_min_dmg);
            int eff_max = std::max(eff_min, weapon_max_dmg);

            // Monk unarmed martial arts scaling.
            if (is_monk && unarmed) {
                eff_min = 2 + player.level;
                eff_max = 5 + player.level * 3;
            }

            int dmg = roll_range(rng_seed, eff_min, eff_max);
            dmg += std::max(0, (player.stats.str - 16) / 3);
            if (player.char_class == CharacterClass::Fighter) {
                dmg += 1 + player.level / 2;
            }

            // Critical strike based on DEX + LUCK.
            const int crit_chance = std::clamp(
                4 + (player.stats.dex + player.stats.luck - 40) / 3,
                2,
                25);
            const bool is_crit = (roll_percent(rng_seed) <= crit_chance);
            if (is_crit) {
                dmg = (dmg * 3) / 2 + 1;
            }

            outcome.player_damage = std::max(1, dmg);
            target.hp = std::max(0, target.hp - outcome.player_damage);

            if (is_crit) {
                outcome.log_lines.push_back(
                    "CRITICAL HIT! YOU STRIKE " + target.name + " FOR " +
                    std::to_string(outcome.player_damage) + " DAMAGE!");
            } else {
                outcome.log_lines.push_back(
                    "YOU HIT " + target.name + " FOR " +
                    std::to_string(outcome.player_damage) + " DAMAGE!");
            }
        } else {
            outcome.log_lines.push_back("YOU MISS " + target.name + "!");
        }
    }

    // Check monster defeat, loot, XP, and level-up.
    if (!target.alive()) {
        outcome.monster_defeated = true;
        outcome.exp_gained = std::max(1, target.exp_value);
        player.exp += outcome.exp_gained;

        const int luck_mult = std::max(1, player.stats.luck / 10);
        outcome.copper_loot = roll_range(rng_seed, 5, 25 + target.level * 12) * luck_mult / 2;
        if (target.level >= 2 && roll_percent(rng_seed) <= 65) {
            outcome.silver_loot = roll_range(rng_seed, 1, 3 + target.level * 2);
        }
        if (target.level >= 4 && roll_percent(rng_seed) <= 40 + target.level * 2) {
            outcome.jewel_loot = roll_range(rng_seed, 1, std::max(1, target.level / 2));
            player.jewel_pieces += outcome.jewel_loot;
        }

        outcome.log_lines.push_back(
            target.name + " IS DEFEATED! GAINED " + std::to_string(outcome.exp_gained) + " EXP.");

        while (player.exp >= exp_for_next_level(player.char_class, player.level)) {
            apply_level_up(player, rng_seed);
            outcome.leveled_up = true;
            outcome.log_lines.push_back(
                "LEVEL UP! YOU ARE NOW LEVEL " + std::to_string(player.level) + "!");
        }
    } else {
        // Monster counterattack (or decrement monster paralysis).
        if (target.paralyzed_turns > 0) {
            target.paralyzed_turns -= 1;
            outcome.log_lines.push_back(target.name + " IS PARALYZED AND CANNOT COUNTERATTACK!");
        } else {
            CombatOutcome counter = resolve_monster_turn(player, status, target, armor_ac, rng_seed);
            outcome.monster_hit = counter.monster_hit;
            outcome.monster_damage = counter.monster_damage;
            outcome.status_inflicted = counter.status_inflicted;
            for (auto& line : counter.log_lines) {
                outcome.log_lines.push_back(std::move(line));
            }
        }
    }

    // Ongoing poison/disease damage tick.
    if (player.hp > 0 && status.poisoned) {
        const int poison_dmg = std::max(1, player.max_hp / 25);
        player.hp = std::max(0, player.hp - poison_dmg);
        outcome.log_lines.push_back(
            "POISON SAPPETH " + std::to_string(poison_dmg) + " HP!");
    }
    if (player.hp > 0 && status.diseased && roll_percent(rng_seed) <= 35) {
        const int disease_dmg = 1;
        player.hp = std::max(0, player.hp - disease_dmg);
        outcome.log_lines.push_back("DISEASE WEAKENS YOU FOR 1 HP!");
    }

    // Tick down temporary turn-based buffs/debuffs.
    if (status.blind_turns > 0)     --status.blind_turns;
    if (status.invisible_turns > 0) --status.invisible_turns;
    if (status.feather_turns > 0)   --status.feather_turns;

    return outcome;
}

} // namespace openmoraffs
