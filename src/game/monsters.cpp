#include "openmoraffs/game/monsters.hpp"
#include "openmoraffs/game/revenge_data.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <random>

namespace openmoraffs {

namespace {

constexpr std::size_t kMdSectionCount = 20;
constexpr std::size_t kMdSectionBytes = 1081;
constexpr std::size_t kMdMonstersPerSection = 5;
constexpr std::size_t kMdNameRecordBytes = 29;
constexpr std::size_t kMdNameFieldBytes = 19;
constexpr std::size_t kMdTextOffset = kMdMonstersPerSection * kMdNameRecordBytes; // 0x091 = 145
constexpr std::size_t kMdTextBlockCount = 6;
constexpr std::size_t kMdTextBlockBytes = 156;

std::string rating_for_level(int level, MonsterSpecial specials) {
    if (has_special(specials, MonsterSpecial::ShadowBoss)) {
        return "TERRIFYING SHADOW BOSS!";
    }
    if (level <= 2) {
        return "A WEAKLING CREATURE";
    }
    if (level <= 5) {
        return "THIS IS AN AVERAGE JOE (JILL)";
    }
    if (level <= 9) {
        return "A TOUGH ADVERSARY";
    }
    if (level <= 14) {
        return "DANGEROUS FOE";
    }
    if (level <= 20) {
        return "VERY DEADLY MONSTER!";
    }
    return "EXTREME PERIL! APPROACH WITH CARE!";
}

std::string decode_name_record(const uint8_t* data, std::size_t len) {
    if (len == 0) {
        return {};
    }

    // Check if byte 0 is a Turbo Pascal / QuickBASIC length prefix (1..len-1).
    std::size_t start = 0;
    std::size_t end = len;
    if (data[0] >= 3 && data[0] < len) {
        bool pascal_valid = true;
        for (std::size_t i = 1; i <= data[0]; ++i) {
            unsigned char c = data[i];
            if (c < 0x20 || c > 0x7E) {
                pascal_valid = false;
                break;
            }
        }
        if (pascal_valid) {
            start = 1;
            end = static_cast<std::size_t>(data[0]) + 1;
        }
    }

    std::string out;
    out.reserve(end - start);
    for (std::size_t i = start; i < end; ++i) {
        unsigned char c = data[i];
        if (c == 0) {
            break;
        }
        if (c >= 0x20 && c <= 0x7E) {
            out.push_back(static_cast<char>(c));
        } else {
            // Non-printable byte terminates or invalidates the name field.
            break;
        }
    }

    // Trim leading and trailing whitespace.
    auto not_space = [](unsigned char c) { return !std::isspace(c); };
    auto first = std::find_if(out.begin(), out.end(), not_space);
    if (first == out.end()) {
        return {};
    }
    auto last = std::find_if(out.rbegin(), out.rend(), not_space).base();
    std::string trimmed(first, last);

    // Require at least 2 characters and at least 2 alphabetic characters to count as a monster name.
    int alpha_count = 0;
    for (unsigned char c : trimmed) {
        if (std::isalpha(c)) {
            ++alpha_count;
        }
    }
    if (trimmed.size() < 2 || alpha_count < 2) {
        return {};
    }
    return trimmed;
}

std::string decode_flavor_text(const uint8_t* data, std::size_t len) {
    std::string out;
    out.reserve(len);
    bool prev_space = true;
    for (std::size_t i = 0; i < len; ++i) {
        const unsigned char c = data[i];
        if (c == 0) {
            break;
        }
        if (c == '\r' || c == '\n' || c == '\t' || c == ' ') {
            if (!prev_space) {
                out.push_back(' ');
                prev_space = true;
            }
        } else if (c >= 0x21 && c <= 0x7E) {
            out.push_back(static_cast<char>(c));
            prev_space = false;
        }
    }
    while (!out.empty() && out.back() == ' ') {
        out.pop_back();
    }
    return out;
}

MonsterSpecial specials_for_section(int section, int slot) {
    MonsterSpecial s = MonsterSpecial::None;
    if (section >= 2 && (slot % 4 == 1)) {
        s |= MonsterSpecial::Poison;
    }
    if (section >= 4 && (slot % 5 == 2)) {
        s |= MonsterSpecial::Disease;
    }
    if (section >= 6 && (slot % 4 == 3)) {
        s |= MonsterSpecial::Steal;
    }
    if (section >= 8 && (slot % 3 == 2)) {
        s |= MonsterSpecial::Paralyze;
    }
    if (section >= 10 && (slot % 2 == 1)) {
        s |= MonsterSpecial::MagicAttack;
    }
    if (section >= 14 && (slot % 3 == 0)) {
        s |= MonsterSpecial::LevelDrain;
    }
    if (section >= 18 && slot == 0) {
        s |= MonsterSpecial::ShadowBoss;
    }
    return s;
}

} // namespace

void MonsterDatabase::load_world_defaults() {
    templates_.clear();
    section_intros_.clear();
    templates_.reserve(35);

    struct WorldEntry {
        int sprite_idx;
        const char* name;
        int level;
        int max_hp;
        int min_dmg;
        int max_dmg;
        int ac;
        int exp_value;
        MonsterSpecial specials;
        const char* rating;
    };

    // Classic Moraff's World (1991) monster roster mapped to WORLD.PIC sprite indices 2..36.
    static constexpr WorldEntry kWorldRoster[] = {
        { 2, "GIANT RAT",            1,   8,  1,  3,  0,   12, MonsterSpecial::Disease,      "A WEAKLING CREATURE" },
        { 3, "GOBLIN",               1,  12,  1,  4,  1,   18, MonsterSpecial::None,         "THIS IS AN AVERAGE JOE (JILL)" },
        { 4, "KOBOLD",               1,  14,  1,  5,  1,   22, MonsterSpecial::Steal,        "A SNEAKY LITTLE PEST" },
        { 5, "SKELETON",             2,  18,  2,  5,  2,   30, MonsterSpecial::None,         "THIS IS AN AVERAGE JOE (JILL)" },
        { 6, "GIANT SPIDER",         2,  16,  2,  6,  2,   38, MonsterSpecial::Poison,       "WATCH OUT FOR ITS VENOM" },
        { 7, "ORC",                  3,  24,  2,  7,  3,   48, MonsterSpecial::None,         "THIS IS AN AVERAGE JOE (JILL)" },
        { 8, "ZOMBIE",               3,  28,  2,  6,  2,   52, MonsterSpecial::Disease,      "SLOW BUT INFECTIOUS" },
        { 9, "WALKING SWORD",        4,  26,  3,  9,  5,   70, MonsterSpecial::None,         "SHARP AND RELENTLESS" },
        {10, "VIKING DWARF",         4,  34,  3,  9,  4,   82, MonsterSpecial::None,         "A STOUT WARRIOR" },
        {11, "GHOUL",                5,  32,  3,  8,  4,   95, MonsterSpecial::Paralyze,     "ITS TOUCH CAN PARALYZE" },
        {12, "BANDIT",               5,  36,  3, 10,  4,  105, MonsterSpecial::Steal,        "GUARDS YOUR POCKETS!" },
        {13, "WEREWOLF",             6,  45,  4, 12,  5,  140, MonsterSpecial::Disease,      "A TOUGH ADVERSARY" },
        {14, "OGRE",                 6,  54,  5, 13,  4,  155, MonsterSpecial::None,         "HUGE AND BRUTAL" },
        {15, "GARGOYLE",             7,  58,  5, 14,  7,  190, MonsterSpecial::None,         "STONE-HARD HIDE" },
        {16, "DARK ELF",             8,  52,  5, 14,  6,  220, MonsterSpecial::MagicAttack,  "DANGEROUS FOE" },
        {17, "TROLL",                8,  72,  6, 16,  5,  250, MonsterSpecial::None,         "DANGEROUS FOE" },
        {18, "WRAITH",               9,  60,  5, 15,  7,  295, MonsterSpecial::LevelDrain,   "DRAINS YOUR LIFE FORCE!" },
        {19, "MINOTAUR",            10,  85,  7, 18,  7,  340, MonsterSpecial::None,         "DANGEROUS FOE" },
        {20, "BASILISK",            10,  78,  6, 17,  8,  380, MonsterSpecial::Paralyze,     "DEADLY GAZE" },
        {21, "EVIL WIZARD",         11,  68,  7, 20,  6,  430, MonsterSpecial::MagicAttack,  "DANGEROUS FOE" },
        {22, "WYVERN",              12,  96,  8, 22,  8,  500, MonsterSpecial::Poison,       "DANGEROUS FOE" },
        {23, "MUMMY",               12, 104,  8, 20,  7,  540, MonsterSpecial::Disease,      "ANCIENT AND CURSED" },
        {24, "STONE GOLEM",         13, 125,  9, 24, 11,  620, MonsterSpecial::None,         "NEARLY IMPENETRABLE" },
        {25, "VAMPIRE",             14, 110,  9, 24, 10,  720, MonsterSpecial::LevelDrain,   "DANGEROUS FOE" },
        {26, "HYDRA",               15, 140, 10, 26, 10,  840, MonsterSpecial::Poison,       "VERY DEADLY MONSTER!" },
        {27, "FIRE GIANT",          16, 160, 12, 30, 11,  980, MonsterSpecial::None,         "VERY DEADLY MONSTER!" },
        {28, "LICH",                17, 135, 11, 32, 12, 1150, MonsterSpecial::MagicAttack | MonsterSpecial::LevelDrain, "VERY DEADLY MONSTER!" },
        {29, "DEMON",               18, 175, 13, 34, 13, 1350, MonsterSpecial::MagicAttack,  "VERY DEADLY MONSTER!" },
        {30, "SHADOW DRAGONFLY",    19, 165, 13, 35, 14, 1600, MonsterSpecial::Poison | MonsterSpecial::Paralyze, "VERY DEADLY MONSTER!" },
        {31, "IRON GOLEM",          20, 210, 15, 38, 16, 1850, MonsterSpecial::None,         "VERY DEADLY MONSTER!" },
        {32, "SHADOW MINI-DRAGON",  22, 240, 16, 42, 16, 2300, MonsterSpecial::MagicAttack | MonsterSpecial::ShadowBoss, "TERRIFYING SHADOW BOSS!" },
        {33, "ANCIENT WYRM",        24, 285, 18, 48, 18, 2900, MonsterSpecial::MagicAttack,  "EXTREME PERIL! APPROACH WITH CARE!" },
        {34, "CHAOS LORD",          26, 320, 20, 52, 19, 3600, MonsterSpecial::MagicAttack | MonsterSpecial::LevelDrain, "EXTREME PERIL! APPROACH WITH CARE!" },
        {35, "SHADOW KNIGHT",       28, 360, 22, 58, 21, 4500, MonsterSpecial::Paralyze | MonsterSpecial::ShadowBoss, "TERRIFYING SHADOW BOSS!" },
        {36, "SHADOW DRAGON",       30, 440, 26, 68, 23, 6000, MonsterSpecial::MagicAttack | MonsterSpecial::LevelDrain | MonsterSpecial::ShadowBoss, "TERRIFYING SHADOW BOSS!" },
    };

    int next_id = 1;
    for (const auto& entry : kWorldRoster) {
        MonsterTemplate tmpl;
        tmpl.id = next_id++;
        tmpl.section = std::clamp((entry.level - 1) / 2, 0, 19);
        tmpl.name = entry.name;
        tmpl.level = entry.level;
        tmpl.max_hp = entry.max_hp;
        tmpl.min_dmg = entry.min_dmg;
        tmpl.max_dmg = entry.max_dmg;
        tmpl.ac = entry.ac;
        tmpl.exp_value = entry.exp_value;
        tmpl.sprite_archive_idx = 0; // WORLD.PIC
        tmpl.sprite_idx = entry.sprite_idx;
        tmpl.specials = entry.specials;
        tmpl.rating_text = entry.rating;
        templates_.push_back(std::move(tmpl));
    }
}

void MonsterDatabase::load_revenge_defaults() {
    templates_.clear();
    section_intros_.clear();
    populate_revenge_monsters(templates_);
}

bool MonsterDatabase::load_unforgiven_md_bin(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return false;
    }

    std::vector<uint8_t> data(
        (std::istreambuf_iterator<char>(in)),
        std::istreambuf_iterator<char>());

    if (data.size() < kMdSectionBytes) {
        return false;
    }

    const std::size_t available_sections =
        std::min(kMdSectionCount, data.size() / kMdSectionBytes);

    templates_.clear();
    section_intros_.assign(available_sections, {});
    int next_id = 1;

    for (std::size_t sec = 0; sec < available_sections; ++sec) {
        const std::size_t sec_offset = sec * kMdSectionBytes;
        const int sec_i = static_cast<int>(sec);

        // Flavor text block 0 at +0x091 is the section intro.
        section_intros_[sec] = decode_flavor_text(
            &data[sec_offset + kMdTextOffset],
            kMdTextBlockBytes);

        int added_in_section = 0;

        for (std::size_t slot = 0; slot < kMdMonstersPerSection; ++slot) {
            const std::size_t rec_offset = sec_offset + slot * kMdNameRecordBytes;
            const uint8_t* rec = &data[rec_offset];

            std::string name = decode_name_record(rec, kMdNameFieldBytes);
            if (name.empty()) {
                continue;
            }

            // Metadata bytes at +0x13..+0x1A:
            //   meta[0] (+0x13): sprite slot
            //   meta[2] (+0x15): level drain
            //   meta[3] (+0x16): stat drain
            //   meta[4] (+0x17): breath (1=fire, 2=water)
            //   meta[5] (+0x18): 100=ShadowBoss, 1=Poison, 2=Disease
            //   meta[6] (+0x19): combat tier
            //   meta[7] (+0x1A): secondary
            const uint8_t* meta = rec + kMdNameFieldBytes;
            const int sprite_slot = static_cast<int>(meta[0]);
            const int level_drain = static_cast<int>(meta[2]);
            const int stat_drain  = static_cast<int>(meta[3]);
            const int breath      = static_cast<int>(meta[4]);
            const int special_tag = static_cast<int>(meta[5]);
            const int combat_tier = static_cast<int>(meta[6]);
            const int secondary   = static_cast<int>(meta[7]);

            MonsterSpecial specials = MonsterSpecial::None;
            if (level_drain > 0) {
                specials |= MonsterSpecial::LevelDrain;
            }
            if (stat_drain > 0) {
                specials |= MonsterSpecial::Paralyze;
            }
            if (breath == 1 || breath == 2) {
                specials |= MonsterSpecial::MagicAttack;
            }
            if (special_tag == 100) {
                specials |= MonsterSpecial::ShadowBoss;
            } else if (special_tag == 1) {
                specials |= MonsterSpecial::Poison;
            } else if (special_tag == 2) {
                specials |= MonsterSpecial::Disease;
            }

            const int slot_i = static_cast<int>(slot);
            const int clamped_tier = std::min(combat_tier, 40);
            const int base_level = std::max(1, sec_i * 2 + 1 + (slot_i / 2) + (clamped_tier / 4));
            const bool is_boss = has_special(specials, MonsterSpecial::ShadowBoss);

            int max_hp = 12 + base_level * 9 + clamped_tier * 6 + secondary * 2;
            int min_dmg = std::max(1, base_level / 2 + clamped_tier / 3 + 1);
            int max_dmg = std::max(min_dmg + 2, base_level * 2 + clamped_tier + secondary / 2 + 3);
            int ac = std::max(0, base_level / 2 + secondary / 3 + clamped_tier / 5);
            int exp_value = 18 * base_level + base_level * base_level * 3 +
                            clamped_tier * 15 + secondary * 5;

            if (breath == 1 || breath == 2) {
                exp_value += 25 * base_level;
            }
            if (level_drain > 0 || stat_drain > 0) {
                exp_value += 20 * base_level;
            }
            if (is_boss) {
                max_hp = max_hp * 3 / 2;
                max_dmg = max_dmg * 4 / 3;
                ac += 3;
                exp_value *= 2;
            }

            // Flavor text blocks 1..5 correspond to monsters 0..4.
            const std::size_t desc_offset =
                sec_offset + kMdTextOffset + (slot + 1) * kMdTextBlockBytes;

            MonsterTemplate tmpl;
            tmpl.id = next_id++;
            tmpl.section = sec_i;
            tmpl.name = std::move(name);
            tmpl.level = base_level;
            tmpl.max_hp = max_hp;
            tmpl.min_dmg = min_dmg;
            tmpl.max_dmg = max_dmg;
            tmpl.ac = ac;
            tmpl.exp_value = exp_value;
            tmpl.sprite_archive_idx = sec_i + 1; // UFMON1.PIC .. UFMON20.PIC
            tmpl.sprite_idx = sprite_slot;
            tmpl.specials = specials;
            tmpl.rating_text = rating_for_level(base_level, specials);
            tmpl.description = decode_flavor_text(&data[desc_offset], kMdTextBlockBytes);
            templates_.push_back(std::move(tmpl));
            ++added_in_section;
        }

        // Ensure every section has at least one entry even if binary records are sparse.
        if (added_in_section == 0) {
            const int base_level = sec_i * 2 + 1;
            const MonsterSpecial specials = specials_for_section(sec_i, 0);

            MonsterTemplate tmpl;
            tmpl.id = next_id++;
            tmpl.section = sec_i;
            tmpl.name = "UNFORGIVEN FOE " + std::to_string(sec_i + 1);
            tmpl.level = base_level;
            tmpl.max_hp = 12 + base_level * 9;
            tmpl.min_dmg = std::max(1, base_level / 2 + 1);
            tmpl.max_dmg = std::max(tmpl.min_dmg + 2, base_level * 2 + 3);
            tmpl.ac = std::max(0, base_level / 2);
            tmpl.exp_value = 18 * base_level + base_level * base_level * 3;
            tmpl.sprite_archive_idx = sec_i + 1;
            tmpl.sprite_idx = 0;
            tmpl.specials = specials;
            tmpl.rating_text = rating_for_level(base_level, specials);
            templates_.push_back(std::move(tmpl));
        }
    }

    return !templates_.empty();
}

std::vector<MonsterTemplate> MonsterDatabase::section_info(int section) const {
    std::vector<MonsterTemplate> result;
    for (const auto& tmpl : templates_) {
        if (tmpl.section == section) {
            result.push_back(tmpl);
        }
    }
    return result;
}

std::string MonsterDatabase::section_intro(int section) const {
    if (section < 0 || static_cast<std::size_t>(section) >= section_intros_.size()) {
        return {};
    }
    return section_intros_[static_cast<std::size_t>(section)];
}

MonsterInstance MonsterDatabase::spawn_for_level(
    int dungeon_level,
    Direction dir,
    uint32_t seed) const {
    const int target_level = std::max(1, dungeon_level);

    if (templates_.empty()) {
        MonsterInstance fallback;
        fallback.template_id = 0;
        fallback.name = "GOBLIN";
        fallback.level = target_level;
        fallback.max_hp = 10 + target_level * 6;
        fallback.hp = fallback.max_hp;
        fallback.min_dmg = std::max(1, target_level / 2);
        fallback.max_dmg = target_level * 2 + 2;
        fallback.ac = target_level / 2;
        fallback.exp_value = target_level * 20;
        fallback.sprite_archive_idx = 0;
        fallback.sprite_idx = 3;
        fallback.specials = MonsterSpecial::None;
        fallback.paralyzed_turns = 0;
        fallback.rating_text = "THIS IS AN AVERAGE JOE (JILL)";
        fallback.dir = dir;
        return fallback;
    }

    std::vector<const MonsterTemplate*> candidates;
    for (int radius = 2; radius <= 30 && candidates.empty(); radius += 3) {
        for (const auto& tmpl : templates_) {
            if (tmpl.level >= target_level - radius && tmpl.level <= target_level + radius) {
                candidates.push_back(&tmpl);
            }
        }
    }
    if (candidates.empty()) {
        for (const auto& tmpl : templates_) {
            candidates.push_back(&tmpl);
        }
    }

    std::mt19937 rng(seed);
    std::uniform_int_distribution<std::size_t> pick(0, candidates.size() - 1);
    const MonsterTemplate& chosen = *candidates[pick(rng)];

    // Slight +/- 15% HP variance for organic encounters.
    const int hp_spread = std::max(1, chosen.max_hp * 15 / 100);
    std::uniform_int_distribution<int> hp_delta(-hp_spread, hp_spread);
    const int rolled_hp = std::max(1, chosen.max_hp + hp_delta(rng));

    MonsterInstance inst;
    inst.template_id = chosen.id;
    inst.name = chosen.name;
    inst.level = chosen.level;
    inst.hp = rolled_hp;
    inst.max_hp = rolled_hp;
    inst.min_dmg = chosen.min_dmg;
    inst.max_dmg = chosen.max_dmg;
    inst.ac = chosen.ac;
    inst.exp_value = chosen.exp_value;
    inst.sprite_archive_idx = chosen.sprite_archive_idx;
    inst.sprite_idx = chosen.sprite_idx;
    inst.specials = chosen.specials;
    inst.paralyzed_turns = 0;
    inst.rating_text = chosen.rating_text;
    inst.dir = dir;
    return inst;
}

const MonsterTemplate* MonsterDatabase::find_by_id(int id) const {
    for (const auto& tmpl : templates_) {
        if (tmpl.id == id) {
            return &tmpl;
        }
    }
    return nullptr;
}

} // namespace openmoraffs
