#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace openmoraffs {

struct FontBank {
    static constexpr int kGlyphCount = 46;

    int height = 0;
    int advance_x = 0;
    int row_bits = 16;
    // glyph_rows[glyph_index * height + row] = bitmask up to row_bits wide (LSB = leftmost pixel).
    std::vector<uint32_t> glyph_rows;

    // Map ASCII character to glyph index [0..45], or -1 for space/unsupported.
    static int char_to_glyph(char c);

    // Query whether pixel (x, y) of glyph_idx is lit (x in 0..row_bits-1, y in 0..height-1).
    bool pixel(int glyph_idx, int x, int y) const;
};

struct FontFile {
    std::string source_name;
    std::vector<FontBank> banks;
};

FontFile load_font_file(const std::filesystem::path& path);
FontFile decode_font_file(const std::vector<uint8_t>& data, const std::string& name = "");

} // namespace openmoraffs
