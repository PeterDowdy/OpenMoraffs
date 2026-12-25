#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace openmoraffs {

enum class Race : uint8_t {
    Human = 0,
    Elf,
    Dwarf,
    Hobbit,
    Gnome,
    Ogre,
    Sprite,
    Imp,
    Count
};

enum class CharacterClass : uint8_t {
    Fighter = 0,
    Worshiper,
    Monk,
    Wizard,
    Priest,
    Sage,
    Mage,
    Count
};

struct CharacterStats {
    int str = 20;
    int intel = 20;
    int wiz = 20;
    int con = 20;
    int dex = 20;
    int luck = 20;
};

struct Character {
    std::string name = "HERO";
    Race race = Race::Ogre;
    CharacterClass char_class = CharacterClass::Fighter;
    CharacterStats stats;

    int level = 0;
    int exp = 0;
    int hp = 40;
    int max_hp = 40;
    int sp = 6;
    int max_sp = 6;
    int jewel_pieces = 0;
};

const char* race_name(Race r);
const char* class_name(CharacterClass c);
CharacterStats race_average_stats(Race r);
Character roll_character(Race race, CharacterClass char_class, uint32_t seed);

} // namespace openmoraffs
