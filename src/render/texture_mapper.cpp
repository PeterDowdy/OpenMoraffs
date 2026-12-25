#include "openmoraffs/render/texture_mapper.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace openmoraffs {

namespace {

RGBA shade_color(RGBA c, float factor) {
    const float f = std::clamp(factor, 0.0f, 1.0f);
    return RGBA{
        static_cast<uint8_t>(std::clamp(static_cast<int>(std::lround(c.r * f)), 0, 255)),
        static_cast<uint8_t>(std::clamp(static_cast<int>(std::lround(c.g * f)), 0, 255)),
        static_cast<uint8_t>(std::clamp(static_cast<int>(std::lround(c.b * f)), 0, 255)),
        c.a,
    };
}

struct TexBounds {
    int x0 = 0;
    int y0 = 0;
    int w = 0;
    int h = 0;
    bool valid = false;
};

TexBounds active_tex_bounds(const PicImage& tex) {
    if (tex.width <= 0 || tex.height <= 0 || tex.pixels.empty() || tex.empty()) {
        return {};
    }
    const size_t expected = static_cast<size_t>(tex.width) * static_cast<size_t>(tex.height);
    if (tex.pixels.size() < expected) {
        return {};
    }
    const int x0 = std::clamp(tex.min_x, 0, tex.width - 1);
    const int y0 = std::clamp(tex.min_y, 0, tex.height - 1);
    const int x1 = std::clamp(tex.max_x, x0, tex.width - 1);
    const int y1 = std::clamp(tex.max_y, y0, tex.height - 1);
    return {x0, y0, x1 - x0 + 1, y1 - y0 + 1, true};
}

} // namespace

void draw_textured_front_wall(Framebuffer& fb, Rect dst, const PicImage& tex,
                              int detail_level,
                              const std::array<RGBA, 32>* palette) {
    if (dst.w <= 0 || dst.h <= 0) return;
    const TexBounds tb = active_tex_bounds(tex);
    if (!tb.valid) return;

    const auto& pal = palette ? *palette : default_palette();
    const float depth_shade = std::clamp(
        1.0f - static_cast<float>(std::max(0, detail_level)) * 0.12f,
        0.45f, 1.0f);

    const int py_start = std::max(0, dst.y);
    const int py_end = std::min(fb.height(), dst.y + dst.h);
    const int px_start = std::max(0, dst.x);
    const int px_end = std::min(fb.width(), dst.x + dst.w);

    for (int py = py_start; py < py_end; ++py) {
        const int dy = py - dst.y;
        const int sy = tb.y0 + (dy * tb.h) / dst.h;
        for (int px = px_start; px < px_end; ++px) {
            const int dx = px - dst.x;
            const int sx = tb.x0 + (dx * tb.w) / dst.w;
            const uint8_t idx = tex.at(sx, sy) & 0x1F;
            fb.set_pixel(px, py, shade_color(pal[idx], depth_shade));
        }
    }

    fb.stroke_rect(dst, shade_color(RGBA{32, 32, 32, 255}, depth_shade));
}

void draw_textured_side_wall(Framebuffer& fb, int x0, int y0_top, int y0_bot,
                             int x1, int y1_top, int y1_bot,
                             const PicImage& tex, float shade,
                             const std::array<RGBA, 32>* palette) {
    if (x0 == x1) return;
    const TexBounds tb = active_tex_bounds(tex);
    if (!tb.valid) return;

    float u0 = 0.0f;
    float u1 = 1.0f;
    if (x0 > x1) {
        std::swap(x0, x1);
        std::swap(y0_top, y1_top);
        std::swap(y0_bot, y1_bot);
        std::swap(u0, u1);
    }

    const auto& pal = palette ? *palette : default_palette();
    const float base_shade = std::clamp(shade, 0.0f, 1.0f);
    const float span = static_cast<float>(x1 - x0);

    // Projected vertical heights are proportional to 1/z at each edge, enabling
    // perspective-correct horizontal texture coordinate interpolation.
    const float w0 = std::max(1.0f, static_cast<float>(std::abs(y0_bot - y0_top)));
    const float w1 = std::max(1.0f, static_cast<float>(std::abs(y1_bot - y1_top)));
    const float max_w = std::max(w0, w1);

    const int x_start = std::max(0, x0);
    const int x_end = std::min(fb.width() - 1, x1);

    for (int x = x_start; x <= x_end; ++x) {
        const float t = static_cast<float>(x - x0) / span;
        const float inv_z = (1.0f - t) * w0 + t * w1;
        const float u_over_z = (1.0f - t) * (u0 * w0) + t * (u1 * w1);
        const float u = std::clamp(u_over_z / inv_z, 0.0f, 0.9999f);
        const int sx = tb.x0 + std::clamp(static_cast<int>(u * static_cast<float>(tb.w)), 0, tb.w - 1);

        const int yt_raw = static_cast<int>(std::lround(y0_top + t * (y1_top - y0_top)));
        const int yb_raw = static_cast<int>(std::lround(y0_bot + t * (y1_bot - y0_bot)));
        const int yt_unclipped = std::min(yt_raw, yb_raw);
        const int yb_unclipped = std::max(yt_raw, yb_raw);
        const int col_h = yb_unclipped - yt_unclipped + 1;
        if (col_h <= 0) continue;

        // Subtle perspective darkening toward the farther (shorter) edge.
        const float depth_ratio = std::clamp(static_cast<float>(col_h) / max_w, 0.0f, 1.0f);
        const float col_shade = base_shade * (0.78f + 0.22f * depth_ratio);

        const int y_start = std::max(0, yt_unclipped);
        const int y_end = std::min(fb.height() - 1, yb_unclipped);
        for (int y = y_start; y <= y_end; ++y) {
            const int dy = y - yt_unclipped;
            const int sy = tb.y0 + std::clamp((dy * tb.h) / col_h, 0, tb.h - 1);
            const uint8_t idx = tex.at(sx, sy) & 0x1F;
            fb.set_pixel(x, y, shade_color(pal[idx], col_shade));
        }
    }

    const RGBA border = {24, 24, 24, 255};
    fb.draw_line(x0, y0_top, x1, y1_top, border);
    fb.draw_line(x0, y0_bot, x1, y1_bot, border);
    fb.draw_line(x0, y0_top, x0, y0_bot, border);
    fb.draw_line(x1, y1_top, x1, y1_bot, border);
}

void draw_checkerboard_plane(Framebuffer& fb, Rect vp, bool is_ceiling,
                             RGBA col_a, RGBA col_b) {
    if (vp.w <= 0 || vp.h <= 0) return;

    const int horizon_y = vp.y + vp.h / 2;
    const int y_begin = is_ceiling ? vp.y : horizon_y;
    const int y_end = is_ceiling ? horizon_y : (vp.y + vp.h);

    const int py_start = std::max(0, y_begin);
    const int py_end = std::min(fb.height(), y_end);
    const int px_start = std::max(0, vp.x);
    const int px_end = std::min(fb.width(), vp.x + vp.w);

    const float half_h = std::max(1.0f, static_cast<float>(vp.h) * 0.5f);
    const float center_x = static_cast<float>(vp.x) + static_cast<float>(vp.w) * 0.5f;
    constexpr float kTileScale = 1.4f;

    for (int py = py_start; py < py_end; ++py) {
        const int dy = is_ceiling ? (horizon_y - py) : (py - horizon_y + 1);
        const float z = half_h / static_cast<float>(std::max(1, dy));
        const float world_z = z * kTileScale;
        const int tz = static_cast<int>(std::floor(world_z));

        // Subtle atmospheric darkening toward the horizon for depth perception.
        const float fog = std::clamp(1.12f - 0.075f * z, 0.25f, 1.0f);
        const RGBA shaded_a = shade_color(col_a, fog);
        const RGBA shaded_b = shade_color(col_b, fog);
        const float x_scale = (z * kTileScale) / half_h;

        for (int px = px_start; px < px_end; ++px) {
            const float world_x = (static_cast<float>(px) - center_x) * x_scale;
            const int tx = static_cast<int>(std::floor(world_x));
            const bool pick_a = ((tx + tz) & 1) == 0;
            fb.set_pixel(px, py, pick_a ? shaded_a : shaded_b);
        }
    }
}

void draw_cga_wireframe_wall(Framebuffer& fb, Rect dst, bool is_door) {
    if (dst.w <= 0 || dst.h <= 0) return;

    constexpr RGBA kBlack   = {  0,   0,   0, 255};
    constexpr RGBA kCyan    = { 85, 255, 255, 255};
    constexpr RGBA kMagenta = {255,  85, 255, 255};
    constexpr RGBA kWhite   = {255, 255, 255, 255};

    fb.fill_rect(dst, kBlack);

    // Horizontal stone courses and staggered vertical brick joints in CGA cyan.
    if (dst.h >= 16) {
        constexpr int kRows = 5;
        for (int r = 1; r < kRows; ++r) {
            const int y = dst.y + (dst.h * r) / kRows;
            fb.draw_line(dst.x, y, dst.x + dst.w - 1, y, kCyan);
        }
        if (dst.w >= 16) {
            constexpr int kCols = 4;
            for (int r = 0; r < kRows; ++r) {
                const int y0 = dst.y + (dst.h * r) / kRows;
                const int y1 = dst.y + (dst.h * (r + 1)) / kRows;
                const int offset = (r % 2 == 0) ? 0 : (dst.w / (kCols * 2));
                for (int c = 1; c < kCols; ++c) {
                    const int x = dst.x + (dst.w * c) / kCols + offset - (dst.w / (kCols * 4));
                    if (x > dst.x && x < dst.x + dst.w - 1) {
                        fb.draw_line(x, y0, x, y1, kCyan);
                    }
                }
            }
        }
    }

    // Outer wireframe frame in bright CGA white.
    fb.stroke_rect(dst, kWhite);

    if (is_door && dst.w >= 8 && dst.h >= 8) {
        const int dw = std::max(4, dst.w / 2);
        const int dh = std::max(6, (dst.h * 4) / 5);
        const Rect dr{dst.x + (dst.w - dw) / 2, dst.y + dst.h - dh, dw, dh};

        fb.fill_rect(dr, kBlack);
        fb.stroke_rect(dr, kMagenta);

        // Inner doorway arch bevel and vertical door planks.
        if (dr.w >= 12 && dr.h >= 12) {
            const int bevel = std::max(2, dr.w / 6);
            fb.draw_line(dr.x, dr.y + bevel, dr.x + bevel, dr.y, kWhite);
            fb.draw_line(dr.x + dr.w - 1, dr.y + bevel, dr.x + dr.w - 1 - bevel, dr.y, kWhite);

            const int mid_x = dr.x + dr.w / 2;
            fb.draw_line(mid_x, dr.y + 1, mid_x, dr.y + dr.h - 2, kMagenta);

            // Crossbar and door handle accent.
            const int mid_y = dr.y + dr.h / 2;
            fb.draw_line(dr.x + 1, mid_y, dr.x + dr.w - 2, mid_y, kMagenta);
            const int knob_x = dr.x + (dr.w * 3) / 4;
            fb.set_pixel(knob_x, mid_y - 1, kWhite);
            fb.set_pixel(knob_x, mid_y, kWhite);
            fb.set_pixel(knob_x, mid_y + 1, kWhite);
        }
    }
}

void draw_cga_wireframe_side(Framebuffer& fb, int x0, int y0_top, int y0_bot,
                             int x1, int y1_top, int y1_bot) {
    constexpr RGBA kBlack   = {  0,   0,   0, 255};
    constexpr RGBA kCyan    = { 85, 255, 255, 255};
    constexpr RGBA kMagenta = {255,  85, 255, 255};
    constexpr RGBA kWhite   = {255, 255, 255, 255};

    if (x0 == x1) {
        fb.draw_line(x0, y0_top, x0, y0_bot, kWhite);
        return;
    }
    if (x0 > x1) {
        std::swap(x0, x1);
        std::swap(y0_top, y1_top);
        std::swap(y0_bot, y1_bot);
    }

    fb.fill_quad_trapezoid(x0, y0_top, y0_bot, x1, y1_top, y1_bot, kBlack, kWhite);

    // Perspective horizontal brick courses in CGA cyan.
    constexpr int kRows = 5;
    for (int r = 1; r < kRows; ++r) {
        const float f = static_cast<float>(r) / static_cast<float>(kRows);
        const int ya = static_cast<int>(std::lround(y0_top + f * (y0_bot - y0_top)));
        const int yb = static_cast<int>(std::lround(y1_top + f * (y1_bot - y1_top)));
        fb.draw_line(x0, ya, x1, yb, kCyan);
    }

    // Staggered vertical joints along the receding trapezoid in CGA magenta/cyan.
    if (x1 - x0 >= 8) {
        const float w0 = std::max(1.0f, static_cast<float>(std::abs(y0_bot - y0_top)));
        const float w1 = std::max(1.0f, static_cast<float>(std::abs(y1_bot - y1_top)));

        for (int r = 0; r < kRows; ++r) {
            const float f0 = static_cast<float>(r) / static_cast<float>(kRows);
            const float f1 = static_cast<float>(r + 1) / static_cast<float>(kRows);
            const float u_joint = (r % 2 == 0) ? 0.5f : 0.25f;
            // Invert perspective mapping to place joint at perspective-correct u.
            const float denom = u_joint * w0 + (1.0f - u_joint) * w1;
            const float t = (denom > 0.0f) ? ((u_joint * w0) / denom) : u_joint;
            const int xj = static_cast<int>(std::lround(x0 + t * (x1 - x0)));
            if (xj <= x0 || xj >= x1) continue;

            const float yt = y0_top + t * (y1_top - y0_top);
            const float yb = y0_bot + t * (y1_bot - y0_bot);
            const int ya = static_cast<int>(std::lround(yt + f0 * (yb - yt)));
            const int yc = static_cast<int>(std::lround(yt + f1 * (yb - yt)));
            fb.draw_line(xj, ya, xj, yc, (r % 2 == 0) ? kCyan : kMagenta);
        }
    }

    // Re-stroke crisp white wireframe outline over interior masonry lines.
    fb.draw_line(x0, y0_top, x1, y1_top, kWhite);
    fb.draw_line(x0, y0_bot, x1, y1_bot, kWhite);
    fb.draw_line(x0, y0_top, x0, y0_bot, kWhite);
    fb.draw_line(x1, y1_top, x1, y1_bot, kWhite);
}

} // namespace openmoraffs
