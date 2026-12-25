#include "openmoraffs/assets/text_loader.hpp"

#include <fstream>
#include <sstream>

namespace openmoraffs {

namespace {

RGBA help_color(char tag, RGBA fallback) {
    const auto& pal = default_palette();
    switch (tag) {
        case 'y': return pal[14]; // Yellow
        case 'o': return pal[24]; // Orange
        case 'g': return pal[10]; // Bright Green
        case 'r': return pal[12]; // Bright Red
        case 'b': return pal[11]; // Bright Cyan / Blue
        case 'w': return pal[15]; // White
        default:  return fallback;
    }
}

std::string strip_cr(std::string s) {
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n')) {
        s.pop_back();
    }
    return s;
}

} // namespace

HelpDocument load_help_document(const std::filesystem::path& path) {
    HelpDocument doc;
    doc.filename = path.filename().string();

    std::ifstream f(path);
    if (!f) return doc;

    RGBA cur_color = default_palette()[15];
    std::string line;
    while (std::getline(f, line)) {
        line = strip_cr(std::move(line));
        if (line == "ee") {
            break;
        }
        if (!line.empty() && line[0] >= 'a' && line[0] <= 'z') {
            cur_color = help_color(line[0], cur_color);
            line.erase(0, 1);
        }
        doc.lines.push_back(ColoredLine{cur_color, std::move(line)});
    }
    return doc;
}

std::vector<SpellEntry> load_spells_help(const std::filesystem::path& path) {
    std::vector<SpellEntry> spells;
    std::ifstream f(path);
    if (!f) return spells;

    std::ostringstream ss;
    ss << f.rdbuf();
    const std::string content = ss.str();

    size_t start = 0;
    while (start < content.size()) {
        size_t tilde = content.find('~', start);
        std::string block = (tilde == std::string::npos)
                                ? content.substr(start)
                                : content.substr(start, tilde - start);
        while (!block.empty() && (block.front() == '\r' || block.front() == '\n' || block.front() == ' ')) {
            block.erase(0, 1);
        }
        size_t nl = block.find('\n');
        if (nl != std::string::npos) {
            SpellEntry e;
            e.name = strip_cr(block.substr(0, nl));
            while (!e.name.empty() && e.name.front() == ' ') e.name.erase(0, 1);
            e.description = strip_cr(block.substr(nl + 1));
            if (!e.name.empty()) {
                spells.push_back(std::move(e));
            }
        }
        if (tilde == std::string::npos) break;
        start = tilde + 1;
    }
    return spells;
}

std::vector<std::string> load_hints(const std::filesystem::path& path) {
    std::vector<std::string> hints;
    std::ifstream f(path);
    if (!f) return hints;

    std::string line;
    std::string current;
    while (std::getline(f, line)) {
        line = strip_cr(std::move(line));
        if (line.rfind("A LITTLE BIRD SAYS:", 0) == 0 || line.rfind("A LITTLE SNAKE SAYS:", 0) == 0) {
            if (!current.empty()) {
                hints.push_back(std::move(current));
                current.clear();
            }
        }
        if (!current.empty()) current += '\n';
        current += line;
    }
    if (!current.empty()) {
        hints.push_back(std::move(current));
    }
    return hints;
}

} // namespace openmoraffs
