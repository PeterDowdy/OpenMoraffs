#include "openmoraffs/assets/fnt_loader.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <stdexcept>

namespace openmoraffs {

int FontBank::char_to_glyph(char c) {
    const unsigned char uc = static_cast<unsigned char>(c);
    const char up = static_cast<char>(std::toupper(uc));
    if (up == '-') return 0;
    if (up >= 'A' && up <= 'Z') return 1 + (up - 'A');
    if (up >= '0' && up <= '9') return 27 + (up - '0');
    switch (up) {
        case ',': return 37;
        case '.': return 38;
        case '?': return 39;
        case '!': return 40;
        case '(': return 41;
        case ')': return 42;
        case '\'': return 43;
        case '$': return 44;
        case ':': return 45;
        default: return -1;
    }
}

bool FontBank::pixel(int glyph_idx, int x, int y) const {
    if (glyph_idx < 0 || glyph_idx >= kGlyphCount || x < 0 || x >= row_bits || x >= 32 ||
        y < 0 || y >= height) {
        return false;
    }
    const size_t idx = static_cast<size_t>(glyph_idx) * static_cast<size_t>(height) +
                       static_cast<size_t>(y);
    if (idx >= glyph_rows.size()) {
        return false;
    }
    const uint32_t row = glyph_rows[idx];
    return ((row >> x) & 1U) != 0;
}

FontFile decode_font_file(const std::vector<uint8_t>& data, const std::string& name) {
    FontFile font;
    font.source_name = name;

    if (data.size() < 2 || (data.size() % 2) != 0) {
        return font;
    }

    const size_t total_words = data.size() / 2;
    std::vector<uint16_t> words(total_words);
    for (size_t i = 0; i < total_words; ++i) {
        words[i] = static_cast<uint16_t>(data[i * 2] | (static_cast<uint16_t>(data[i * 2 + 1]) << 8));
    }

    struct BankSpec {
        int height;
        int row_bits;
    };

    // Known bank layouts for Moraff .FNT files (46 glyphs per bank).
    std::vector<BankSpec> specs;
    if (total_words == 46 * 28) {
        // 320X200.FNT: 6 + 8 + 14 = 28 words/glyph (all 16-bit rows)
        specs = {{6, 16}, {8, 16}, {14, 16}};
    } else if (total_words == 46 * 67) {
        // 360X480.FNT: 14 + 19 + 34 = 67 words/glyph (all 16-bit rows)
        specs = {{14, 16}, {19, 16}, {34, 16}};
    } else if (total_words == 46 * 75) {
        // EHOUT.FNT: 11 (16-bit) + 14 (16-bit) + 25 (32-bit = 50 words) = 75 words/glyph
        specs = {{11, 16}, {14, 16}, {25, 32}};
    } else if (total_words % 46 == 0) {
        specs = {{static_cast<int>(total_words / 46), 16}};
    }

    size_t cursor = 0;
    for (const BankSpec& spec : specs) {
        const size_t words_per_row = (spec.row_bits > 16) ? 2u : 1u;
        const size_t row_count = static_cast<size_t>(FontBank::kGlyphCount) *
                                 static_cast<size_t>(spec.height);
        const size_t bank_words = row_count * words_per_row;
        if (cursor + bank_words > words.size()) break;

        FontBank bank;
        bank.height = spec.height;
        bank.row_bits = spec.row_bits;
        bank.glyph_rows.resize(row_count);

        if (words_per_row == 2u) {
            for (size_t r = 0; r < row_count; ++r) {
                const uint32_t lo = words[cursor + r * 2u];
                const uint32_t hi = words[cursor + r * 2u + 1u];
                bank.glyph_rows[r] = lo | (hi << 16);
            }
        } else {
            for (size_t r = 0; r < row_count; ++r) {
                bank.glyph_rows[r] = words[cursor + r];
            }
        }

        // Compute natural advance_x from the widest lit bit across all glyphs.
        int max_bit = 4;
        const int highest_bit = std::min(bank.row_bits, 32) - 1;
        for (uint32_t w : bank.glyph_rows) {
            for (int b = highest_bit; b >= 0; --b) {
                if ((w >> b) & 1U) {
                    max_bit = std::max(max_bit, b);
                    break;
                }
            }
        }
        bank.advance_x = max_bit + 2;
        font.banks.push_back(std::move(bank));
        cursor += bank_words;
    }

    return font;
}

FontFile load_font_file(const std::filesystem::path& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        throw std::runtime_error("Failed to open .FNT file: " + path.string());
    }
    std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return decode_font_file(data, path.filename().string());
}

} // namespace openmoraffs
