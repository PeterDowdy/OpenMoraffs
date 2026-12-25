#include "openmoraffs/game/engine.hpp"

#include <algorithm>

namespace openmoraffs {

namespace {

uint32_t next_rng(uint32_t& s) {
    s = s * 1664525u + 1013904223u;
    return s;
}

} // namespace

void GameEngine::enter_launcher(const std::vector<GameInstall>& discovered) {
    launcher_installs_ = discovered;
    ui_mode_ = UiMode::Launcher;
    list_cursor_ = 0;
    status_message_ = discovered.empty()
                          ? "NO MORAFF GAMES FOUND. PASS <GAME-DIR> OR SET OPENMORAFFS_GAME_DIR."
                          : "SELECT A MORAFF GAME WITH UP/DOWN AND PRESS ENTER.";
}

bool GameEngine::launch_selected_install() {
    if (launcher_installs_.empty()) return false;
    const int idx = list_cursor_ % static_cast<int>(launcher_installs_.size());
    return load_game_directory(launcher_installs_[idx].root_dir);
}

bool GameEngine::load_game_directory(const std::filesystem::path& dir) {
    install_ = detect_game_install(dir);
    if (install_.id == GameId::Unknown) {
        status_message_ = "NO MORAFF GAME DETECTED IN DIRECTORY.";
        return false;
    }

    sprites_.clear();
    wall_textures_.clear();
    door_textures_.clear();
    ladder_up_ = {};
    ladder_down_ = {};
    help_docs_.clear();
    spells_.clear();
    hints_.clear();
    milestones_.clear();
    landmarks_.clear();
    review_banner_.clear();
    adj_monsters_.fill(std::nullopt);
    active_spells_.clear();
    dug_cells_.clear();
    status_ = StatusEffects{};
    vfx_ = CombatVfx{};
    turns_ = 0;
    age_days_ = 0;
    deepest_level_ = 0;
    ui_mode_ = UiMode::Dungeon;

    if (install_.id == GameId::MoraffsRevenge) {
        revenge_assets_ = load_revenge_assets(dir);
        dungeon_ = revenge_to_dungeon_map(revenge_assets_);
        help_docs_ = revenge_assets_.help_docs;
        monster_db_.load_revenge_defaults();
        spells_ = revenge_default_spells();
        spell_system_.load_from_entries(spells_);
        if (const auto rev = install_.find_file_ci("REVIEW.1"); !rev.empty()) {
            review_banner_ = load_review_banner(rev);
        }
        high_scores_ = load_revenge_high_scores("openmoraffs_revenge_scores.txt");

        PicArchive near_arch;
        near_arch.source_name = "4.NUM (CGA NEAR)";
        for (size_t i = 1; i < revenge_assets_.sprites.near_primary.size(); ++i) {
            if (!revenge_assets_.sprites.near_primary[i].scale_large.empty()) {
                near_arch.images.push_back(revenge_assets_.sprites.near_primary[i].scale_large);
            }
        }
        if (!near_arch.images.empty()) sprites_.push_back({"4.NUM", std::move(near_arch)});

        PicArchive far_arch;
        far_arch.source_name = "6.NUM (CGA FAR)";
        for (size_t i = 1; i < revenge_assets_.sprites.far_primary.size(); ++i) {
            if (!revenge_assets_.sprites.far_primary[i].scale_large.empty()) {
                far_arch.images.push_back(revenge_assets_.sprites.far_primary[i].scale_large);
            }
        }
        if (!far_arch.images.empty()) sprites_.push_back({"6.NUM", std::move(far_arch)});
    } else {
        std::filesystem::path dung_path = install_.find_file_ci("DUNG.BIN");
        if (dung_path.empty()) dung_path = install_.find_file_ci("UNFDUNG.BIN");
        if (!dung_path.empty()) dungeon_ = load_dungeon_map(dung_path);

        if (const auto wm_path = install_.find_file_ci("WORLDMAP.BIN"); !wm_path.empty()) {
            world_map_ = load_world_map(wm_path);
            landmarks_ = generate_wilderness_landmarks(world_map_);
            if (!landmarks_.empty()) {
                wx_ = landmarks_[0].wx;
                wy_ = landmarks_[0].wy;
            }
        }

        if (const auto fnt_path = install_.find_file_ci("320X200.FNT"); !fnt_path.empty()) {
            font_ = load_font_file(fnt_path);
        }

        auto try_load_pic = [&](const std::string& filename) {
            const auto p = install_.find_file_ci(filename);
            if (p.empty()) return;
            try {
                PicArchive arch = load_pic_archive(p);
                if (!arch.images.empty()) {
                    sprites_.push_back(SpriteCollection{p.filename().string(), std::move(arch)});
                }
            } catch (...) {
            }
        };

        try_load_pic("WORLD.PIC");
        try_load_pic("SWORLD.PIC"); // Moraff's World Beginner's Version (1993)
        try_load_pic("WALL.PIC");
        try_load_pic("UFMON.PIC");
        for (int i = 1; i <= 20; ++i) try_load_pic("UFMON" + std::to_string(i) + ".PIC");
        for (int i = 1; i <= 4; ++i)  try_load_pic("UFWALL" + std::to_string(i) + ".PIC");
        try_load_pic("OVERLAY.PIC");
        try_load_pic("ARMOURY.PIC");
        try_load_pic("WEAPONRY.PIC");
        try_load_pic("INN.PIC");
        try_load_pic("TEMPLE.PIC");
        try_load_pic("BANK.PIC");
        try_load_pic("STORE.PIC");

        for (const auto& sc : sprites_) {
            if (sc.label == "WALL.PIC" || sc.label.rfind("UFWALL", 0) == 0) {
                if (sc.archive.images.size() >= 2) {
                    door_textures_.push_back(sc.archive.images[0].transposed());
                    wall_textures_.push_back(sc.archive.images[1].transposed());
                }
            }
            if ((sc.label == "WORLD.PIC" || sc.label == "SWORLD.PIC" || sc.label == "UFMON.PIC") &&
                sc.archive.images.size() >= 2 && ladder_up_.empty()) {
                ladder_up_ = sc.archive.images[0];
                ladder_down_ = sc.archive.images[1];
            }
        }

        if (install_.id == GameId::DungeonsOfTheUnforgiven) {
            const auto md = install_.find_file_ci("MD.BIN");
            if (md.empty() || !monster_db_.load_unforgiven_md_bin(md)) {
                monster_db_.load_world_defaults();
            }
            if (const auto uh2 = install_.find_file_ci("UH2.BIN"); !uh2.empty()) {
                milestones_ = load_unforgiven_milestones(uh2);
            }
        } else {
            monster_db_.load_world_defaults();
        }

        const std::string ext = (install_.id == GameId::DungeonsOfTheUnforgiven) ? ".UHP" : ".HLP";
        for (int i = 0; i <= 29; ++i) {
            const auto hp = install_.find_file_ci(std::to_string(i) + ext);
            if (!hp.empty()) help_docs_.push_back(load_help_document(hp));
        }
        if (const auto sp = install_.find_file_ci(install_.id == GameId::DungeonsOfTheUnforgiven ? "USPELLS.HLP" : "SPELLS.HLP"); !sp.empty()) {
            spells_ = load_spells_help(sp);
            spell_system_.load_from_entries(spells_);
        }
        if (const auto hp = install_.find_file_ci(install_.id == GameId::DungeonsOfTheUnforgiven ? "UH.BIN" : "H.BIN"); !hp.empty()) {
            hints_ = load_hints(hp);
        }
    }

    features_.populate(dungeon_);

    player_ = roll_character(Race::Ogre, CharacterClass::Fighter, rng_seed_);
    if (install_.id == GameId::MoraffsWorldBeginners) {
        player_.max_hp += 15;
        player_.hp = player_.max_hp;
        wallet_.jewel_pieces = 50;
    } else {
        wallet_.jewel_pieces = 25;
    }
    player_.jewel_pieces = wallet_.jewel_pieces;
    init_starting_equipment();

    explored_.assign(static_cast<size_t>(DungeonMap::kMaxLevels) * DungeonMap::kLevelHeight * DungeonMap::kWidth, 0);
    place_level_ladders();

    level_ = 0;
    auto [sx, sy] = dungeon_.find_start_cell(level_);
    px_ = sx;
    py_ = sy;
    mark_explored(level_, px_, py_);

    config_.last_game_dir = dir.string();
    status_message_ = (install_.id == GameId::MoraffsWorldBeginners)
                          ? "BEGINNER'S VERSION: BONUS HP & GEAR GRANTED! USE ARROWS TO EXPLORE."
                          : "OBJECTIVE: EXPLORE THE DUNGEON! F FIGHT, C SPELLS, E SEARCH, K SHOPS.";
    return true;
}

void GameEngine::init_starting_equipment() {
    inventory_ = Inventory(20);
    inventory_.add_item(make_weapon_item(0, 0)); // Fist
    if (Inventory::can_equip_weapon(player_.char_class, 1)) {
        inventory_.add_item(make_weapon_item(1, install_.id == GameId::MoraffsWorldBeginners ? 1 : 0));
    }
    inventory_.add_item(make_armor_item(0, 0)); // Skin
    if (Inventory::can_equip_armor(player_.char_class, 1)) {
        inventory_.add_item(make_armor_item(1, 0)); // Leather
    }
    inventory_.add_item(make_pickaxe_item());
    // Starting scroll & wand so players can immediately test scroll reading and wand zapping
    inventory_.add_item(make_scroll_item(0, "CURE SCROLL", 20));
    inventory_.add_item(make_wand_item(1, "SPARK WAND", 5, 60));

    for (const auto& item : inventory_.items()) {
        if (item.kind == ItemKind::Weapon && Inventory::can_equip_weapon(player_.char_class, item.def_id)) {
            inventory_.equip_weapon(player_.char_class, item.instance_id);
        } else if (item.kind == ItemKind::Armor && Inventory::can_equip_armor(player_.char_class, item.def_id)) {
            inventory_.equip_armor(player_.char_class, item.instance_id);
        }
    }
}

void GameEngine::trigger_vfx(RGBA color, int frames, const std::string& banner) {
    vfx_.color = color;
    vfx_.frames_remaining = frames;
    vfx_.banner = banner;
}

void GameEngine::tick_vfx() {
    if (vfx_.frames_remaining > 0) --vfx_.frames_remaining;
}

void GameEngine::place_level_ladders() {
    ladder_up_pos_.assign(DungeonMap::kMaxLevels, {-1, -1});
    ladder_down_pos_.assign(DungeonMap::kMaxLevels, {-1, -1});
    const int max_lvl = std::max(1, dungeon_.active_levels);
    for (int lvl = 0; lvl < max_lvl; ++lvl) {
        auto [sx, sy] = dungeon_.find_start_cell(lvl);
        ladder_up_pos_[lvl] = {sx, sy};
        int best_x = sx, best_y = sy, best_dist = -1;
        for (int y = 0; y < DungeonMap::kLevelHeight; ++y) {
            for (int x = 0; x < DungeonMap::kWidth; ++x) {
                if (!dungeon_.cell(lvl, x, y).is_carved()) continue;
                int dist = std::abs(x - sx) + std::abs(y - sy);
                if (dist > best_dist) {
                    best_dist = dist;
                    best_x = x;
                    best_y = y;
                }
            }
        }
        ladder_down_pos_[lvl] = {best_x, best_y};
    }
}

void GameEngine::mark_explored(int level, int x, int y) {
    if (!dungeon_.in_bounds(level, x, y)) return;
    const size_t idx = (static_cast<size_t>(level) * DungeonMap::kLevelHeight + y) * DungeonMap::kWidth + x;
    if (idx < explored_.size()) {
        if (explored_[idx] == 0 && player_.char_class == CharacterClass::Sage) player_.exp += 2;
        explored_[idx] = 1;
    }
}

bool GameEngine::is_explored(int level, int x, int y) const {
    if (!dungeon_.in_bounds(level, x, y)) return false;
    const size_t idx = (static_cast<size_t>(level) * DungeonMap::kLevelHeight + y) * DungeonMap::kWidth + x;
    return idx < explored_.size() && explored_[idx] != 0;
}

bool GameEngine::has_ladder_up(int level, int x, int y) const {
    if (level < 0 || level >= static_cast<int>(ladder_up_pos_.size())) return false;
    return ladder_up_pos_[level].first == x && ladder_up_pos_[level].second == y;
}

bool GameEngine::has_ladder_down(int level, int x, int y) const {
    if (level < 0 || level >= static_cast<int>(ladder_down_pos_.size())) return false;
    return ladder_down_pos_[level].first == x && ladder_down_pos_[level].second == y;
}

bool GameEngine::is_cell_dug(int level, int x, int y) const {
    for (const auto& t : dug_cells_) {
        if (std::get<0>(t) == level && std::get<1>(t) == x && std::get<2>(t) == y) return true;
    }
    return false;
}

const PicImage* GameEngine::wall_texture() const {
    if (wall_textures_.empty()) return nullptr;
    return &wall_textures_[static_cast<size_t>(level_) % wall_textures_.size()];
}

const PicImage* GameEngine::door_texture() const {
    if (door_textures_.empty()) return nullptr;
    return &door_textures_[static_cast<size_t>(level_) % door_textures_.size()];
}

const PicImage* GameEngine::monster_sprite(const MonsterInstance& m) const {
    if (sprites_.empty()) return nullptr;
    if (install_.id == GameId::DungeonsOfTheUnforgiven && m.sprite_archive_idx >= 1) {
        const std::string target = "UFMON" + std::to_string(m.sprite_archive_idx) + ".PIC";
        for (const auto& sc : sprites_) {
            if (sc.label == target && !sc.archive.images.empty()) {
                const size_t idx = static_cast<size_t>(std::max(0, m.sprite_idx)) % sc.archive.images.size();
                return &sc.archive.images[idx];
            }
        }
    }
    const auto& first = sprites_[0].archive.images;
    if (first.empty()) return nullptr;
    const size_t idx = static_cast<size_t>(std::max(0, m.sprite_idx)) % first.size();
    return &first[idx];
}

const PicImage* GameEngine::shop_picture(ShopType type) const {
    const std::string target = ShopSystem::shop_pic_filename(type);
    for (const auto& sc : sprites_) {
        if (sc.label == target && !sc.archive.images.empty()) {
            return &sc.archive.images[sc.archive.images.size() > 1 ? 1 : 0];
        }
    }
    return nullptr;
}

int GameEngine::effective_armor_ac() const {
    int ac = status_.shield_bonus + status_.body_armor_bonus + inventory_.ring_physical_bonus();
    if (const auto* arm = inventory_.equipped_armor()) {
        if (const auto* def = find_armor_def(arm->def_id)) ac += def->ac + arm->magic_bonus;
    }
    return ac;
}

int GameEngine::effective_armor_weight() const {
    if (const auto* arm = inventory_.equipped_armor()) {
        if (const auto* def = find_armor_def(arm->def_id)) return def->weight;
    }
    return 0;
}

void GameEngine::advance_turn() {
    ++turns_;
    if (turns_ % 100 == 0) ++age_days_;
    SpellSystem::tick_turn(active_spells_);
    if (status_.paralyzed_turns > 0) --status_.paralyzed_turns;
    if (status_.blind_turns > 0) --status_.blind_turns;
    if (status_.invisible_turns > 0) --status_.invisible_turns;
    if (status_.feather_turns > 0) --status_.feather_turns;

    bool in_combat = false;
    for (const auto& m : adj_monsters_) if (m && m->alive()) in_combat = true;
    if (!in_combat && turns_ % 6 == 0) {
        if (player_.hp < player_.max_hp && !status_.poisoned && !status_.diseased) ++player_.hp;
        if (player_.sp < player_.max_sp) ++player_.sp;
    }
}

void GameEngine::maybe_spawn_monster() {
    const int base_chance = (install_.id == GameId::MoraffsWorldBeginners) ? 18 : 28;
    if (level_ == 0 && (next_rng(rng_seed_) % 100) >= 12) return;
    if (status_.invisible_turns > 0 && (next_rng(rng_seed_) % 100) < 75) return;
    if (player_.char_class == CharacterClass::Sage && (next_rng(rng_seed_) % 100) < 40) return;

    if (static_cast<int>(next_rng(rng_seed_) % 100) < base_chance) {
        const Direction d = static_cast<Direction>(next_rng(rng_seed_) % 4);
        const int di = static_cast<int>(d);
        if (!adj_monsters_[di].has_value() &&
            dungeon_.effective_wall(level_, px_, py_, d) != WallType::Solid) {
            adj_monsters_[di] = monster_db_.spawn_for_level(level_, d, next_rng(rng_seed_));
            target_dir_ = d;
            status_message_ = "A LEVEL " + std::to_string(adj_monsters_[di]->level) + " " +
                              adj_monsters_[di]->name + " APPEARS TO THE " + dir_name(d) + "!";
            speaker_.play_sfx(SfxId::MonsterHit);
        }
    }
}

void GameEngine::check_milestone_or_victory(bool boss_defeated) {
    if (level_ > deepest_level_) {
        deepest_level_ = level_;
        if (!milestones_.empty()) {
            const size_t mi = std::min(milestones_.size() - 1, static_cast<size_t>(deepest_level_ / 5));
            status_message_ = milestones_[mi];
        }
    }
    if ((boss_defeated && level_ >= 19) || (level_ >= dungeon_.active_levels - 1 && boss_defeated)) {
        ui_mode_ = UiMode::Victory;
        speaker_.play_sfx(SfxId::LevelUp);
        if (install_.id == GameId::MoraffsRevenge) {
            record_revenge_high_score(high_scores_, {player_.name, race_name(player_.race), player_.level, player_.exp, deepest_level_});
            save_revenge_high_scores("openmoraffs_revenge_scores.txt", high_scores_);
        }
    }
}

bool GameEngine::try_move(Direction dir) {
    if (ui_mode_ == UiMode::Wilderness) {
        const int nx = wx_ + dir_dx(dir);
        const int ny = wy_ + dir_dy(dir);
        if (nx < 0 || nx >= WorldMap::kWidth || ny < 0 || ny >= WorldMap::kHeight ||
            world_map_.tile(nx, ny) == OverworldTile::Ocean) {
            speaker_.play_sfx(SfxId::Bump);
            status_message_ = "DEEP OCEAN BLOCKS YOUR PATH.";
            return false;
        }
        wx_ = nx;
        wy_ = ny;
        speaker_.play_sfx(SfxId::Step);
        advance_turn();
        for (const auto& lm : landmarks_) {
            if (lm.wx == wx_ && lm.wy == wy_) {
                status_message_ = "ARRIVED AT " + lm.name + "! PRESS ENTER TO ENTER.";
                return true;
            }
        }
        status_message_ = "WILDERNESS (" + std::to_string(wx_) + "," + std::to_string(wy_) + ") - " +
                          (world_map_.tile(wx_, wy_) == OverworldTile::Coast ? "COASTAL PLAINS" : "HIGHLANDS");
        return true;
    }

    if (ui_mode_ != UiMode::Dungeon && ui_mode_ != UiMode::ZoomView) return false;

    const int di = static_cast<int>(dir);
    if (adj_monsters_[di].has_value() && adj_monsters_[di]->alive()) {
        target_dir_ = dir;
        status_message_ = "TARGETING " + adj_monsters_[di]->name + " (" +
                          std::to_string(adj_monsters_[di]->hp) + " HP). PRESS F TO FIGHT!";
        speaker_.play_sfx(SfxId::MenuClick);
        return false;
    }

    const int nx = px_ + dir_dx(dir);
    const int ny = py_ + dir_dy(dir);
    if (!dungeon_.in_bounds(level_, nx, ny)) {
        speaker_.play_sfx(SfxId::Bump);
        status_message_ = "THE DUNGEON BOUNDARY STOPS YOU.";
        return false;
    }

    const WallType w = is_cell_dug(level_, nx, ny) ? WallType::Open
                                                   : dungeon_.effective_wall(level_, px_, py_, dir);
    if (w == WallType::Solid) {
        speaker_.play_sfx(SfxId::Bump);
        status_message_ = std::string("BLOCKED BY A SOLID STONE WALL TO THE ") + dir_name(dir) + " (T TO DIG).";
        return false;
    }

    px_ = nx;
    py_ = ny;
    adj_monsters_.fill(std::nullopt);
    mark_explored(level_, px_, py_);
    advance_turn();

    // Check special dungeon tiles (traps, pits, spinners, teleporters, fountains)
    const TrapOutcome trap = features_.step_on(level_, px_, py_, player_, rng_seed_);
    if (trap.triggered) {
        px_ = trap.new_x;
        py_ = trap.new_y;
        mark_explored(level_, px_, py_);
        status_message_ = trap.message;
        if (trap.hp_delta < 0) {
            trigger_vfx({255, 64, 64, 255}, 12, "TRAP! " + std::to_string(trap.hp_delta) + " HP");
            speaker_.play_sfx(SfxId::MonsterHit);
        } else if (trap.hp_delta > 0) {
            trigger_vfx({85, 255, 255, 255}, 12, "FOUNTAIN +" + std::to_string(trap.hp_delta) + " HP");
            speaker_.play_sfx(SfxId::Heal);
        } else {
            speaker_.play_sfx(SfxId::SpellCast);
        }
        return true;
    }

    if (w == WallType::Door) {
        speaker_.play_sfx(SfxId::Door);
        status_message_ = std::string("PASSED THROUGH A DOOR TO THE ") + dir_name(dir) + ".";
    } else if (w == WallType::Secret) {
        speaker_.play_sfx(SfxId::Door);
        status_message_ = std::string("SLIPPED THROUGH A SECRET PASSAGE TO THE ") + dir_name(dir) + "!";
    } else if (has_ladder_down(level_, px_, py_)) {
        speaker_.play_sfx(SfxId::Step);
        status_message_ = "LADDER GOING DOWN! PRESS D TO DESCEND.";
    } else if (has_ladder_up(level_, px_, py_)) {
        speaker_.play_sfx(SfxId::Step);
        status_message_ = (level_ == 0)
                              ? "TOWN LADDER! PRESS K FOR SHOPS OR O FOR WILDERNESS."
                              : "LADDER GOING UP! PRESS U TO ASCEND.";
    } else {
        speaker_.play_sfx(SfxId::Step);
        status_message_ = std::string("MOVED ") + dir_name(dir) + " TO (" +
                          std::to_string(px_) + "," + std::to_string(py_) + ") FLOOR " + std::to_string(level_) + ".";
    }

    maybe_spawn_monster();
    return true;
}

void GameEngine::search_secrets() {
    const int found = features_.reveal_secret_doors(dungeon_, level_, px_, py_);
    advance_turn();
    if (found > 0) {
        speaker_.play_sfx(SfxId::Heal);
        trigger_vfx({255, 255, 85, 255}, 10, "SECRET FOUND!");
        status_message_ = "SEARCH REVEALED " + std::to_string(found) + " SECRET PASSAGE(S) ADJACENT TO YOU!";
    } else {
        speaker_.play_sfx(SfxId::MenuClick);
        status_message_ = "YOU SEARCH THE WALLS BUT FIND NO SECRET DOORS HERE.";
    }
}

bool GameEngine::enter_wilderness_landmark() {
    if (ui_mode_ != UiMode::Wilderness) return false;
    for (const auto& lm : landmarks_) {
        if (lm.wx == wx_ && lm.wy == wy_) {
            if (lm.kind == LandmarkKind::Town) {
                open_shop(ShopType::Store);
                status_message_ = "ENTERED " + lm.name + " TOWN MARKET.";
            } else if (lm.kind == LandmarkKind::Shrine) {
                player_.hp = player_.max_hp;
                player_.sp = player_.max_sp;
                speaker_.play_sfx(SfxId::Heal);
                status_message_ = lm.name + " RESTORES YOUR HEALTH AND MAGIC!";
            } else {
                level_ = std::clamp(lm.target_dungeon_level, 0, std::max(0, dungeon_.active_levels - 1));
                auto [sx, sy] = dungeon_.find_start_cell(level_);
                px_ = sx;
                py_ = sy;
                mark_explored(level_, px_, py_);
                ui_mode_ = UiMode::Dungeon;
                speaker_.play_sfx(SfxId::Ladder);
                status_message_ = "ENTERED " + lm.name + " (DUNGEON LEVEL " + std::to_string(level_) + ")!";
            }
            return true;
        }
    }
    status_message_ = "NO LANDMARK AT (" + std::to_string(wx_) + "," + std::to_string(wy_) + ").";
    return false;
}

bool GameEngine::ascend_level() {
    if (level_ <= 0) {
        if (!world_map_.raw_bytes.empty()) {
            toggle_wilderness();
            return true;
        }
        status_message_ = "ALREADY ON THE TOP LEVEL (LEVEL 0).";
        return false;
    }
    --level_;
    auto [sx, sy] = dungeon_.find_start_cell(level_);
    px_ = sx;
    py_ = sy;
    adj_monsters_.fill(std::nullopt);
    mark_explored(level_, px_, py_);
    speaker_.play_sfx(SfxId::Ladder);
    status_message_ = "ASCENDED TO DUNGEON LEVEL " + std::to_string(level_) + ".";
    return true;
}

bool GameEngine::descend_level() {
    if (ui_mode_ == UiMode::Wilderness) {
        ui_mode_ = UiMode::Dungeon;
        speaker_.play_sfx(SfxId::Ladder);
        status_message_ = "RETURNED TO THE TOWN DUNGEON (LEVEL 0).";
        return true;
    }
    const int max_lvl = std::max(1, dungeon_.active_levels);
    if (level_ + 1 >= max_lvl) {
        status_message_ = "YOU HAVE REACHED THE DEEPEST CARVED LEVEL.";
        return false;
    }
    ++level_;
    auto [sx, sy] = dungeon_.find_start_cell(level_);
    px_ = sx;
    py_ = sy;
    adj_monsters_.fill(std::nullopt);
    mark_explored(level_, px_, py_);
    speaker_.play_sfx(SfxId::Ladder);
    status_message_ = "DESCENDED TO DUNGEON LEVEL " + std::to_string(level_) + ".";
    check_milestone_or_victory(false);
    return true;
}

bool GameEngine::dig_tunnel(Direction dir) {
    const int nx = px_ + dir_dx(dir);
    const int ny = py_ + dir_dy(dir);
    if (!dungeon_.in_bounds(level_, nx, ny)) {
        status_message_ = "CANNOT DIG PAST THE DUNGEON EDGE.";
        return false;
    }
    if (!is_cell_dug(level_, nx, ny)) dug_cells_.emplace_back(level_, nx, ny);

    const size_t cur_idx = static_cast<size_t>(level_ * DungeonMap::kLevelHeight + py_) * DungeonMap::kWidth + px_;
    const size_t nxt_idx = static_cast<size_t>(level_ * DungeonMap::kLevelHeight + ny) * DungeonMap::kWidth + nx;
    auto clear_wall = [&](size_t idx, Direction d) {
        if (idx >= dungeon_.raw_bytes.size()) return;
        const int shift = (d == Direction::North) ? 6 : (d == Direction::East) ? 4 : (d == Direction::South) ? 2 : 0;
        dungeon_.raw_bytes[idx] &= static_cast<uint8_t>(~(3u << shift));
    };
    clear_wall(cur_idx, dir);
    clear_wall(nxt_idx, dir_opposite(dir));

    speaker_.play_sfx(SfxId::TunnelDig);
    trigger_vfx({200, 160, 80, 255}, 8, "TUNNEL DUG!");
    advance_turn();
    status_message_ = std::string("DUG A TUNNEL TO THE ") + dir_name(dir) + "!";
    return true;
}

void GameEngine::toggle_wilderness() {
    if (world_map_.raw_bytes.empty()) {
        status_message_ = "THIS GAME HAS NO OVERWORLD MAP.";
        return;
    }
    ui_mode_ = (ui_mode_ == UiMode::Wilderness) ? UiMode::Dungeon : UiMode::Wilderness;
    speaker_.play_sfx(SfxId::Ladder);
    status_message_ = (ui_mode_ == UiMode::Wilderness)
                          ? "ROOFTOPS -> GREAT OUTDOORS! EXPLORE TOWNS, CASTLES & DUNGEONS."
                          : "RETURNED TO THE DUNGEON.";
}

void GameEngine::select_target_direction(Direction dir) { target_dir_ = dir; }

bool GameEngine::fight_target() {
    int ti = static_cast<int>(target_dir_);
    if (!adj_monsters_[ti].has_value() || !adj_monsters_[ti]->alive()) {
        ti = -1;
        for (int i = 0; i < 4; ++i) {
            if (adj_monsters_[i].has_value() && adj_monsters_[i]->alive()) {
                ti = i;
                target_dir_ = static_cast<Direction>(i);
                break;
            }
        }
    }
    if (ti < 0) {
        status_message_ = "NO MONSTER TO FIGHT HERE.";
        return false;
    }

    int min_d = 1, max_d = 3, spd = 12;
    if (const auto* w = inventory_.equipped_weapon()) {
        if (const auto* def = find_weapon_def(w->def_id)) {
            min_d = def->min_damage + w->magic_bonus;
            max_d = def->max_damage + w->magic_bonus;
            spd = def->speed;
        }
    }

    auto& target = *adj_monsters_[ti];
    const bool was_boss = has_special(target.specials, MonsterSpecial::ShadowBoss);
    speaker_.play_sfx(SfxId::Attack);
    const CombatOutcome out = CombatResolver::resolve_player_attack(
        player_, status_, target, min_d, max_d, spd,
        effective_armor_ac(), effective_armor_weight(), rng_seed_);

    wallet_.copper_stones += out.copper_loot;
    wallet_.silver_stones += out.silver_loot;
    wallet_.jewel_pieces = player_.jewel_pieces;

    if (out.monster_defeated) {
        adj_monsters_[ti].reset();
        speaker_.play_sfx(out.leveled_up ? SfxId::LevelUp : SfxId::Hit);
        trigger_vfx({255, 255, 85, 255}, 12, "VICTORY! +" + std::to_string(out.exp_gained) + " EXP");
        check_milestone_or_victory(was_boss);
    } else if (out.player_hit) {
        speaker_.play_sfx(SfxId::Hit);
        trigger_vfx({255, 96, 64, 255}, 8, "HIT FOR " + std::to_string(out.player_damage) + " DMG!");
    } else {
        speaker_.play_sfx(SfxId::Miss);
        trigger_vfx({160, 160, 160, 255}, 6, "MISS!");
    }

    if (player_.hp <= 0) {
        speaker_.play_sfx(SfxId::Death);
        if (install_.id == GameId::MoraffsRevenge) {
            record_revenge_high_score(high_scores_, {player_.name, race_name(player_.race), player_.level, player_.exp, deepest_level_});
            save_revenge_high_scores("openmoraffs_revenge_scores.txt", high_scores_);
        }
        player_.hp = std::max(1, player_.max_hp / 2);
        level_ = 0;
        auto [sx, sy] = dungeon_.find_start_cell(0);
        px_ = sx;
        py_ = sy;
        adj_monsters_.fill(std::nullopt);
        status_message_ = "YOU WERE RESCUED AND RETURNED TO THE TOWN TEMPLE!";
        return true;
    }

    status_message_ = out.log_lines.empty() ? "COMBAT ROUND COMPLETE." : out.log_lines.front();
    if (out.leveled_up) status_message_ += " LEVEL UP TO " + std::to_string(player_.level) + "!";
    advance_turn();
    return true;
}

void GameEngine::cycle_weapon() {
    std::vector<uint32_t> weapons;
    for (const auto& it : inventory_.items()) {
        if (it.kind == ItemKind::Weapon && Inventory::can_equip_weapon(player_.char_class, it.def_id))
            weapons.push_back(it.instance_id);
    }
    if (weapons.empty()) { status_message_ = "NO USABLE WEAPONS IN INVENTORY."; return; }
    const uint32_t cur = inventory_.equipped_weapon_instance_id();
    size_t idx = 0;
    for (size_t i = 0; i < weapons.size(); ++i) if (weapons[i] == cur) { idx = (i + 1) % weapons.size(); break; }
    inventory_.equip_weapon(player_.char_class, weapons[idx]);
    speaker_.play_sfx(SfxId::MenuClick);
    if (const auto* w = inventory_.equipped_weapon()) status_message_ = "EQUIPPED WEAPON: " + w->name + ".";
}

void GameEngine::cycle_armor() {
    std::vector<uint32_t> armors;
    for (const auto& it : inventory_.items()) {
        if (it.kind == ItemKind::Armor && Inventory::can_equip_armor(player_.char_class, it.def_id))
            armors.push_back(it.instance_id);
    }
    if (armors.empty()) { status_message_ = "NO USABLE ARMOR IN INVENTORY."; return; }
    const uint32_t cur = inventory_.equipped_armor_instance_id();
    size_t idx = 0;
    for (size_t i = 0; i < armors.size(); ++i) if (armors[i] == cur) { idx = (i + 1) % armors.size(); break; }
    inventory_.equip_armor(player_.char_class, armors[idx]);
    speaker_.play_sfx(SfxId::MenuClick);
    if (const auto* a = inventory_.equipped_armor()) {
        status_message_ = "EQUIPPED ARMOR: " + a->name + " (AC " + std::to_string(effective_armor_ac()) + ").";
    }
}

void GameEngine::drop_selected_item() {
    if (inventory_.items().empty()) { status_message_ = "YOUR POCKETS ARE EMPTY."; return; }
    const int idx = list_cursor_ % inventory_.slot_count();
    const auto item = inventory_.items()[idx];
    inventory_.remove_item(item.instance_id);
    status_message_ = "DROPPED " + item.name + ".";
    speaker_.play_sfx(SfxId::MenuClick);
}

bool GameEngine::use_selected_item() {
    if (inventory_.items().empty()) { status_message_ = "YOUR POCKETS ARE EMPTY."; return false; }
    const int idx = list_cursor_ % inventory_.slot_count();
    const uint32_t id = inventory_.items()[idx].instance_id;
    InventoryItem* item = inventory_.find_item(id);
    if (!item) return false;

    if (item->kind == ItemKind::Weapon) {
        if (inventory_.equip_weapon(player_.char_class, id)) {
            status_message_ = "EQUIPPED " + item->name + ".";
            speaker_.play_sfx(SfxId::MenuClick);
            return true;
        }
        status_message_ = "YOUR CLASS CANNOT WIELD " + item->name + ".";
        return false;
    }
    if (item->kind == ItemKind::Armor) {
        if (inventory_.equip_armor(player_.char_class, id)) {
            status_message_ = "EQUIPPED " + item->name + ".";
            speaker_.play_sfx(SfxId::MenuClick);
            return true;
        }
        status_message_ = "YOUR CLASS CANNOT WEAR " + item->name + ".";
        return false;
    }
    if (item->kind == ItemKind::Scroll || item->kind == ItemKind::Paper) {
        const std::string sname = item->name;
        player_.hp = std::min(player_.max_hp, player_.hp + 15);
        inventory_.remove_item(id);
        speaker_.play_sfx(SfxId::SpellCast);
        trigger_vfx({85, 255, 255, 255}, 10, "READ " + sname);
        status_message_ = "READ " + sname + " (+15 HP)! SCROLL CONSUMED.";
        return true;
    }
    if (item->kind == ItemKind::Wand) {
        if (item->charges <= 0) {
            status_message_ = item->name + " HAS NO CHARGES LEFT.";
            return false;
        }
        --item->charges;
        const int ti = static_cast<int>(target_dir_);
        if (adj_monsters_[ti].has_value() && adj_monsters_[ti]->alive()) {
            adj_monsters_[ti]->hp -= 12;
            status_message_ = "ZAPPED " + adj_monsters_[ti]->name + " WITH " + item->name +
                              " (" + std::to_string(item->charges) + " LEFT)!";
            if (adj_monsters_[ti]->hp <= 0) {
                player_.exp += adj_monsters_[ti]->exp_value;
                adj_monsters_[ti].reset();
            }
        } else {
            status_message_ = "ZAPPED " + item->name + " (" + std::to_string(item->charges) + " CHARGES LEFT).";
        }
        speaker_.play_sfx(SfxId::SpellCast);
        trigger_vfx({255, 85, 255, 255}, 10, "WAND ZAP!");
        return true;
    }
    if (item->kind == ItemKind::Potion) {
        player_.hp = std::min(player_.max_hp, player_.hp + 20);
        inventory_.remove_item(id);
        speaker_.play_sfx(SfxId::Heal);
        status_message_ = "DRANK POTION (+20 HP)!";
        return true;
    }
    status_message_ = item->name + " IS ALREADY ACTIVE IN YOUR POCKETS.";
    return true;
}

void GameEngine::cast_quick_prep_spell() {
    const auto prep = spell_system_.spells_by_category(SpellCategory::Preparation);
    for (const auto* s : prep) {
        if (s->effect == SpellEffectTag::Heal && spell_system_.can_cast(player_, *s)) {
            const auto res = spell_system_.cast_prep_spell(player_, *s, active_spells_);
            status_message_ = res.message;
            speaker_.play_sfx(res.success ? SfxId::Heal : SfxId::Miss);
            if (res.success) trigger_vfx({85, 255, 85, 255}, 10, "CURE +" + std::to_string(res.hp_healed));
            return;
        }
    }
    for (const auto* s : prep) {
        if (spell_system_.can_cast(player_, *s)) {
            const auto res = spell_system_.cast_prep_spell(player_, *s, active_spells_);
            status_message_ = res.message;
            speaker_.play_sfx(res.success ? SfxId::SpellCast : SfxId::Miss);
            return;
        }
    }
    status_message_ = "NO PREPARATION SPELLS AVAILABLE TO CAST.";
}

bool GameEngine::cast_spell_at_index(int index) {
    const auto& all = spell_system_.spells();
    if (index < 0 || index >= static_cast<int>(all.size())) return false;
    const auto& sp = all[index];

    SpellCastResult res;
    if (sp.category == SpellCategory::Preparation) {
        res = spell_system_.cast_prep_spell(player_, sp, active_spells_);
        if (res.status_cured) {
            status_.poisoned = false;
            status_.diseased = false;
            status_.paralyzed_turns = 0;
            status_.blind_turns = 0;
        }
    } else if (sp.category == SpellCategory::Battle) {
        res = spell_system_.cast_battle_spell(player_, sp, 0, next_rng(rng_seed_));
        if (res.success && res.damage_dealt > 0) {
            int ti = static_cast<int>(target_dir_);
            if (adj_monsters_[ti].has_value() && adj_monsters_[ti]->alive()) {
                adj_monsters_[ti]->hp -= res.damage_dealt;
                if (adj_monsters_[ti]->hp <= 0) {
                    player_.exp += adj_monsters_[ti]->exp_value;
                    res.message += " DEFEATED " + adj_monsters_[ti]->name + "!";
                    adj_monsters_[ti].reset();
                }
            }
        }
    } else {
        res = spell_system_.cast_permanent_spell(player_, sp, nullptr, &active_spells_);
    }

    status_message_ = res.message;
    if (res.success) trigger_vfx({85, 255, 255, 255}, 10, sp.name);
    speaker_.play_sfx(res.success ? (res.hp_healed > 0 ? SfxId::Heal : SfxId::SpellCast) : SfxId::Miss);
    return res.success;
}

void GameEngine::open_shop(ShopType type) {
    current_shop_ = type;
    ui_mode_ = UiMode::Shop;
    list_cursor_ = 0;
    speaker_.play_sfx(SfxId::MenuClick);
    status_message_ = std::string("ENTERED ") + ShopSystem::shop_name(type) + ".";
}

void GameEngine::shop_action(int option_index) {
    if (current_shop_ == ShopType::Inn) {
        status_message_ = ShopSystem::inn_rest(player_, wallet_.jewel_pieces);
        player_.jewel_pieces = wallet_.jewel_pieces;
        speaker_.play_sfx(SfxId::Heal);
        return;
    }
    if (current_shop_ == ShopType::Temple) {
        status_message_ = ShopSystem::temple_service(player_, status_, wallet_.jewel_pieces, option_index % 4);
        player_.jewel_pieces = wallet_.jewel_pieces;
        speaker_.play_sfx(SfxId::Heal);
        return;
    }
    if (current_shop_ == ShopType::Bank) {
        if (option_index % 3 == 0) {
            status_message_ = ShopSystem::bank_exchange_stones(
                wallet_.copper_stones, wallet_.silver_stones, wallet_.gold_stones, wallet_.jewel_pieces);
        } else if (option_index % 3 == 1) {
            status_message_ = ShopSystem::bank_deposit(wallet_.jewel_pieces, wallet_.bank_jewels, 10);
        } else {
            status_message_ = ShopSystem::bank_withdraw(wallet_.jewel_pieces, wallet_.bank_jewels, 10);
        }
        player_.jewel_pieces = wallet_.jewel_pieces;
        speaker_.play_sfx(SfxId::ShopBuy);
        return;
    }

    const auto listings = ShopSystem::listings_for(current_shop_, std::max(1, level_ + 1));
    if (listings.empty()) return;
    const auto& item = listings[option_index % static_cast<int>(listings.size())];
    if (wallet_.jewel_pieces < item.price_jp) {
        status_message_ = "NOT ENOUGH JEWEL PIECES (" + std::to_string(item.price_jp) + " JP NEEDED).";
        speaker_.play_sfx(SfxId::Bump);
        return;
    }
    if (inventory_.is_full()) {
        status_message_ = "INVENTORY FULL! DROP AN ITEM FIRST.";
        speaker_.play_sfx(SfxId::Bump);
        return;
    }

    wallet_.jewel_pieces -= item.price_jp;
    player_.jewel_pieces = wallet_.jewel_pieces;
    if (item.item_kind == 0) inventory_.add_item(make_weapon_item(item.def_id, item.magic_bonus));
    else if (item.item_kind == 1) inventory_.add_item(make_armor_item(item.def_id, item.magic_bonus));
    else inventory_.add_item(make_ring_item(std::max(1, item.magic_bonus), false));
    speaker_.play_sfx(SfxId::ShopBuy);
    status_message_ = "PURCHASED " + item.name + " FOR " + std::to_string(item.price_jp) + " JP!";
}

void GameEngine::reroll_character() {
    rng_seed_ += 7919;
    player_ = roll_character(player_.race, player_.char_class, rng_seed_);
    player_.jewel_pieces = wallet_.jewel_pieces;
    init_starting_equipment();
    speaker_.play_sfx(SfxId::MenuClick);
    status_message_ = "REROLLED: " + player_.name + " (STR " + std::to_string(player_.stats.str) +
                      ", HP " + std::to_string(player_.max_hp) + ").";
}

void GameEngine::set_creation_race(int delta) {
    const int n = static_cast<int>(Race::Count);
    const int r = ((static_cast<int>(player_.race) + delta) % n + n) % n;
    player_ = roll_character(static_cast<Race>(r), player_.char_class, next_rng(rng_seed_));
    init_starting_equipment();
    speaker_.play_sfx(SfxId::MenuClick);
}

void GameEngine::set_creation_class(int delta) {
    const int n = static_cast<int>(CharacterClass::Count);
    const int c = ((static_cast<int>(player_.char_class) + delta) % n + n) % n;
    player_ = roll_character(player_.race, static_cast<CharacterClass>(c), next_rng(rng_seed_));
    init_starting_equipment();
    speaker_.play_sfx(SfxId::MenuClick);
}

void GameEngine::confirm_character() {
    ui_mode_ = UiMode::Dungeon;
    speaker_.play_sfx(SfxId::LevelUp);
    status_message_ = "WELCOME TO THE DUNGEON, " + player_.name + "!";
}

bool GameEngine::quick_save(const std::filesystem::path& save_path) const {
    SaveGameData d;
    d.game_id_name = install_.display_name;
    d.character = player_;
    d.dungeon_level = level_;
    d.px = px_;
    d.py = py_;
    d.in_wilderness = (ui_mode_ == UiMode::Wilderness);
    d.wx = wx_;
    d.wy = wy_;
    d.turns = turns_;
    d.age_days = age_days_;
    d.copper_stones = wallet_.copper_stones;
    d.silver_stones = wallet_.silver_stones;
    d.gold_stones = wallet_.gold_stones;
    d.bank_jewels = wallet_.bank_jewels;
    if (const auto* w = inventory_.equipped_weapon()) d.equipped_weapon_id = w->def_id;
    if (const auto* a = inventory_.equipped_armor()) d.equipped_armor_id = a->def_id;
    d.explored_bits = explored_;
    d.dug_cells = dug_cells_;
    return save_game(save_path, d);
}

bool GameEngine::quick_load(const std::filesystem::path& save_path) {
    const auto loaded = load_game(save_path);
    if (!loaded) { status_message_ = "NO SAVE FILE FOUND AT " + save_path.string() + "."; return false; }
    player_ = loaded->character;
    level_ = std::clamp(loaded->dungeon_level, 0, std::max(0, dungeon_.active_levels - 1));
    px_ = std::clamp(loaded->px, 0, DungeonMap::kWidth - 1);
    py_ = std::clamp(loaded->py, 0, DungeonMap::kLevelHeight - 1);
    wx_ = loaded->wx;
    wy_ = loaded->wy;
    turns_ = loaded->turns;
    age_days_ = loaded->age_days;
    wallet_.copper_stones = loaded->copper_stones;
    wallet_.silver_stones = loaded->silver_stones;
    wallet_.gold_stones = loaded->gold_stones;
    wallet_.jewel_pieces = player_.jewel_pieces;
    wallet_.bank_jewels = loaded->bank_jewels;
    if (!loaded->explored_bits.empty()) explored_ = loaded->explored_bits;
    dug_cells_ = loaded->dug_cells;
    ui_mode_ = loaded->in_wilderness ? UiMode::Wilderness : UiMode::Dungeon;
    status_message_ = "LOADED SAVE FOR " + player_.name + " (FLOOR " + std::to_string(level_) + ").";
    speaker_.play_sfx(SfxId::MenuClick);
    return true;
}

void GameEngine::toggle_sound() {
    config_.sound_enabled = !config_.sound_enabled;
    speaker_.set_enabled(config_.sound_enabled);
    status_message_ = config_.sound_enabled ? "SOUND ENABLED." : "SOUND MUTED.";
}

void GameEngine::toggle_textured_walls() {
    config_.textured_walls = !config_.textured_walls;
    status_message_ = config_.textured_walls ? "TEXTURED 3D WALLS ON." : "CLASSIC BRICK WALLS ON.";
}

void GameEngine::cycle_brick_speed() {
    config_.brick_speed = (config_.brick_speed % 5) + 1;
    status_message_ = "BRICK DETAIL / SPEED: " + std::to_string(config_.brick_speed) + ".";
}

void GameEngine::cycle_video_mode() {
    config_.video_mode = (config_.video_mode + 1) % 4;
    const auto preset = static_cast<VideoModePreset>(config_.video_mode);
    status_message_ = std::string("VIDEO MODE PRESET: ") + video_mode_name(preset) + ".";
    speaker_.play_sfx(SfxId::MenuClick);
}

bool GameEngine::handle_click(int lx, int ly) {
    if (ui_mode_ == UiMode::Launcher) {
        const int idx = (ly - 60) / 20;
        if (idx >= 0 && idx < static_cast<int>(launcher_installs_.size())) {
            list_cursor_ = idx;
            return launch_selected_install();
        }
        return false;
    }

    if (ui_mode_ != UiMode::Dungeon) return false;

    // Clickable command toolbar buttons in top-right (x=466..639, y=0..142)
    if (lx >= 466 && ly < 142) {
        const int col = (lx - 466) / 86; // 0 or 1
        const int row = (ly - 4) / 22;   // 0..5
        const int btn = row * 2 + col;
        switch (btn) {
            case 0: fight_target(); return true;
            case 1: toggle_mode(UiMode::Spellbook); return true;
            case 2: cast_quick_prep_spell(); return true;
            case 3: toggle_mode(UiMode::InventoryView); return true;
            case 4: open_shop(ShopType::Store); return true;
            case 5: toggle_mode(UiMode::ExpandedMap); return true;
            case 6: toggle_wilderness(); return true;
            case 7: toggle_zoom(target_dir_); return true;
            case 8: dig_tunnel(target_dir_); return true;
            case 9: search_secrets(); return true;
            case 10: toggle_mode(UiMode::SectionInfo); return true;
            case 11: toggle_mode(UiMode::HelpViewer); return true;
            default: break;
        }
    }

    // Clickable 4-directional viewports -> step or target in that direction!
    if (lx >= 288 && lx < 464 && ly < 198) return try_move(Direction::North);
    if (lx >= 288 && lx < 464 && ly >= 202) return try_move(Direction::South);
    if (lx >= 112 && lx < 286 && ly >= 144 && ly < 342) return try_move(Direction::West);
    if (lx >= 466 && lx < 640 && ly >= 144 && ly < 342) return try_move(Direction::East);
    return false;
}

void GameEngine::toggle_mode(UiMode target) {
    ui_mode_ = (ui_mode_ == target) ? UiMode::Dungeon : target;
    list_cursor_ = 0;
    speaker_.play_sfx(SfxId::MenuClick);
}

void GameEngine::toggle_zoom(Direction dir) {
    if (ui_mode_ == UiMode::ZoomView && zoom_dir_ == dir) ui_mode_ = UiMode::Dungeon;
    else { zoom_dir_ = dir; ui_mode_ = UiMode::ZoomView; }
    speaker_.play_sfx(SfxId::MenuClick);
}

void GameEngine::next_sprite(int delta) {
    if (sprites_.empty()) return;
    const auto& arch = sprites_[sprite_archive_idx_].archive;
    if (arch.images.empty()) return;
    const int n = static_cast<int>(arch.images.size());
    sprite_idx_ = ((sprite_idx_ + delta) % n + n) % n;
}

void GameEngine::next_sprite_archive(int delta) {
    if (sprites_.empty()) return;
    const int n = static_cast<int>(sprites_.size());
    sprite_archive_idx_ = ((sprite_archive_idx_ + delta) % n + n) % n;
    sprite_idx_ = 0;
}

void GameEngine::next_help_page(int delta) {
    if (help_docs_.empty()) return;
    const int n = static_cast<int>(help_docs_.size());
    help_idx_ = ((help_idx_ + delta) % n + n) % n;
}

void GameEngine::next_list_cursor(int delta) {
    list_cursor_ = std::max(0, list_cursor_ + delta);
    speaker_.play_sfx(SfxId::MenuClick);
}

void GameEngine::next_section(int delta) {
    section_idx_ = ((section_idx_ + delta) % 20 + 20) % 20;
    speaker_.play_sfx(SfxId::MenuClick);
}

} // namespace openmoraffs
