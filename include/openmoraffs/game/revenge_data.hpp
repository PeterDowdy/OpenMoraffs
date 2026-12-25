#pragma once

#include "openmoraffs/assets/text_loader.hpp"
#include "openmoraffs/game/monsters.hpp"

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace openmoraffs {

// Populates the authentic 22-monster Moraff's Revenge (1988) roster.
// Monster IDs and sprite_idx values 1..22 match the 3.NUM / 5.NUM sprite lookup tables.
void populate_revenge_monsters(std::vector<MonsterTemplate>& out);

// Returns the classic Moraff's Revenge (1988) spell list with descriptions.
std::vector<SpellEntry> revenge_default_spells();

struct RevengeHighScore {
    std::string name;
    std::string race_class;
    int level = 1;
    int exp = 0;
    int deepest_floor = 1;
};

// Loads high scores from disk (returns an empty vector if the file does not exist).
std::vector<RevengeHighScore> load_revenge_high_scores(const std::filesystem::path& path);

// Saves high scores to disk, creating parent directories as needed.
bool save_revenge_high_scores(const std::filesystem::path& path,
                              const std::vector<RevengeHighScore>& scores);

// Inserts a score entry, sorts descending by experience (then level, then deepest floor),
// and truncates the table to at most max_entries.
void record_revenge_high_score(std::vector<RevengeHighScore>& scores,
                               const RevengeHighScore& entry,
                               std::size_t max_entries = 10);

// Loads a Moraff's Revenge REVIEW.1..6 banner file, stripping leading color digits ('4', '2')
// and normalizing DOS line endings into clean banner text.
std::string load_review_banner(const std::filesystem::path& review_path);

} // namespace openmoraffs
