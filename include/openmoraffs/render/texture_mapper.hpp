#pragma once

#include "openmoraffs/assets/pic_loader.hpp"
#include "openmoraffs/core/types.hpp"
#include "openmoraffs/render/framebuffer.hpp"

namespace openmoraffs {

// Draws a front-facing wall or arched door from a decoded (already-transposed)
// WALL.PIC / UFWALL*.PIC PicImage scaled cleanly into dst, with depth shading
// (darker at deeper detail_level / distance).
void draw_textured_front_wall(Framebuffer& fb, Rect dst, const PicImage& tex,
                              int detail_level = 3,
                              const std::array<RGBA, 32>* palette = nullptr);

// Column-by-column perspective-interpolated texture mapper for left/right
// trapezoid side walls using a decoded (transposed) WALL.PIC / UFWALL*.PIC
// texture, with subtle darkening (shade) and dark border outline.
void draw_textured_side_wall(Framebuffer& fb, int x0, int y0_top, int y0_bot,
                             int x1, int y1_top, int y1_bot,
                             const PicImage& tex, float shade = 0.85f,
                             const std::array<RGBA, 32>* palette = nullptr);

// Renders an authentic Moraff's Dungeons of the Unforgiven alternating
// perspective checkerboard floor or ceiling inside viewport vp.
void draw_checkerboard_plane(Framebuffer& fb, Rect vp, bool is_ceiling,
                             RGBA col_a, RGBA col_b);

// Authentic 1988 Moraff's Revenge CGA cyan/magenta/white line-art perspective
// front wall (with optional arched/framed doorway).
void draw_cga_wireframe_wall(Framebuffer& fb, Rect dst, bool is_door);

// Authentic 1988 Moraff's Revenge CGA cyan/magenta/white line-art perspective
// trapezoid side wall.
void draw_cga_wireframe_side(Framebuffer& fb, int x0, int y0_top, int y0_bot,
                             int x1, int y1_top, int y1_bot);

} // namespace openmoraffs
