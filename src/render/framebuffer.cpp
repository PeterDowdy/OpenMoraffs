#include "openmoraffs/render/framebuffer.hpp"

#include <algorithm>
#include <cmath>

namespace openmoraffs {

Framebuffer::Framebuffer(int width, int height)
    : width_(width), height_(height), pixels_(static_cast<size_t>(width) * height, 0x000000FF) {}

void Framebuffer::clear(RGBA color) {
    std::fill(pixels_.begin(), pixels_.end(), color.pack_rgba());
}

void Framebuffer::set_pixel(int x, int y, RGBA color) {
    if (x < 0 || x >= width_ || y < 0 || y >= height_) return;
    pixels_[static_cast<size_t>(y) * width_ + x] = color.pack_rgba();
}

void Framebuffer::fill_rect(Rect r, RGBA color) {
    const int x0 = std::max(0, r.x);
    const int y0 = std::max(0, r.y);
    const int x1 = std::min(width_, r.x + r.w);
    const int y1 = std::min(height_, r.y + r.h);
    const uint32_t packed = color.pack_rgba();
    for (int y = y0; y < y1; ++y) {
        uint32_t* row = pixels_.data() + static_cast<size_t>(y) * width_;
        for (int x = x0; x < x1; ++x) {
            row[x] = packed;
        }
    }
}

void Framebuffer::stroke_rect(Rect r, RGBA color) {
    if (r.w <= 0 || r.h <= 0) return;
    draw_line(r.x, r.y, r.x + r.w - 1, r.y, color);
    draw_line(r.x, r.y + r.h - 1, r.x + r.w - 1, r.y + r.h - 1, color);
    draw_line(r.x, r.y, r.x, r.y + r.h - 1, color);
    draw_line(r.x + r.w - 1, r.y, r.x + r.w - 1, r.y + r.h - 1, color);
}

void Framebuffer::draw_line(int x0, int y0, int x1, int y1, RGBA color) {
    int dx = std::abs(x1 - x0);
    int sx = (x0 < x1) ? 1 : -1;
    int dy = -std::abs(y1 - y0);
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy;
    while (true) {
        set_pixel(x0, y0, color);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void Framebuffer::fill_quad_trapezoid(int x0, int y0_top, int y0_bot,
                                      int x1, int y1_top, int y1_bot,
                                      RGBA fill, RGBA border) {
    if (x0 == x1) return;
    if (x0 > x1) {
        std::swap(x0, x1);
        std::swap(y0_top, y1_top);
        std::swap(y0_bot, y1_bot);
    }
    const float span = static_cast<float>(x1 - x0);
    const uint32_t packed = fill.pack_rgba();
    for (int x = std::max(0, x0); x <= std::min(width_ - 1, x1); ++x) {
        const float t = static_cast<float>(x - x0) / span;
        const int yt = std::clamp(static_cast<int>(std::lround(y0_top + t * (y1_top - y0_top))), 0, height_ - 1);
        const int yb = std::clamp(static_cast<int>(std::lround(y0_bot + t * (y1_bot - y0_bot))), 0, height_ - 1);
        for (int y = yt; y <= yb; ++y) {
            pixels_[static_cast<size_t>(y) * width_ + x] = packed;
        }
    }
    draw_line(x0, y0_top, x1, y1_top, border);
    draw_line(x0, y0_bot, x1, y1_bot, border);
    draw_line(x0, y0_top, x0, y0_bot, border);
    draw_line(x1, y1_top, x1, y1_bot, border);
}

void Framebuffer::blit_pic(const PicImage& img, Rect dst, bool transparent_zero,
                           const std::array<RGBA, 32>* palette) {
    if (img.width <= 0 || img.height <= 0 || dst.w <= 0 || dst.h <= 0) return;
    const auto& pal = palette ? *palette : default_palette();
    for (int dy = 0; dy < dst.h; ++dy) {
        const int sy = (dy * img.height) / dst.h;
        const int py = dst.y + dy;
        if (py < 0 || py >= height_) continue;
        for (int dx = 0; dx < dst.w; ++dx) {
            const int sx = (dx * img.width) / dst.w;
            const int px = dst.x + dx;
            if (px < 0 || px >= width_) continue;
            const uint8_t idx = img.at(sx, sy) & 0x1F;
            if (transparent_zero && idx == 0) continue;
            pixels_[static_cast<size_t>(py) * width_ + px] = pal[idx].pack_rgba();
        }
    }
}

namespace {

// Compact built-in 5x7 fallback bitmap font for games without a .FNT file
// (e.g. Moraff's Revenge 1988 and the pre-game Launcher screen).
// Each glyph is 5 rows of 5 bits (LSB = left).
const uint8_t* fallback_glyph(char c) {
    const char up = (c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c;
    static constexpr uint8_t kSpace[5] = {0, 0, 0, 0, 0};
    static constexpr uint8_t kAlpha[26][5] = {
        {0x04,0x0A,0x0E,0x0A,0x0A}, // A
        {0x06,0x0A,0x06,0x0A,0x06}, // B
        {0x0C,0x02,0x02,0x02,0x0C}, // C
        {0x06,0x0A,0x0A,0x0A,0x06}, // D
        {0x0E,0x02,0x06,0x02,0x0E}, // E
        {0x0E,0x02,0x06,0x02,0x02}, // F
        {0x0C,0x02,0x0A,0x0A,0x0C}, // G
        {0x0A,0x0A,0x0E,0x0A,0x0A}, // H
        {0x0E,0x04,0x04,0x04,0x0E}, // I
        {0x0E,0x04,0x04,0x04,0x06}, // J
        {0x0A,0x06,0x02,0x06,0x0A}, // K
        {0x02,0x02,0x02,0x02,0x0E}, // L
        {0x11,0x1B,0x15,0x11,0x11}, // M
        {0x11,0x13,0x15,0x19,0x11}, // N
        {0x0E,0x0A,0x0A,0x0A,0x0E}, // O
        {0x06,0x0A,0x06,0x02,0x02}, // P
        {0x0E,0x0A,0x0A,0x0E,0x0C}, // Q
        {0x06,0x0A,0x06,0x0A,0x0A}, // R
        {0x0C,0x02,0x04,0x08,0x06}, // S
        {0x0E,0x04,0x04,0x04,0x04}, // T
        {0x0A,0x0A,0x0A,0x0A,0x0E}, // U
        {0x0A,0x0A,0x0A,0x04,0x04}, // V
        {0x11,0x11,0x15,0x1B,0x11}, // W
        {0x0A,0x0A,0x04,0x0A,0x0A}, // X
        {0x0A,0x0A,0x04,0x04,0x04}, // Y
        {0x0E,0x08,0x04,0x02,0x0E}, // Z
    };
    static constexpr uint8_t kDigits[10][5] = {
        {0x0E,0x0A,0x0A,0x0A,0x0E}, // 0
        {0x04,0x06,0x04,0x04,0x0E}, // 1
        {0x0E,0x08,0x0E,0x02,0x0E}, // 2
        {0x0E,0x08,0x0E,0x08,0x0E}, // 3
        {0x0A,0x0A,0x0E,0x08,0x08}, // 4
        {0x0E,0x02,0x0E,0x08,0x0E}, // 5
        {0x0E,0x02,0x0E,0x0A,0x0E}, // 6
        {0x0E,0x08,0x04,0x02,0x02}, // 7
        {0x0E,0x0A,0x0E,0x0A,0x0E}, // 8
        {0x0E,0x0A,0x0E,0x08,0x0E}, // 9
    };
    static constexpr uint8_t kColon[5] = {0x00,0x04,0x00,0x04,0x00};
    static constexpr uint8_t kDash[5]  = {0x00,0x00,0x0E,0x00,0x00};
    static constexpr uint8_t kDot[5]   = {0x00,0x00,0x00,0x00,0x04};
    static constexpr uint8_t kBang[5]  = {0x04,0x04,0x04,0x00,0x04};
    static constexpr uint8_t kSlash[5] = {0x08,0x08,0x04,0x02,0x02};
    static constexpr uint8_t kLParen[5]= {0x08,0x04,0x04,0x04,0x08};
    static constexpr uint8_t kRParen[5]= {0x02,0x04,0x04,0x04,0x02};
    static constexpr uint8_t kComma[5] = {0x00,0x00,0x00,0x04,0x02};
    static constexpr uint8_t kGT[5]    = {0x02,0x04,0x08,0x04,0x02};

    if (up >= 'A' && up <= 'Z') return kAlpha[up - 'A'];
    if (up >= '0' && up <= '9') return kDigits[up - '0'];
    switch (up) {
        case ':': return kColon;
        case '-': return kDash;
        case '.': return kDot;
        case '!': return kBang;
        case '/': return kSlash;
        case '(': case '[': return kLParen;
        case ')': case ']': return kRParen;
        case ',': return kComma;
        case '>': return kGT;
        default:  return kSpace;
    }
}

} // namespace

void Framebuffer::draw_text(int x, int y, const std::string& text, RGBA color,
                            const FontBank* bank, int scale) {
    scale = std::max(1, scale);
    int cx = x;
    if (!bank || bank->height <= 0) {
        for (char c : text) {
            if (c == '\n') {
                cx = x;
                y += 7 * scale;
                continue;
            }
            const uint8_t* rows = fallback_glyph(c);
            for (int r = 0; r < 5; ++r) {
                for (int col = 0; col < 5; ++col) {
                    if ((rows[r] >> col) & 1U) {
                        fill_rect({cx + col * scale, y + r * scale, scale, scale}, color);
                    }
                }
            }
            cx += 6 * scale;
        }
        return;
    }
    for (char c : text) {
        if (c == '\n') {
            cx = x;
            y += (bank->height + 2) * scale;
            continue;
        }
        if (c == ' ') {
            cx += bank->advance_x * scale;
            continue;
        }
        const int glyph = FontBank::char_to_glyph(c);
        if (glyph >= 0) {
            const int max_cols = std::clamp(bank->row_bits, 1, 32);
            for (int row = 0; row < bank->height; ++row) {
                for (int col = 0; col < max_cols; ++col) {
                    if (bank->pixel(glyph, col, row)) {
                        fill_rect({cx + col * scale, y + row * scale, scale, scale}, color);
                    }
                }
            }
        }
        cx += bank->advance_x * scale;
    }
}

} // namespace openmoraffs
