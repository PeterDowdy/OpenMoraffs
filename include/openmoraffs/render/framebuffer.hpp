#pragma once

#include "openmoraffs/assets/fnt_loader.hpp"
#include "openmoraffs/assets/pic_loader.hpp"
#include "openmoraffs/core/types.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace openmoraffs {

struct Rect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

class Framebuffer {
public:
    Framebuffer(int width, int height);

    int width() const { return width_; }
    int height() const { return height_; }
    const uint32_t* pixels() const { return pixels_.data(); }

    void clear(RGBA color);
    void set_pixel(int x, int y, RGBA color);
    void fill_rect(Rect r, RGBA color);
    void stroke_rect(Rect r, RGBA color);
    void draw_line(int x0, int y0, int x1, int y1, RGBA color);
    void fill_quad_trapezoid(int x0, int y0_top, int y0_bot,
                             int x1, int y1_top, int y1_bot,
                             RGBA fill, RGBA border);

    // Blit a decoded .PIC image scaled into dst rect (index 0 = transparent if transparent_zero).
    void blit_pic(const PicImage& img, Rect dst, bool transparent_zero = true,
                  const std::array<RGBA, 32>* palette = nullptr);

    // Draw text using an authentic Moraff FontBank (with built-in fallback if bank is null).
    void draw_text(int x, int y, const std::string& text, RGBA color,
                   const FontBank* bank = nullptr, int scale = 1);

private:
    int width_ = 0;
    int height_ = 0;
    std::vector<uint32_t> pixels_; // Packed 0xRRGGBBAA (SDL_PIXELFORMAT_RGBA8888)
};

} // namespace openmoraffs
