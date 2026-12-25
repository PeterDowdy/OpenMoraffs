#pragma once

#include "openmoraffs/assets/dung_loader.hpp"
#include "openmoraffs/assets/fnt_loader.hpp"
#include "openmoraffs/assets/pic_loader.hpp"
#include "openmoraffs/assets/revenge_loader.hpp"
#include "openmoraffs/assets/text_loader.hpp"
#include "openmoraffs/assets/worldmap_loader.hpp"
#include "openmoraffs/audio/pc_speaker.hpp"
#include "openmoraffs/core/game_detect.hpp"
#include "openmoraffs/game/character.hpp"
#include "openmoraffs/game/combat.hpp"
#include "openmoraffs/game/items.hpp"
#include "openmoraffs/game/monsters.hpp"
#include "openmoraffs/game/persistence.hpp"
#include "openmoraffs/game/revenge_data.hpp"
#include "openmoraffs/game/shops.hpp"
#include "openmoraffs/game/spells.hpp"
#include "openmoraffs/game/world_features.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

namespace openmoraffs {

enum class UiMode {
    Dungeon,
    ExpandedMap,
    SpriteViewer,
    HelpViewer,
    CharacterCreate,
    Shop,
    Spellbook,
    InventoryView,
    SectionInfo,
    Wilderness,
    ZoomView,
    Victory,
    Launcher,
};

struct SpriteCollection {
    std::string label;
    PicArchive archive;
};

struct CombatVfx {
    RGBA color{255, 85, 85, 255};
    int frames_remaining = 0;
    std::string banner;
};

class GameEngine {
public:
    bool load_game_directory(const std::filesystem::path& dir);
    void enter_launcher(const std::vector<GameInstall>& discovered);
    bool launch_selected_install();

    // Core movement, exploration & dungeon actions
    bool try_move(Direction dir);
    bool ascend_level();
    bool descend_level();
    bool dig_tunnel(Direction dir); // Unforgiven 'T' command
    void search_secrets();          // 'E' command
    void toggle_wilderness();
    bool enter_wilderness_landmark();

    // Combat & targeting
    void select_target_direction(Direction dir);
    bool fight_target(); // 'F' command
    void tick_vfx();

    // Equipment, inventory & magic
    void cycle_weapon();      // 'W'
    void cycle_armor();       // 'A'
    void drop_selected_item();// 'L'
    bool use_selected_item(); // 'Enter' in Inventory (scrolls, wands, potions, equip)
    void cast_quick_prep_spell(); // '1'
    bool cast_spell_at_index(int index); // 'C' menu

    // Town shops
    void open_shop(ShopType type);
    void shop_action(int option_index);

    // Character creation & reroll
    void reroll_character();
    void set_creation_race(int delta);
    void set_creation_class(int delta);
    void confirm_character();

    // Save / Load & Config
    bool quick_save(const std::filesystem::path& save_path = "openmoraffs_save.sav") const;
    bool quick_load(const std::filesystem::path& save_path = "openmoraffs_save.sav");
    void toggle_sound();
    void toggle_textured_walls();
    void cycle_brick_speed();
    void cycle_video_mode();

    // Mouse interaction (logical 640x400 coordinates)
    bool handle_click(int lx, int ly);

    // UI mode & cursor navigation
    void toggle_mode(UiMode target);
    void toggle_zoom(Direction dir);
    void next_sprite(int delta);
    void next_sprite_archive(int delta);
    void next_help_page(int delta);
    void next_list_cursor(int delta);
    void next_section(int delta);

    // Accessors
    const GameInstall& install() const { return install_; }
    const std::vector<GameInstall>& launcher_installs() const { return launcher_installs_; }
    const DungeonMap& dungeon() const { return dungeon_; }
    const DungeonFeatures& dungeon_features() const { return features_; }
    const WorldMap& world_map() const { return world_map_; }
    const std::vector<WildernessLandmark>& landmarks() const { return landmarks_; }
    const FontFile& font() const { return font_; }
    const Character& player() const { return player_; }
    const StatusEffects& status() const { return status_; }
    const Wallet& wallet() const { return wallet_; }
    const Inventory& inventory() const { return inventory_; }
    const SpellSystem& spell_system() const { return spell_system_; }
    const std::vector<ActiveSpellEffect>& active_spells() const { return active_spells_; }
    const MonsterDatabase& monster_db() const { return monster_db_; }
    const std::array<std::optional<MonsterInstance>, 4>& adjacent_monsters() const { return adj_monsters_; }
    const std::vector<SpriteCollection>& sprite_collections() const { return sprites_; }
    const std::vector<HelpDocument>& help_docs() const { return help_docs_; }
    const std::vector<SpellEntry>& spells() const { return spells_; }
    const std::vector<std::string>& hints() const { return hints_; }
    const std::vector<std::string>& milestones() const { return milestones_; }
    const std::vector<RevengeHighScore>& high_scores() const { return high_scores_; }
    const std::string& review_banner() const { return review_banner_; }
    const CombatVfx& vfx() const { return vfx_; }
    const EngineConfig& config() const { return config_; }
    PcSpeaker& speaker() { return speaker_; }

    const std::array<RGBA, 32>& active_palette() const {
        return palette_for_game(static_cast<int>(install_.id));
    }

    const PicImage* wall_texture() const;
    const PicImage* door_texture() const;
    const PicImage* ladder_up_sprite() const { return ladder_up_.empty() ? nullptr : &ladder_up_; }
    const PicImage* ladder_down_sprite() const { return ladder_down_.empty() ? nullptr : &ladder_down_; }
    const PicImage* monster_sprite(const MonsterInstance& m) const;
    const PicImage* shop_picture(ShopType type) const;

    int player_x() const { return px_; }
    int player_y() const { return py_; }
    int dungeon_level() const { return level_; }
    int deepest_level() const { return deepest_level_; }
    int world_x() const { return wx_; }
    int world_y() const { return wy_; }
    int turns() const { return turns_; }
    Direction target_dir() const { return target_dir_; }
    Direction zoom_dir() const { return zoom_dir_; }
    UiMode ui_mode() const { return ui_mode_; }
    ShopType current_shop() const { return current_shop_; }
    int sprite_archive_idx() const { return sprite_archive_idx_; }
    int sprite_idx() const { return sprite_idx_; }
    int help_idx() const { return help_idx_; }
    int list_cursor() const { return list_cursor_; }
    int section_idx() const { return section_idx_; }
    const std::string& status_message() const { return status_message_; }

    bool is_explored(int level, int x, int y) const;
    bool has_ladder_up(int level, int x, int y) const;
    bool has_ladder_down(int level, int x, int y) const;
    bool is_cell_dug(int level, int x, int y) const;

private:
    void mark_explored(int level, int x, int y);
    void place_level_ladders();
    void advance_turn();
    void maybe_spawn_monster();
    void init_starting_equipment();
    void trigger_vfx(RGBA color, int frames, const std::string& banner);
    void check_milestone_or_victory(bool boss_defeated);
    int effective_armor_ac() const;
    int effective_armor_weight() const;

    GameInstall install_;
    std::vector<GameInstall> launcher_installs_;
    DungeonMap dungeon_;
    DungeonFeatures features_;
    WorldMap world_map_;
    std::vector<WildernessLandmark> landmarks_;
    FontFile font_;
    RevengeAssets revenge_assets_;
    std::vector<SpriteCollection> sprites_;
    std::vector<HelpDocument> help_docs_;
    std::vector<SpellEntry> spells_;
    std::vector<std::string> hints_;
    std::vector<std::string> milestones_;
    std::vector<RevengeHighScore> high_scores_;
    std::string review_banner_;

    std::vector<PicImage> wall_textures_;
    std::vector<PicImage> door_textures_;
    PicImage ladder_up_;
    PicImage ladder_down_;

    Character player_;
    StatusEffects status_;
    Wallet wallet_;
    Inventory inventory_;
    SpellSystem spell_system_;
    std::vector<ActiveSpellEffect> active_spells_;
    MonsterDatabase monster_db_;
    std::array<std::optional<MonsterInstance>, 4> adj_monsters_;
    CombatVfx vfx_;

    EngineConfig config_;
    PcSpeaker speaker_;
    uint32_t rng_seed_ = 19910501;

    int level_ = 0;
    int deepest_level_ = 0;
    int px_ = 8;
    int py_ = 8;
    int wx_ = 12;
    int wy_ = 12;
    int turns_ = 0;
    int age_days_ = 0;
    Direction target_dir_ = Direction::North;
    Direction zoom_dir_ = Direction::North;

    std::vector<uint8_t> explored_;
    std::vector<std::pair<int, int>> ladder_up_pos_;
    std::vector<std::pair<int, int>> ladder_down_pos_;
    std::vector<std::tuple<int, int, int>> dug_cells_;

    UiMode ui_mode_ = UiMode::Dungeon;
    ShopType current_shop_ = ShopType::Store;
    int sprite_archive_idx_ = 0;
    int sprite_idx_ = 0;
    int help_idx_ = 0;
    int list_cursor_ = 0;
    int section_idx_ = 0;
    std::string status_message_;
};

} // namespace openmoraffs
