#include "openmoraffs/assets/pic_loader.hpp"
#include "openmoraffs/core/types.hpp"

#include <algorithm>
#include <fstream>
#include <stdexcept>

namespace openmoraffs {

namespace {

uint16_t read_u16_be(const std::vector<uint8_t>& d, size_t off) {
    return static_cast<uint16_t>((static_cast<uint16_t>(d[off]) << 8) | d[off + 1]);
}

uint16_t read_u16_le(const std::vector<uint8_t>& d, size_t off) {
    return static_cast<uint16_t>(d[off] | (static_cast<uint16_t>(d[off + 1]) << 8));
}

} // namespace

PicImage PicImage::transposed() const {
    PicImage out;
    out.width = height;
    out.height = width;
    out.pixels.assign(static_cast<size_t>(out.width) * out.height, 0);
    out.min_x = out.width;
    out.min_y = out.height;
    out.max_x = -1;
    out.max_y = -1;

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const uint8_t c = at(x, y);
            const int nx = y;
            const int ny = x;
            out.pixels[static_cast<size_t>(ny) * out.width + nx] = c;
            if (c != 0) {
                out.min_x = std::min(out.min_x, nx);
                out.max_x = std::max(out.max_x, nx);
                out.min_y = std::min(out.min_y, ny);
                out.max_y = std::max(out.max_y, ny);
            }
        }
    }
    return out;
}

PicArchive decode_pic_archive(const std::vector<uint8_t>& data, const std::string& name) {
    PicArchive archive;
    archive.source_name = name;
    archive.total_bytes = data.size();

    size_t pos = 0;
    while (pos + 402 <= data.size()) {
        const uint16_t data_size = read_u16_be(data, pos);
        if (pos + 402 + data_size > data.size()) {
            break;
        }

        PicImage img;
        img.width = PicImage::kWidth;
        img.height = PicImage::kHeight;
        img.pixels.assign(static_cast<size_t>(img.width) * img.height, 0);

        const size_t payload_base = pos + 402;
        for (int y = 0; y < PicImage::kHeight; ++y) {
            const uint16_t start = read_u16_le(data, pos + 2 + static_cast<size_t>(y) * 2);
            const uint16_t end = (y < PicImage::kHeight - 1)
                                     ? read_u16_le(data, pos + 2 + static_cast<size_t>(y + 1) * 2)
                                     : data_size;
            if (start >= end || end > data_size) {
                continue;
            }

            const size_t line_start = payload_base + start;
            const size_t line_end = payload_base + end;

            int x = data[line_start];
            size_t i = line_start + 1;
            while (i < line_end) {
                const uint8_t token = data[i++];
                int count = token >> 5;
                const uint8_t color = token & 0x1F;
                if (count == 0) {
                    if (i >= line_end) break;
                    count = data[i++];
                }
                for (int k = 0; k < count; ++k) {
                    if (x >= 0 && x < img.width) {
                        img.pixels[static_cast<size_t>(y) * img.width + x] = color;
                        if (color != 0) {
                            img.min_x = std::min(img.min_x, x);
                            img.max_x = std::max(img.max_x, x);
                            img.min_y = std::min(img.min_y, y);
                            img.max_y = std::max(img.max_y, y);
                        }
                    }
                    ++x;
                }
            }
        }

        archive.images.push_back(std::move(img));
        pos += 402 + data_size;
    }

    archive.bytes_consumed = pos;
    return archive;
}

PicArchive load_pic_archive(const std::filesystem::path& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        throw std::runtime_error("Failed to open .PIC file: " + path.string());
    }
    std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return decode_pic_archive(data, path.filename().string());
}

bool save_pic_ppm(const PicImage& img, const std::filesystem::path& out_path) {
    std::ofstream f(out_path, std::ios::binary);
    if (!f) return false;
    f << "P6\n" << img.width << " " << img.height << "\n255\n";
    const auto& pal = default_palette();
    for (int y = 0; y < img.height; ++y) {
        for (int x = 0; x < img.width; ++x) {
            const uint8_t idx = img.at(x, y) & 0x1F;
            const RGBA c = pal[idx];
            const char rgb[3] = {
                static_cast<char>(c.r),
                static_cast<char>(c.g),
                static_cast<char>(c.b),
            };
            f.write(rgb, 3);
        }
    }
    return static_cast<bool>(f);
}

} // namespace openmoraffs
