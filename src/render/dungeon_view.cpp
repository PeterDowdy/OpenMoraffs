#include "openmoraffs/render/dungeon_view.hpp"
#include "openmoraffs/render/texture_mapper.hpp"

#include <algorithm>
#include <array>
#include <sstream>

namespace openmoraffs {

namespace {

struct DepthBox {
    int x0, y0, x1, y1;
};

DepthBox depth_box(Rect vp, int depth) {
    static constexpr std::array<float, 5> kScale = {1.0f, 0.62f, 0.38f, 0.22f, 0.12f};
    const float s = kScale[std::clamp(depth, 0, 4)];
    const int w = static_cast<int>(vp.w * s);
    const int h = static_cast<int>(vp.h * s);
    const int x0 = vp.x + (vp.w - w) / 2;
    const int y0 = vp.y + (vp.h - h) / 2;
    return {x0, y0, x0 + w - 1, y0 + h - 1};
}

void draw_brick_front_wall(Framebuffer& fb, Rect r, WallType wt) {
    const RGBA stone = {168, 168, 168, 255};
    const RGBA mortar = {32, 32, 32, 255};
    const RGBA door_gold = {240, 200, 32, 255};
    const RGBA door_bg = {96, 64, 16, 255};
    const RGBA secret_tint = {148, 156, 172, 255};

    fb.fill_rect(r, wt == WallType::Secret ? secret_tint : stone);
    fb.stroke_rect(r, mortar);

    const int rows = 5;
    for (int i = 1; i < rows; ++i) {
        const int y = r.y + (r.h * i) / rows;
        fb.draw_line(r.x, y, r.x + r.w - 1, y, mortar);
    }
    for (int row = 0; row < rows; ++row) {
        const int y0 = r.y + (r.h * row) / rows;
        const int y1 = r.y + (r.h * (row + 1)) / rows;
        const int cols = 4;
        const int offset = (row % 2 == 0) ? 0 : (r.w / (cols * 2));
        for (int c = 1; c < cols; ++c) {
            const int x = r.x + (r.w * c) / cols + offset - (r.w / (cols * 4));
            if (x > r.x && x < r.x + r.w - 1) fb.draw_line(x, y0, x, y1, mortar);
        }
    }

    if (wt == WallType::Door) {
        Rect dr{r.x + r.w / 4, r.y + r.h / 6, r.w / 2, (r.h * 5) / 6};
        fb.fill_rect(dr, door_bg);
        fb.stroke_rect(dr, door_gold);
        for (int b = 1; b < 5; ++b) {
            const int bx = dr.x + (dr.w * b) / 5;
            fb.draw_line(bx, dr.y, bx, dr.y + dr.h - 1, door_gold);
        }
        fb.draw_line(dr.x, dr.y + dr.h / 2, dr.x + dr.w - 1, dr.y + dr.h / 2, door_gold);
    }
}

void draw_side_wall(Framebuffer& fb, int x0, int y0t, int y0b,
                    int x1, int y1t, int y1b, WallType wt) {
    const RGBA shade = (wt == WallType::Door) ? RGBA{200, 160, 24, 255}
                     : (wt == WallType::Secret) ? RGBA{120, 128, 144, 255}
                                                : RGBA{140, 140, 140, 255};
    const RGBA mortar = {28, 28, 28, 255};
    fb.fill_quad_trapezoid(x0, y0t, y0b, x1, y1t, y1b, shade, mortar);
    for (int i = 1; i < 4; ++i) {
        const float f = static_cast<float>(i) / 4.0f;
        const int ya = static_cast<int>(y0t + f * (y0b - y0t));
        const int yb = static_cast<int>(y1t + f * (y1b - y1t));
        fb.draw_line(x0, ya, x1, yb, mortar);
    }
}

std::vector<std::string> wrap_text(const std::string& text, size_t max_chars) {
    std::vector<std::string> lines;
    std::istringstream iss(text);
    std::string word, cur;
    while (iss >> word) {
        if (!cur.empty() && cur.size() + 1 + word.size() > max_chars) {
            lines.push_back(cur);
            cur = word;
        } else {
            if (!cur.empty()) cur += ' ';
            cur += word;
        }
    }
    if (!cur.empty()) lines.push_back(cur);
    return lines;
}

const FontBank* pick_med_font(const GameEngine& engine) {
    if (engine.font().banks.size() >= 2) return &engine.font().banks[1];
    if (!engine.font().banks.empty()) return &engine.font().banks[0];
    return nullptr;
}

const FontBank* pick_small_font(const GameEngine& engine) {
    if (!engine.font().banks.empty()) return &engine.font().banks[0];
    return nullptr;
}

} // namespace

void DungeonRenderer::render(Framebuffer& fb, const GameEngine& engine) const {
    fb.clear({0, 0, 0, 255});

    switch (engine.ui_mode()) {
        case UiMode::ExpandedMap:     render_map_overlay(fb, engine); return;
        case UiMode::SpriteViewer:    render_sprite_viewer(fb, engine); return;
        case UiMode::HelpViewer:      render_help_overlay(fb, engine); return;
        case UiMode::CharacterCreate: render_character_create(fb, engine); return;
        case UiMode::Shop:            render_shop_overlay(fb, engine); return;
        case UiMode::Spellbook:       render_spellbook_overlay(fb, engine); return;
        case UiMode::InventoryView:   render_inventory_overlay(fb, engine); return;
        case UiMode::SectionInfo:     render_section_info_overlay(fb, engine); return;
        case UiMode::Wilderness:      render_wilderness_overlay(fb, engine); return;
        case UiMode::Victory:         render_victory_overlay(fb, engine); return;
        case UiMode::Launcher:        render_launcher_overlay(fb, engine); return;
        case UiMode::ZoomView: {
            render_viewport(fb, engine, engine.zoom_dir(), {80, 16, 480, 320});
            render_hud(fb, engine);
            return;
        }
        case UiMode::Dungeon:
            break;
    }

    const Rect vp_north{288,   0, 176, 198};
    const Rect vp_south{288, 202, 176, 198};
    const Rect vp_west {112, 144, 174, 198};
    const Rect vp_east {466, 144, 174, 198};

    render_viewport(fb, engine, Direction::North, vp_north);
    render_viewport(fb, engine, Direction::South, vp_south);
    render_viewport(fb, engine, Direction::West,  vp_west);
    render_viewport(fb, engine, Direction::East,  vp_east);

    render_automap(fb, engine, {0, 144, 110, 198});
    render_command_buttons(fb, engine);
    render_hud(fb, engine);

    // Combat / spell / trap VFX flash banner
    if (engine.vfx().frames_remaining > 0 && !engine.vfx().banner.empty()) {
        const Rect banner_r{292, 184, 168, 28};
        fb.fill_rect(banner_r, {16, 16, 24, 255});
        fb.stroke_rect(banner_r, engine.vfx().color);
        fb.draw_text(banner_r.x + 8, banner_r.y + 9, engine.vfx().banner, engine.vfx().color, pick_med_font(engine), 1);
    }
}

void DungeonRenderer::render_viewport(Framebuffer& fb, const GameEngine& engine,
                                      Direction dir, Rect vp) const {
    const int lvl = engine.dungeon_level();
    const bool is_unforgiven = (engine.install().id == GameId::DungeonsOfTheUnforgiven);
    const bool is_revenge = (engine.install().id == GameId::MoraffsRevenge);
    const auto* pal = &engine.active_palette();

    if (is_unforgiven) {
        draw_checkerboard_plane(fb, vp, true,  {110, 16, 16, 255}, {16, 96, 16, 255});
        draw_checkerboard_plane(fb, vp, false, {16, 96, 16, 255},  {110, 16, 16, 255});
    } else if (is_revenge) {
        fb.fill_rect({vp.x, vp.y, vp.w, vp.h}, {0, 0, 0, 255});
    } else {
        const RGBA ceiling = (lvl == 0) ? RGBA{0, 192, 255, 255} : RGBA{24, 32, 48, 255};
        const RGBA floor_c = {104, 104, 104, 255};
        fb.fill_rect({vp.x, vp.y, vp.w, vp.h / 2}, ceiling);
        fb.fill_rect({vp.x, vp.y + vp.h / 2, vp.w, vp.h - vp.h / 2}, floor_c);
    }

    int cx = engine.player_x();
    int cy = engine.player_y();
    int max_depth = 0;
    WallType blocking_wall = WallType::Open;

    struct StepInfo {
        int x, y;
        WallType left_wall;
        WallType right_wall;
        bool has_up;
        bool has_down;
        SpecialTileKind special;
    };
    std::vector<StepInfo> steps;

    const Direction left_d = dir_left(dir);
    const Direction right_d = dir_right(dir);

    for (int d = 0; d < 4; ++d) {
        steps.push_back({
            cx, cy,
            engine.dungeon().effective_wall(lvl, cx, cy, left_d),
            engine.dungeon().effective_wall(lvl, cx, cy, right_d),
            engine.has_ladder_up(lvl, cx, cy),
            engine.has_ladder_down(lvl, cx, cy),
            engine.dungeon_features().tile_at(lvl, cx, cy),
        });
        max_depth = d;
        const WallType ahead = engine.dungeon().effective_wall(lvl, cx, cy, dir);
        if (ahead != WallType::Open) {
            blocking_wall = ahead;
            break;
        }
        cx += dir_dx(dir);
        cy += dir_dy(dir);
        if (!engine.dungeon().in_bounds(lvl, cx, cy)) {
            blocking_wall = WallType::Solid;
            break;
        }
    }

    const bool use_tex = engine.config().textured_walls && !is_revenge;
    const PicImage* wall_tex = engine.wall_texture();
    const PicImage* door_tex = engine.door_texture();

    if (blocking_wall != WallType::Open) {
        const DepthBox b = depth_box(vp, max_depth + 1);
        Rect fr{b.x0, b.y0, b.x1 - b.x0 + 1, b.y1 - b.y0 + 1};
        if (is_revenge) {
            draw_cga_wireframe_wall(fb, fr, blocking_wall == WallType::Door);
        } else if (use_tex && blocking_wall == WallType::Door && door_tex) {
            draw_textured_front_wall(fb, fr, *door_tex, max_depth, pal);
        } else if (use_tex && wall_tex) {
            draw_textured_front_wall(fb, fr, *wall_tex, max_depth, pal);
        } else {
            draw_brick_front_wall(fb, fr, blocking_wall);
        }
    }

    for (int d = static_cast<int>(steps.size()) - 1; d >= 0; --d) {
        const DepthBox near_b = depth_box(vp, d);
        const DepthBox far_b = depth_box(vp, d + 1);
        const auto& st = steps[d];
        const float shade = std::max(0.45f, 0.90f - d * 0.14f);

        if (st.left_wall != WallType::Open) {
            if (is_revenge) draw_cga_wireframe_side(fb, near_b.x0, near_b.y0, near_b.y1, far_b.x0, far_b.y0, far_b.y1);
            else if (use_tex && st.left_wall == WallType::Door && door_tex)
                draw_textured_side_wall(fb, near_b.x0, near_b.y0, near_b.y1, far_b.x0, far_b.y0, far_b.y1, *door_tex, shade, pal);
            else if (use_tex && wall_tex)
                draw_textured_side_wall(fb, near_b.x0, near_b.y0, near_b.y1, far_b.x0, far_b.y0, far_b.y1, *wall_tex, shade, pal);
            else draw_side_wall(fb, near_b.x0, near_b.y0, near_b.y1, far_b.x0, far_b.y0, far_b.y1, st.left_wall);
        }
        if (st.right_wall != WallType::Open) {
            if (is_revenge) draw_cga_wireframe_side(fb, far_b.x1, far_b.y0, far_b.y1, near_b.x1, near_b.y0, near_b.y1);
            else if (use_tex && st.right_wall == WallType::Door && door_tex)
                draw_textured_side_wall(fb, far_b.x1, far_b.y0, far_b.y1, near_b.x1, near_b.y0, near_b.y1, *door_tex, shade, pal);
            else if (use_tex && wall_tex)
                draw_textured_side_wall(fb, far_b.x1, far_b.y0, far_b.y1, near_b.x1, near_b.y0, near_b.y1, *wall_tex, shade, pal);
            else draw_side_wall(fb, far_b.x1, far_b.y0, far_b.y1, near_b.x1, near_b.y0, near_b.y1, st.right_wall);
        }

        if (d > 0 && st.has_up && engine.ladder_up_sprite()) {
            const int lw = (far_b.x1 - far_b.x0) * 3 / 4;
            const int lh = (far_b.y1 - far_b.y0);
            fb.blit_pic(*engine.ladder_up_sprite(), {far_b.x0 + (far_b.x1 - far_b.x0 - lw) / 2, far_b.y0, lw, lh}, true, pal);
        } else if (d > 0 && st.has_down && engine.ladder_down_sprite()) {
            const int lw = (far_b.x1 - far_b.x0) * 3 / 4;
            const int lh = (far_b.y1 - far_b.y0);
            fb.blit_pic(*engine.ladder_down_sprite(), {far_b.x0 + (far_b.x1 - far_b.x0 - lw) / 2, far_b.y0, lw, lh}, true, pal);
        } else if (d > 0 && st.special == SpecialTileKind::Fountain) {
            const int fw = std::max(8, (far_b.x1 - far_b.x0) / 3);
            const int fh = std::max(8, (far_b.y1 - far_b.y0) / 3);
            fb.fill_rect({far_b.x0 + (far_b.x1 - far_b.x0 - fw) / 2, far_b.y1 - fh, fw, fh}, {64, 200, 255, 255});
        }
    }

    const auto& maybe_m = engine.adjacent_monsters()[static_cast<int>(dir)];
    if (maybe_m.has_value() && maybe_m->alive()) {
        const DepthBox mb = depth_box(vp, 1);
        Rect mr{mb.x0, mb.y0, mb.x1 - mb.x0 + 1, mb.y1 - mb.y0 + 1};
        if (const PicImage* mspr = engine.monster_sprite(*maybe_m)) {
            fb.blit_pic(*mspr, mr, true, pal);
        } else {
            fb.fill_rect(mr, {180, 40, 40, 255});
        }
        const RGBA border = (engine.target_dir() == dir) ? RGBA{255, 255, 85, 255} : RGBA{200, 60, 60, 255};
        fb.stroke_rect(vp, border);
    } else {
        fb.stroke_rect(vp, {40, 40, 40, 255});
    }

    fb.draw_text(vp.x + 4, vp.y + 4, dir_name(dir), {255, 255, 85, 255}, pick_small_font(engine), 1);
}

void DungeonRenderer::render_command_buttons(Framebuffer& fb, const GameEngine& engine) const {
    const FontBank* small_font = pick_small_font(engine);
    static constexpr const char* kButtons[12] = {
        "F:FIGHT", "C:SPELL",
        "1:CURE",  "I:BAG",
        "K:SHOPS", "M:MAP",
        "O:WORLD", "Z:ZOOM",
        "T:DIG",   "E:SRCH",
        "S:SECT",  "H:HELP",
    };
    for (int i = 0; i < 12; ++i) {
        const int col = i % 2;
        const int row = i / 2;
        const Rect br{468 + col * 86, 4 + row * 22, 82, 18};
        fb.fill_rect(br, {20, 28, 42, 255});
        fb.stroke_rect(br, {72, 112, 160, 255});
        fb.draw_text(br.x + 5, br.y + 6, kButtons[i], {180, 240, 255, 255}, small_font, 1);
    }
}

void DungeonRenderer::render_automap(Framebuffer& fb, const GameEngine& engine, Rect area) const {
    fb.fill_rect(area, {0, 0, 0, 255});
    const int lvl = engine.dungeon_level();
    const int cell_sz = 6;
    const int ox = area.x + (area.w - DungeonMap::kWidth * cell_sz) / 2;
    const int oy = area.y + (area.h - DungeonMap::kLevelHeight * cell_sz) / 2;

    for (int y = 0; y < DungeonMap::kLevelHeight; ++y) {
        for (int x = 0; x < DungeonMap::kWidth; ++x) {
            const Rect r{ox + x * cell_sz, oy + y * cell_sz, cell_sz, cell_sz};
            if (engine.is_explored(lvl, x, y)) {
                fb.fill_rect(r, {0, 196, 0, 255});
                const auto c = engine.dungeon().cell(lvl, x, y);
                const RGBA wall_c = {16, 48, 16, 255};
                const RGBA door_c = {255, 192, 0, 255};
                if (c.wall(Direction::North) != WallType::Open)
                    fb.draw_line(r.x, r.y, r.x + r.w - 1, r.y, c.wall(Direction::North) == WallType::Door ? door_c : wall_c);
                if (c.wall(Direction::South) != WallType::Open)
                    fb.draw_line(r.x, r.y + r.h - 1, r.x + r.w - 1, r.y + r.h - 1, c.wall(Direction::South) == WallType::Door ? door_c : wall_c);
                if (c.wall(Direction::West) != WallType::Open)
                    fb.draw_line(r.x, r.y, r.x, r.y + r.h - 1, c.wall(Direction::West) == WallType::Door ? door_c : wall_c);
                if (c.wall(Direction::East) != WallType::Open)
                    fb.draw_line(r.x + r.w - 1, r.y, r.x + r.w - 1, r.y + r.h - 1, c.wall(Direction::East) == WallType::Door ? door_c : wall_c);
                const auto sp = engine.dungeon_features().tile_at(lvl, x, y);
                if (sp == SpecialTileKind::Fountain) fb.fill_rect({r.x + 2, r.y + 2, 2, 2}, {85, 255, 255, 255});
                else if (sp == SpecialTileKind::Teleporter) fb.fill_rect({r.x + 2, r.y + 2, 2, 2}, {255, 85, 255, 255});
            }
            if (engine.has_ladder_up(lvl, x, y)) fb.fill_rect({r.x + 1, r.y + 1, 4, 4}, {85, 255, 255, 255});
            if (engine.has_ladder_down(lvl, x, y)) fb.fill_rect({r.x + 1, r.y + 1, 4, 4}, {255, 85, 85, 255});
            if (x == engine.player_x() && y == engine.player_y()) fb.fill_rect({r.x + 1, r.y + 1, 4, 4}, {255, 255, 85, 255});
        }
    }
    fb.stroke_rect(area, {32, 64, 32, 255});
}

void DungeonRenderer::render_hud(Framebuffer& fb, const GameEngine& engine) const {
    const FontBank* med_font = pick_med_font(engine);
    const FontBank* small_font = pick_small_font(engine);

    const RGBA cyan = {85, 255, 255, 255};
    const RGBA yellow = {255, 255, 85, 255};
    const RGBA red = {255, 85, 85, 255};
    const RGBA green = {85, 255, 85, 255};

    fb.draw_text(6, 4, engine.install().display_name, yellow, small_font, 1);
    fb.draw_text(6, 14, "W/A:GEAR  U/D:LEVEL  F5/F9:SAVE/LOAD  F2:VID", green, small_font, 1);

    int my = 30;
    for (const auto& line : wrap_text(engine.status_message(), 32)) {
        fb.draw_text(6, my, line, cyan, med_font, 1);
        my += 11;
        if (my > 108) break;
    }

    const auto& tm = engine.adjacent_monsters()[static_cast<int>(engine.target_dir())];
    if (tm.has_value() && tm->alive()) {
        fb.draw_text(6, 116, "FOE: " + tm->name + " HP:" + std::to_string(tm->hp) + "/" + std::to_string(tm->max_hp),
                     red, small_font, 1);
        fb.draw_text(6, 126, "EXP:" + std::to_string(tm->exp_value) + " " + tm->rating_text,
                     yellow, small_font, 1);
    }

    const auto& ch = engine.player();
    const std::string wname = engine.inventory().equipped_weapon() ? engine.inventory().equipped_weapon()->name : "FIST";
    const std::string aname = engine.inventory().equipped_armor() ? engine.inventory().equipped_armor()->name : "SKIN";
    fb.draw_text(6, 344, "WPN:" + wname + " ARM:" + aname + " JP:" + std::to_string(engine.wallet().jewel_pieces),
                 yellow, small_font, 1);
    fb.draw_text(6, 356, "LEVEL:" + std::to_string(ch.level) + " EXP:" + std::to_string(ch.exp) +
                         " FLR:" + std::to_string(engine.dungeon_level()), red, med_font, 1);
    fb.draw_text(6, 370, "SPELL POINTS: " + std::to_string(ch.sp) + " OF " + std::to_string(ch.max_sp), red, med_font, 1);
    fb.draw_text(6, 384, "HEALTH POINTS: " + std::to_string(ch.hp) + " OF " + std::to_string(ch.max_hp), red, med_font, 1);

    fb.draw_text(472, 350, "STR: " + std::to_string(ch.stats.str), cyan, med_font, 1);
    fb.draw_text(556, 350, "CON: " + std::to_string(ch.stats.con), cyan, med_font, 1);
    fb.draw_text(472, 366, "INT: " + std::to_string(ch.stats.intel), cyan, med_font, 1);
    fb.draw_text(556, 366, "DEX: " + std::to_string(ch.stats.dex), cyan, med_font, 1);
    fb.draw_text(472, 382, "WIZ: " + std::to_string(ch.stats.wiz), cyan, med_font, 1);
    fb.draw_text(556, 382, "LUCK:" + std::to_string(ch.stats.luck), cyan, med_font, 1);
}

void DungeonRenderer::render_map_overlay(Framebuffer& fb, const GameEngine& engine) const {
    const FontBank* med_font = pick_med_font(engine);
    fb.draw_text(12, 8, "EXPANDED MAP (M: RETURN, U/D: LEVEL)", {255, 255, 85, 255}, med_font, 1);

    const int lvl = engine.dungeon_level();
    const int ox = 20, oy = 48, cs = 18;
    fb.draw_text(ox, 30, "DUNGEON LEVEL " + std::to_string(lvl), {85, 255, 85, 255}, med_font, 1);

    for (int y = 0; y < DungeonMap::kLevelHeight; ++y) {
        for (int x = 0; x < DungeonMap::kWidth; ++x) {
            const auto c = engine.dungeon().cell(lvl, x, y);
            const Rect r{ox + x * cs, oy + y * cs, cs, cs};
            if (c.is_carved() || engine.is_cell_dug(lvl, x, y)) {
                fb.fill_rect(r, engine.is_explored(lvl, x, y) ? RGBA{0, 170, 0, 255} : RGBA{0, 64, 0, 255});
            }
            const RGBA wall_c = {200, 200, 200, 255};
            const RGBA door_c = {255, 200, 0, 255};
            if (c.wall(Direction::North) != WallType::Open)
                fb.draw_line(r.x, r.y, r.x + cs - 1, r.y, c.wall(Direction::North) == WallType::Door ? door_c : wall_c);
            if (c.wall(Direction::South) != WallType::Open)
                fb.draw_line(r.x, r.y + cs - 1, r.x + cs - 1, r.y + cs - 1, c.wall(Direction::South) == WallType::Door ? door_c : wall_c);
            if (c.wall(Direction::West) != WallType::Open)
                fb.draw_line(r.x, r.y, r.x, r.y + cs - 1, c.wall(Direction::West) == WallType::Door ? door_c : wall_c);
            if (c.wall(Direction::East) != WallType::Open)
                fb.draw_line(r.x + cs - 1, r.y, r.x + cs - 1, r.y + cs - 1, c.wall(Direction::East) == WallType::Door ? door_c : wall_c);
            if (x == engine.player_x() && y == engine.player_y())
                fb.fill_rect({r.x + 5, r.y + 5, 8, 8}, {255, 255, 85, 255});
        }
    }

    if (!engine.world_map().raw_bytes.empty()) {
        const int wx = 348, wy = 48;
        fb.draw_text(wx, 30, "WORLDMAP.BIN (64X64)", {85, 255, 255, 255}, med_font, 1);
        for (int y = 0; y < WorldMap::kHeight; ++y) {
            for (int x = 0; x < WorldMap::kWidth; ++x) {
                const auto t = engine.world_map().tile(x, y);
                const RGBA c = (t == OverworldTile::Ocean) ? RGBA{0, 32, 128, 255}
                             : (t == OverworldTile::Coast) ? RGBA{0, 170, 64, 255}
                                                           : RGBA{170, 120, 48, 255};
                fb.fill_rect({wx + x * 4, wy + y * 4, 4, 4}, c);
            }
        }
        for (const auto& lm : engine.landmarks()) {
            fb.fill_rect({wx + lm.wx * 4, wy + lm.wy * 4, 4, 4}, {255, 85, 85, 255});
        }
        fb.fill_rect({wx + engine.world_x() * 4, wy + engine.world_y() * 4, 4, 4}, {255, 255, 85, 255});
        fb.stroke_rect({wx, wy, 256, 256}, {128, 128, 128, 255});
    }
}

void DungeonRenderer::render_sprite_viewer(Framebuffer& fb, const GameEngine& engine) const {
    const FontBank* med_font = pick_med_font(engine);
    fb.draw_text(12, 8, "SPRITE VIEWER (LEFT/RIGHT: IMG, UP/DOWN: FILE, P: EXIT)", {255, 255, 85, 255}, med_font, 1);
    const auto& cols = engine.sprite_collections();
    if (cols.empty()) return;
    const auto& col = cols[engine.sprite_archive_idx()];
    const auto& img = col.archive.images[engine.sprite_idx()];
    fb.draw_text(12, 26, col.label + "  IMAGE " + std::to_string(engine.sprite_idx() + 1) +
                         " OF " + std::to_string(col.archive.images.size()), {85, 255, 255, 255}, med_font, 1);
    const Rect dst{192, 60, 256, 200};
    fb.fill_rect(dst, {16, 16, 28, 255});
    fb.blit_pic(img, dst, true, &engine.active_palette());
    fb.stroke_rect(dst, {128, 128, 128, 255});
}

void DungeonRenderer::render_help_overlay(Framebuffer& fb, const GameEngine& engine) const {
    const FontBank* med_font = pick_med_font(engine);
    fb.draw_text(12, 8, "HELP VIEWER (LEFT/RIGHT: PAGE, H: EXIT)", {255, 255, 85, 255}, med_font, 1);
    const auto& docs = engine.help_docs();
    if (docs.empty()) return;
    const auto& doc = docs[engine.help_idx()];
    fb.draw_text(12, 26, doc.filename + " (" + std::to_string(engine.help_idx() + 1) +
                         "/" + std::to_string(docs.size()) + ")", {85, 255, 255, 255}, med_font, 1);
    int y = 46;
    for (const auto& line : doc.lines) {
        fb.draw_text(16, y, line.text, line.color, med_font, 1);
        y += 12;
        if (y > 384) break;
    }
}

void DungeonRenderer::render_character_create(Framebuffer& fb, const GameEngine& engine) const {
    const FontBank* med_font = pick_med_font(engine);
    const auto& ch = engine.player();
    fb.draw_text(20, 16, "CHARACTER CREATION (LEFT/RIGHT RACE, UP/DOWN CLASS, R REROLL, ENTER START)",
                 {255, 255, 85, 255}, pick_small_font(engine), 1);
    fb.draw_text(40, 60, "HERO: " + ch.name, {85, 255, 255, 255}, med_font, 1);
    fb.draw_text(40, 84, std::string("RACE: ") + race_name(ch.race), {85, 255, 85, 255}, med_font, 1);
    fb.draw_text(40, 104, std::string("CLASS: ") + class_name(ch.char_class), {85, 255, 85, 255}, med_font, 1);
    fb.draw_text(40, 140, "STR: " + std::to_string(ch.stats.str) + "   INT: " + std::to_string(ch.stats.intel), {255, 255, 255, 255}, med_font, 1);
    fb.draw_text(40, 160, "WIZ: " + std::to_string(ch.stats.wiz) + "   CON: " + std::to_string(ch.stats.con), {255, 255, 255, 255}, med_font, 1);
    fb.draw_text(40, 180, "DEX: " + std::to_string(ch.stats.dex) + "   LUCK: " + std::to_string(ch.stats.luck), {255, 255, 255, 255}, med_font, 1);
    fb.draw_text(40, 212, "HP: " + std::to_string(ch.max_hp) + "   SP: " + std::to_string(ch.max_sp), {255, 85, 85, 255}, med_font, 1);
}

void DungeonRenderer::render_shop_overlay(Framebuffer& fb, const GameEngine& engine) const {
    const FontBank* med_font = pick_med_font(engine);
    const ShopType st = engine.current_shop();
    fb.draw_text(12, 8, std::string("TOWN SHOP: ") + ShopSystem::shop_name(st) +
                        "  (1-6 SWITCH SHOP, UP/DOWN SELECT, ENTER BUY/USE, K EXIT)",
                 {255, 255, 85, 255}, pick_small_font(engine), 1);

    if (const PicImage* pic = engine.shop_picture(st)) {
        fb.blit_pic(*pic, {360, 40, 256, 200}, false, &engine.active_palette());
        fb.stroke_rect({360, 40, 256, 200}, {128, 128, 128, 255});
    }

    fb.draw_text(16, 28, "JEWELS: " + std::to_string(engine.wallet().jewel_pieces) +
                         " JP   BANK: " + std::to_string(engine.wallet().bank_jewels) + " JP",
                 {85, 255, 255, 255}, med_font, 1);

    int y = 56;
    if (st == ShopType::Inn) {
        fb.draw_text(20, y, "> PRESS ENTER TO REST & RESTORE FULL HP/SP", {85, 255, 85, 255}, med_font, 1);
    } else if (st == ShopType::Temple) {
        const char* svcs[] = {"HEAL WOUNDS", "CURE POISON/DISEASE", "RESTORE LEVEL", "BLESSING"};
        for (int i = 0; i < 4; ++i) {
            const RGBA col = (engine.list_cursor() % 4 == i) ? RGBA{255, 255, 85, 255} : RGBA{200, 200, 200, 255};
            fb.draw_text(20, y + i * 18, std::string(engine.list_cursor() % 4 == i ? "> " : "  ") + svcs[i], col, med_font, 1);
        }
    } else if (st == ShopType::Bank) {
        const char* ops[] = {"EXCHANGE ALL STONES TO JEWEL PIECES", "DEPOSIT 10 JP", "WITHDRAW 10 JP"};
        for (int i = 0; i < 3; ++i) {
            const RGBA col = (engine.list_cursor() % 3 == i) ? RGBA{255, 255, 85, 255} : RGBA{200, 200, 200, 255};
            fb.draw_text(20, y + i * 18, std::string(engine.list_cursor() % 3 == i ? "> " : "  ") + ops[i], col, med_font, 1);
        }
    } else {
        const auto items = ShopSystem::listings_for(st, std::max(1, engine.dungeon_level() + 1));
        for (size_t i = 0; i < items.size() && i < 12; ++i) {
            const bool sel = (engine.list_cursor() % std::max<int>(1, static_cast<int>(items.size())) == static_cast<int>(i));
            const RGBA col = sel ? RGBA{255, 255, 85, 255} : RGBA{200, 200, 200, 255};
            fb.draw_text(20, y + static_cast<int>(i) * 16,
                         std::string(sel ? "> " : "  ") + items[i].name + " - " + std::to_string(items[i].price_jp) + " JP",
                         col, med_font, 1);
        }
    }
    fb.draw_text(16, 368, engine.status_message(), {85, 255, 85, 255}, med_font, 1);
}

void DungeonRenderer::render_spellbook_overlay(Framebuffer& fb, const GameEngine& engine) const {
    const FontBank* med_font = pick_med_font(engine);
    fb.draw_text(12, 8, "SPELLBOOK (UP/DOWN: SELECT, ENTER: CAST, C: EXIT) SP:" +
                        std::to_string(engine.player().sp) + "/" + std::to_string(engine.player().max_sp),
                 {255, 255, 85, 255}, pick_small_font(engine), 1);
    const auto& sp = engine.spell_system().spells();
    if (sp.empty()) return;
    const int cur = engine.list_cursor() % static_cast<int>(sp.size());
    const int start = std::max(0, cur - 8);
    int y = 32;
    for (int i = start; i < static_cast<int>(sp.size()) && y < 340; ++i) {
        const bool sel = (i == cur);
        fb.draw_text(16, y, std::string(sel ? "> " : "  ") + sp[i].name +
                            " [" + spell_category_name(sp[i].category) + " SP:" + std::to_string(sp[i].sp_cost) + "]",
                     sel ? RGBA{255, 255, 85, 255} : RGBA{180, 220, 255, 255}, med_font, 1);
        y += 14;
    }
    fb.draw_text(16, 368, engine.status_message(), {85, 255, 85, 255}, med_font, 1);
}

void DungeonRenderer::render_inventory_overlay(Framebuffer& fb, const GameEngine& engine) const {
    const FontBank* med_font = pick_med_font(engine);
    fb.draw_text(12, 8, "POCKETS / INVENTORY (UP/DOWN: SELECT, ENTER: USE/EQUIP, L: DROP, I: EXIT)",
                 {255, 255, 85, 255}, pick_small_font(engine), 1);
    fb.draw_text(16, 26, "WALLET: " + std::to_string(engine.wallet().jewel_pieces) + " JP, " +
                         std::to_string(engine.wallet().gold_stones) + "G, " +
                         std::to_string(engine.wallet().silver_stones) + "S, " +
                         std::to_string(engine.wallet().copper_stones) + "C",
                 {85, 255, 255, 255}, med_font, 1);
    const auto& items = engine.inventory().items();
    int y = 52;
    for (size_t i = 0; i < items.size() && y < 340; ++i) {
        const bool sel = (engine.list_cursor() % std::max<int>(1, static_cast<int>(items.size())) == static_cast<int>(i));
        std::string extra;
        if (items[i].kind == ItemKind::Wand) extra = " [" + std::to_string(items[i].charges) + " CHG]";
        fb.draw_text(16, y, std::string(sel ? "> " : "  ") + items[i].name +
                            " (" + item_kind_name(items[i].kind) + ")" + extra,
                     sel ? RGBA{255, 255, 85, 255} : RGBA{220, 220, 220, 255}, med_font, 1);
        y += 14;
    }
    fb.draw_text(16, 368, engine.status_message(), {85, 255, 85, 255}, med_font, 1);
}

void DungeonRenderer::render_section_info_overlay(Framebuffer& fb, const GameEngine& engine) const {
    const FontBank* med_font = pick_med_font(engine);
    const int sec = engine.section_idx();
    fb.draw_text(12, 8, "SECTION " + std::to_string(sec + 1) + " MONSTER INFO (LEFT/RIGHT: SECTION, S: EXIT)",
                 {255, 255, 85, 255}, pick_small_font(engine), 1);
    int y = 30;
    for (const auto& line : wrap_text(engine.monster_db().section_intro(sec), 60)) {
        fb.draw_text(16, y, line, {85, 255, 255, 255}, med_font, 1);
        y += 12;
    }
    y += 8;
    for (const auto& mt : engine.monster_db().section_info(sec)) {
        fb.draw_text(16, y, mt.name + " (LVL " + std::to_string(mt.level) + " HP:" + std::to_string(mt.max_hp) +
                            " EXP:" + std::to_string(mt.exp_value) + ")", {255, 85, 85, 255}, med_font, 1);
        y += 14;
        for (const auto& dl : wrap_text(mt.description, 60)) {
            fb.draw_text(24, y, dl, {200, 200, 200, 255}, pick_small_font(engine), 1);
            y += 10;
        }
        y += 6;
        if (y > 370) break;
    }
}

void DungeonRenderer::render_wilderness_overlay(Framebuffer& fb, const GameEngine& engine) const {
    const FontBank* med_font = pick_med_font(engine);
    fb.draw_text(12, 8, "GREAT OUTDOORS - WORLDMAP.BIN (ARROWS: WALK, ENTER: ENTER LANDMARK, O: RETURN)",
                 {255, 255, 85, 255}, pick_small_font(engine), 1);
    const int ox = 20, oy = 32, cs = 5;
    for (int y = 0; y < WorldMap::kHeight; ++y) {
        for (int x = 0; x < WorldMap::kWidth; ++x) {
            const auto t = engine.world_map().tile(x, y);
            const RGBA c = (t == OverworldTile::Ocean) ? RGBA{0, 48, 160, 255}
                         : (t == OverworldTile::Coast) ? RGBA{32, 180, 64, 255}
                                                       : RGBA{180, 128, 48, 255};
            fb.fill_rect({ox + x * cs, oy + y * cs, cs, cs}, c);
        }
    }
    for (const auto& lm : engine.landmarks()) {
        const RGBA c = (lm.kind == LandmarkKind::Town) ? RGBA{255, 255, 255, 255}
                     : (lm.kind == LandmarkKind::Shrine) ? RGBA{85, 255, 255, 255}
                                                         : RGBA{255, 64, 64, 255};
        fb.fill_rect({ox + lm.wx * cs, oy + lm.wy * cs, cs, cs}, c);
    }
    fb.fill_rect({ox + engine.world_x() * cs, oy + engine.world_y() * cs, cs, cs}, {255, 255, 85, 255});
    fb.stroke_rect({ox, oy, WorldMap::kWidth * cs, WorldMap::kHeight * cs}, {160, 160, 160, 255});

    // Landmark legend on the right
    int ly = 40;
    fb.draw_text(356, 26, "WORLD LANDMARKS:", {85, 255, 255, 255}, med_font, 1);
    for (const auto& lm : engine.landmarks()) {
        fb.draw_text(356, ly, lm.name + " (" + std::to_string(lm.wx) + "," + std::to_string(lm.wy) + ")",
                     {220, 220, 220, 255}, pick_small_font(engine), 1);
        ly += 14;
    }
    fb.draw_text(16, 368, engine.status_message(), {85, 255, 255, 255}, med_font, 1);
}

void DungeonRenderer::render_victory_overlay(Framebuffer& fb, const GameEngine& engine) const {
    const FontBank* med_font = pick_med_font(engine);
    fb.fill_rect({40, 40, 560, 320}, {16, 24, 48, 255});
    fb.stroke_rect({40, 40, 560, 320}, {255, 255, 85, 255});
    fb.draw_text(140, 72, "CONGRATULATIONS! YOU CONQUERED THE DUNGEON!", {255, 255, 85, 255}, med_font, 1);
    fb.draw_text(140, 110, "HERO: " + engine.player().name, {85, 255, 255, 255}, med_font, 1);
    fb.draw_text(140, 134, "FINAL LEVEL: " + std::to_string(engine.player().level) +
                          "   EXP: " + std::to_string(engine.player().exp), {85, 255, 85, 255}, med_font, 1);
    fb.draw_text(140, 158, "DEEPEST FLOOR: " + std::to_string(engine.deepest_level()) +
                          "   TURNS: " + std::to_string(engine.turns()), {255, 255, 255, 255}, med_font, 1);
    fb.draw_text(140, 210, "PRESS ESC TO CONTINUE EXPLORING OR Q TO SAVE AND QUIT.", {200, 200, 200, 255}, pick_small_font(engine), 1);
}

void DungeonRenderer::render_launcher_overlay(Framebuffer& fb, const GameEngine& engine) const {
    const FontBank* med_font = pick_med_font(engine);
    fb.draw_text(24, 16, "OPENMORAFFS GAME LAUNCHER (UP/DOWN SELECT, ENTER OR CLICK TO PLAY)",
                 {255, 255, 85, 255}, pick_small_font(engine), 1);
    const auto& installs = engine.launcher_installs();
    if (installs.empty()) {
        fb.draw_text(24, 60, "NO MORAFF GAMES FOUND. PASS <GAME-DIR> OR SET OPENMORAFFS_GAME_DIR.",
                     {255, 85, 85, 255}, med_font, 1);
        return;
    }
    int y = 60;
    for (size_t i = 0; i < installs.size(); ++i) {
        const bool sel = (engine.list_cursor() % static_cast<int>(installs.size()) == static_cast<int>(i));
        fb.draw_text(24, y, std::string(sel ? "> " : "  ") + installs[i].display_name +
                            " [" + installs[i].root_dir.string() + "]",
                     sel ? RGBA{255, 255, 85, 255} : RGBA{180, 230, 255, 255}, med_font, 1);
        y += 20;
    }
}

} // namespace openmoraffs
