#include "openmoraffs/game/character.hpp"

#include <algorithm>
#include <random>

namespace openmoraffs {

const char* race_name(Race r) {
    switch (r) {
        case Race::Human:  return "HUMAN";
        case Race::Elf:    return "ELF";
        case Race::Dwarf:  return "DWARF";
        case Race::Hobbit: return "HOBBIT";
        case Race::Gnome:  return "GNOME";
        case Race::Ogre:   return "OGRE";
        case Race::Sprite: return "SPRITE";
        case Race::Imp:    return "IMP";
        default:           return "UNKNOWN";
    }
}

const char* class_name(CharacterClass c) {
    switch (c) {
        case CharacterClass::Fighter:   return "FIGHTER";
        case CharacterClass::Worshiper: return "WORSHIPER";
        case CharacterClass::Monk:      return "MONK";
        case CharacterClass::Wizard:    return "WIZARD";
        case CharacterClass::Priest:    return "PRIEST";
        case CharacterClass::Sage:      return "SAGE";
        case CharacterClass::Mage:      return "MAGE";
        default:                        return "UNKNOWN";
    }
}

// Authentic average racial stats from ROLL.TXT in Moraff's World (1991).
CharacterStats race_average_stats(Race r) {
    switch (r) {
        case Race::Human:  return {22, 22, 22, 22, 22, 22};
        case Race::Elf:    return {18, 23, 22, 19, 23, 21};
        case Race::Dwarf:  return {24, 17, 19, 25, 23, 18};
        case Race::Hobbit: return {19, 18, 18, 23, 26, 23};
        case Race::Gnome:  return {16, 24, 22, 19, 24, 21};
        case Race::Ogre:   return {27, 15, 16, 25, 17, 20};
        case Race::Sprite: return {14, 25, 19, 16, 25, 28};
        case Race::Imp:    return {14, 28, 26, 20, 17, 21};
        default:           return {20, 20, 20, 20, 20, 20};
    }
}

Character roll_character(Race race, CharacterClass char_class, uint32_t seed) {
    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> delta(-6, 6);

    const CharacterStats avg = race_average_stats(race);
    auto clamp_stat = [](int v) { return std::clamp(v, 6, 35); };

    Character ch;
    ch.race = race;
    ch.char_class = char_class;
    ch.name = std::string(race_name(race)) + "-" + class_name(char_class);
    ch.stats.str   = clamp_stat(avg.str + delta(rng));
    ch.stats.intel = clamp_stat(avg.intel + delta(rng));
    ch.stats.wiz   = clamp_stat(avg.wiz + delta(rng));
    ch.stats.con   = clamp_stat(avg.con + delta(rng));
    ch.stats.dex   = clamp_stat(avg.dex + delta(rng));
    ch.stats.luck  = clamp_stat(avg.luck + delta(rng));

    ch.level = 0;
    ch.exp = 0;
    ch.max_hp = std::max(15, ch.stats.con * 2 + (char_class == CharacterClass::Fighter ? 10 : 0));
    ch.hp = ch.max_hp;

    int sp_base = (ch.stats.intel + ch.stats.wiz) / 8;
    if (char_class == CharacterClass::Fighter) sp_base = std::max(1, sp_base / 3);
    if (char_class == CharacterClass::Wizard || char_class == CharacterClass::Worshiper) sp_base += 4;
    ch.max_sp = std::max(1, sp_base);
    ch.sp = ch.max_sp;
    return ch;
}

} // namespace openmoraffs
