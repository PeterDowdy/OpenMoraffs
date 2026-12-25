#pragma once

#include "openmoraffs/game/engine.hpp"
#include "openmoraffs/render/framebuffer.hpp"

namespace openmoraffs {

class DungeonRenderer {
public:
    static constexpr int kLogicalWidth = 640;
    static constexpr int kLogicalHeight = 400;

    void render(Framebuffer& fb, const GameEngine& engine) const;

private:
    void render_viewport(Framebuffer& fb, const GameEngine& engine,
                         Direction dir, Rect vp) const;
    void render_automap(Framebuffer& fb, const GameEngine& engine, Rect area) const;
    void render_hud(Framebuffer& fb, const GameEngine& engine) const;
    void render_command_buttons(Framebuffer& fb, const GameEngine& engine) const;
    void render_map_overlay(Framebuffer& fb, const GameEngine& engine) const;
    void render_sprite_viewer(Framebuffer& fb, const GameEngine& engine) const;
    void render_help_overlay(Framebuffer& fb, const GameEngine& engine) const;
    void render_character_create(Framebuffer& fb, const GameEngine& engine) const;
    void render_shop_overlay(Framebuffer& fb, const GameEngine& engine) const;
    void render_spellbook_overlay(Framebuffer& fb, const GameEngine& engine) const;
    void render_inventory_overlay(Framebuffer& fb, const GameEngine& engine) const;
    void render_section_info_overlay(Framebuffer& fb, const GameEngine& engine) const;
    void render_wilderness_overlay(Framebuffer& fb, const GameEngine& engine) const;
    void render_victory_overlay(Framebuffer& fb, const GameEngine& engine) const;
    void render_launcher_overlay(Framebuffer& fb, const GameEngine& engine) const;
};

} // namespace openmoraffs
