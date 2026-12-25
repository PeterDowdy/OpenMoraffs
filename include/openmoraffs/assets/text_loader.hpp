#pragma once

#include "openmoraffs/core/types.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace openmoraffs {

struct ColoredLine {
    RGBA color;
    std::string text;
};

struct HelpDocument {
    std::string filename;
    std::vector<ColoredLine> lines;
};

struct SpellEntry {
    std::string name;
    std::string description;
};

HelpDocument load_help_document(const std::filesystem::path& path);
std::vector<SpellEntry> load_spells_help(const std::filesystem::path& path);
std::vector<std::string> load_hints(const std::filesystem::path& path);

} // namespace openmoraffs
