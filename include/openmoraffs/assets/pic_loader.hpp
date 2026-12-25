#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace openmoraffs {

struct PicImage {
    static constexpr int kWidth = 256;
    static constexpr int kHeight = 200;

    // Indexed color pixels (0..31); 0 = transparent.
    std::vector<uint8_t> pixels;
    int width = kWidth;
    int height = kHeight;

    // Bounding box of non-zero pixels.
    int min_x = kWidth;
    int min_y = kHeight;
    int max_x = -1;
    int max_y = -1;

    bool empty() const { return max_x < min_x || max_y < min_y; }
    uint8_t at(int x, int y) const { return pixels[static_cast<size_t>(y) * width + x]; }

    // Return a transposed copy (swapping X and Y) for wall/door textures.
    PicImage transposed() const;
};

struct PicArchive {
    std::string source_name;
    std::vector<PicImage> images;
    size_t bytes_consumed = 0;
    size_t total_bytes = 0;
};

PicArchive load_pic_archive(const std::filesystem::path& path);
PicArchive decode_pic_archive(const std::vector<uint8_t>& data, const std::string& name = "");

// Write a decoded PicImage to a binary PPM (P6) file for inspection/export.
bool save_pic_ppm(const PicImage& img, const std::filesystem::path& out_path);

} // namespace openmoraffs
