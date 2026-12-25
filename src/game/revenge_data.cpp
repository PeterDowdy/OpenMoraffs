#include "openmoraffs/game/revenge_data.hpp"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <sstream>
#include <system_error>

namespace openmoraffs {

namespace {

constexpr unsigned char kDosEof = 0x1A;

std::string rating_for_revenge_monster(int level, MonsterSpecial specials) {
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

std::string sanitize_field(const std::string& input) {
    std::string out;
    out.reserve(input.size());
    for (char c : input) {
        if (c == '\t' || c == '\r' || c == '\n' || c == '|') {
            out.push_back(' ');
        } else {
            out.push_back(c);
        }
    }
    return out;
}

bool parse_int_field(const std::string& s, int& out) {
    if (s.empty()) {
        return false;
    }
    const char* first = s.data();
    const char* last = first + s.size();
    int value = 0;
    const auto [ptr, ec] = std::from_chars(first, last, value);
    if (ec != std::errc{} || ptr != last) {
        return false;
    }
    out = value;
    return true;
}

bool high_score_better(const RevengeHighScore& a, const RevengeHighScore& b) {
    if (a.exp != b.exp) {
        return a.exp > b.exp;
    }
    if (a.level != b.level) {
        return a.level > b.level;
    }
    if (a.deepest_floor != b.deepest_floor) {
        return a.deepest_floor > b.deepest_floor;
    }
    return a.name < b.name;
}

std::string strip_dos_line_endings(std::string line) {
    while (!line.empty() &&
           (line.back() == '\r' || line.back() == '\n' ||
            static_cast<unsigned char>(line.back()) == kDosEof)) {
        line.pop_back();
    }
    return line;
}

} // namespace

void populate_revenge_monsters(std::vector<MonsterTemplate>& out) {
    out.clear();

    struct RevengeMonsterRow {
        int id;
        const char* name;
        int level;
        int max_hp;
        int min_dmg;
        int max_dmg;
        int ac;
        int exp_value;
        MonsterSpecial specials;
        const char* description;
    };

    // Authentic 22-monster Moraff's Revenge (1988) roster, indices 1..22 matching 3.NUM / 5.NUM.
    static constexpr RevengeMonsterRow kRoster[22] = {
        {1,  "Kobold",       1,    8,  1,  4,  0,    12, MonsterSpecial::None,
         "A scrawny, yapping tunnel-dweller armed with a rusted dagger."},
        {2,  "Giant Rat",    1,   10,  1,  5,  1,    16, MonsterSpecial::Disease,
         "A filthy overgrown rodent whose bite can carry dungeon fever."},
        {3,  "Goblin",       2,   15,  2,  6,  1,    25, MonsterSpecial::Steal,
         "A cunning green-skinned scavenger quick to pilfer unwary delvers."},
        {4,  "Orc",          3,   24,  3,  8,  2,    42, MonsterSpecial::None,
         "A brutal, tusked warrior prowling the upper dungeon corridors."},
        {5,  "Skeleton",     4,   30,  3, 10,  3,    60, MonsterSpecial::None,
         "Rattling animated bones driven by dark necromantic sorcery."},
        {6,  "Zombie",       5,   42,  4, 11,  3,    80, MonsterSpecial::Disease,
         "A shambling corpse that shrugs off light blows and spreads rot."},
        {7,  "Giant Spider", 6,   48,  5, 13,  4,   115, MonsterSpecial::Poison,
         "A huge arachnid dropping from the ceiling with venomous fangs."},
        {8,  "Hobgoblin",    7,   62,  6, 15,  5,   150, MonsterSpecial::None,
         "A disciplined, armored goblinoid soldier wielding a broadsword."},
        {9,  "Gnoll",        8,   74,  7, 17,  6,   195, MonsterSpecial::None,
         "A towering hyena-headed marauder with savage strength."},
        {10, "Ghoul",        9,   84,  8, 19,  7,   260, MonsterSpecial::Paralyze,
         "A ravenous undead horror whose claw touch freezes limbs solid."},
        {11, "Ogre",        10,  110, 10, 24,  7,   340, MonsterSpecial::None,
         "A hulking brute swinging a massive iron-bound greatclub."},
        {12, "Gargoyle",    11,  125, 11, 26, 10,   430, MonsterSpecial::None,
         "A winged stone fiend whose granite hide turns aside dull blades."},
        {13, "Troll",       12,  150, 13, 30,  9,   560, MonsterSpecial::None,
         "A lanky, rubbery-skinned beast famed for its ferocious stamina."},
        {14, "Minotaur",    14,  185, 15, 36, 11,   760, MonsterSpecial::None,
         "A bull-headed labyrinth guardian that charges with a battleaxe."},
        {15, "Wraith",      15,  195, 16, 38, 12,   980, MonsterSpecial::LevelDrain,
         "A spectral shadow cloaked in chill mist that drains life energy."},
        {16, "Vampire",     17,  240, 18, 44, 14,  1350,
         MonsterSpecial::LevelDrain | MonsterSpecial::MagicAttack,
         "An aristocratic lord of the undead with hypnotic magic and a draining bite."},
        {17, "Wyvern",      18,  275, 20, 48, 15,  1650, MonsterSpecial::Poison,
         "A two-legged lesser dragon armed with a barbed, venomous tail stinger."},
        {18, "Manticore",   19,  310, 22, 52, 16,  2000, MonsterSpecial::None,
         "A lion-bodied monstrosity that hurls iron-hard spikes from its tail."},
        {19, "Giant",       21,  390, 26, 62, 17,  2600, MonsterSpecial::None,
         "A colossal humanoid whose thunderous footsteps shake the dungeon floor."},
        {20, "Lich",        23,  430, 28, 68, 19,  3500,
         MonsterSpecial::MagicAttack | MonsterSpecial::Paralyze,
         "An immortal undead archmage crackling with lethal arcane bolts."},
        {21, "Red Dragon",  26,  560, 34, 82, 22,  5200, MonsterSpecial::MagicAttack,
         "A vast crimson wyrm whose fiery breath incinerates armored heroes."},
        {22, "Shadow Lord", 30,  750, 42, 98, 25,  8500,
         MonsterSpecial::ShadowBoss | MonsterSpecial::MagicAttack | MonsterSpecial::LevelDrain,
         "The dread sovereign of the deepest caverns, wreathed in living darkness."},
    };

    out.reserve(22);
    for (const auto& row : kRoster) {
        MonsterTemplate t;
        t.id = row.id;
        t.section = 0;
        t.name = row.name;
        t.level = row.level;
        t.max_hp = row.max_hp;
        t.min_dmg = row.min_dmg;
        t.max_dmg = row.max_dmg;
        t.ac = row.ac;
        t.exp_value = row.exp_value;
        t.sprite_archive_idx = 0;
        t.sprite_idx = row.id;
        t.specials = row.specials;
        t.rating_text = rating_for_revenge_monster(row.level, row.specials);
        t.description = row.description;
        out.push_back(std::move(t));
    }
}

std::vector<SpellEntry> revenge_default_spells() {
    return {
        {"Cure Light",
         "Restores a modest amount of lost hit points to the caster."},
        {"Cure Serious",
         "Mends grievous wounds and restores a large amount of hit points."},
        {"Magic Missile",
         "Fires an unerring bolt of arcane energy at a single monster."},
        {"Fireball",
         "Unleashes a roaring sphere of flame that deals heavy fire damage."},
        {"Lightning",
         "Strikes the target with a crackling bolt of high-voltage lightning."},
        {"Light",
         "Illuminates dark dungeon corridors and reveals surrounding walls."},
        {"Shield",
         "Surrounds the caster with a shimmering barrier that improves armor class."},
        {"Invisibility",
         "Cloaks the caster from sight, making monsters far less likely to hit."},
        {"Teleport",
         "Instantly shifts the adventurer to another location or floor."},
        {"Identify",
         "Reveals the true nature and magical bonuses of an unknown item."},
        {"Enchant Weapon",
         "Imbues the equipped weapon with additional magical combat potency."},
        {"Enchant Armor",
         "Strengthens the equipped armor with a lasting protective enchantment."},
        {"Extra Health",
         "Temporarily bolsters vitality beyond the caster's normal maximum hit points."},
        {"Turn Undead",
         "Channels holy power to blast or banish skeletons, zombies, wraiths, and liches."},
    };
}

std::vector<RevengeHighScore> load_revenge_high_scores(const std::filesystem::path& path) {
    std::vector<RevengeHighScore> scores;
    std::ifstream in(path);
    if (!in.is_open()) {
        return scores;
    }

    std::string line;
    while (std::getline(in, line)) {
        line = strip_dos_line_endings(std::move(line));
        if (line.empty() || line[0] == '#') {
            continue;
        }

        // Format: name|race_class|level|exp|deepest_floor
        std::vector<std::string> fields;
        std::size_t start = 0;
        while (true) {
            const std::size_t sep = line.find('|', start);
            if (sep == std::string::npos) {
                fields.push_back(line.substr(start));
                break;
            }
            fields.push_back(line.substr(start, sep - start));
            start = sep + 1;
        }

        if (fields.size() != 5) {
            continue;
        }

        RevengeHighScore entry;
        entry.name = fields[0];
        entry.race_class = fields[1];
        if (!parse_int_field(fields[2], entry.level) ||
            !parse_int_field(fields[3], entry.exp) ||
            !parse_int_field(fields[4], entry.deepest_floor)) {
            continue;
        }
        scores.push_back(std::move(entry));
    }

    std::sort(scores.begin(), scores.end(), high_score_better);
    return scores;
}

bool save_revenge_high_scores(const std::filesystem::path& path,
                              const std::vector<RevengeHighScore>& scores) {
    if (path.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
    }

    std::ofstream out(path, std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }

    out << "# OpenMoraffs Revenge High Scores (name|race_class|level|exp|deepest_floor)\n";
    for (const auto& s : scores) {
        out << sanitize_field(s.name) << '|'
            << sanitize_field(s.race_class) << '|'
            << s.level << '|'
            << s.exp << '|'
            << s.deepest_floor << '\n';
    }
    out.flush();
    return static_cast<bool>(out);
}

void record_revenge_high_score(std::vector<RevengeHighScore>& scores,
                               const RevengeHighScore& entry,
                               std::size_t max_entries) {
    scores.push_back(entry);
    std::sort(scores.begin(), scores.end(), high_score_better);
    if (scores.size() > max_entries) {
        scores.resize(max_entries);
    }
}

std::string load_review_banner(const std::filesystem::path& review_path) {
    std::ifstream in(review_path, std::ios::binary);
    if (!in.is_open()) {
        return {};
    }

    std::ostringstream out;
    std::string line;
    bool first = true;
    while (std::getline(in, line)) {
        line = strip_dos_line_endings(std::move(line));
        if (!line.empty() && (line[0] == '4' || line[0] == '2')) {
            line.erase(0, 1);
        }
        if (!first) {
            out << '\n';
        }
        out << line;
        first = false;
    }
    return out.str();
}

} // namespace openmoraffs
