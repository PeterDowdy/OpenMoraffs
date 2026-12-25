#include "openmoraffs/assets/dung_loader.hpp"
#include "openmoraffs/assets/fnt_loader.hpp"
#include "openmoraffs/assets/pic_loader.hpp"
#include "openmoraffs/assets/revenge_loader.hpp"
#include "openmoraffs/assets/worldmap_loader.hpp"
#include "openmoraffs/audio/pc_speaker.hpp"
#include "openmoraffs/game/character.hpp"
#include "openmoraffs/game/combat.hpp"
#include "openmoraffs/game/engine.hpp"
#include "openmoraffs/game/items.hpp"
#include "openmoraffs/game/monsters.hpp"
#include "openmoraffs/game/persistence.hpp"
#include "openmoraffs/game/shops.hpp"
#include "openmoraffs/game/spells.hpp"
#include "openmoraffs/render/dungeon_view.hpp"

#include <cassert>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <vector>

using namespace openmoraffs;

static void test_pic_rle_synthetic() {
    std::vector<uint8_t> payload = {0x00, 0x00, 10, 0x6E, 0x0C, 5};
    const uint16_t sz = static_cast<uint16_t>(payload.size());
    payload[0] = static_cast<uint8_t>(sz & 0xFF);
    payload[1] = static_cast<uint8_t>(sz >> 8);

    std::vector<uint8_t> file;
    file.push_back(static_cast<uint8_t>(sz >> 8));
    file.push_back(static_cast<uint8_t>(sz & 0xFF));
    file.push_back(2);
    file.push_back(0);
    for (int y = 1; y < 200; ++y) {
        file.push_back(static_cast<uint8_t>(sz & 0xFF));
        file.push_back(static_cast<uint8_t>(sz >> 8));
    }
    file.insert(file.end(), payload.begin(), payload.end());

    const PicArchive arch = decode_pic_archive(file, "synthetic.pic");
    assert(arch.images.size() == 1);
    assert(arch.bytes_consumed == file.size());
    assert(arch.images[0].at(10, 0) == 14);
    assert(arch.images[0].at(13, 0) == 12);
    assert(arch.images[0].at(18, 0) == 0);
}

static void test_font_mapping() {
    assert(FontBank::char_to_glyph('-') == 0);
    assert(FontBank::char_to_glyph('A') == 1);
    assert(FontBank::char_to_glyph('Z') == 26);
    assert(FontBank::char_to_glyph('0') == 27);
    assert(FontBank::char_to_glyph(':') == 45);
    assert(FontBank::char_to_glyph(' ') == -1);
}

static void test_dungeon_and_worldmap() {
    std::vector<uint8_t> raw(12800, 0);
    raw[3 * 16 + 2] = 0xD8; // N=Solid, E=Door, S=Secret, W=Open
    const DungeonMap map = decode_dungeon_map(raw);
    assert(map.active_levels == 1);
    assert(map.cell(0, 2, 3).wall(Direction::North) == WallType::Solid);
    assert(map.effective_wall(0, 3, 3, Direction::West) == WallType::Door);

    std::vector<uint8_t> wm_raw(4096, ' ');
    wm_raw[0] = 'O';
    wm_raw[65] = 'P';
    const WorldMap wm = decode_world_map(wm_raw);
    assert(wm.tile(0, 0) == OverworldTile::Coast);
    assert(wm.tile(1, 1) == OverworldTile::Interior);
    assert(wm.tile(2, 2) == OverworldTile::Ocean);
}

static void test_rpg_subsystems() {
    // Wallet & Inventory
    Wallet w;
    w.copper_stones = 400;
    w.silver_stones = 24;
    w.gold_stones = 3;
    const int gained = w.exchange_all_to_jewels();
    assert(gained == 2 + 2 + 6);
    assert(w.jewel_pieces == 10);

    Inventory inv(10);
    assert(inv.add_item(make_weapon_item(6, 2))); // +2 Short Sword
    assert(inv.add_item(make_armor_item(4, 1)));  // +1 Plate Armor
    assert(!Inventory::can_equip_armor(CharacterClass::Wizard, 4));
    assert(Inventory::can_equip_armor(CharacterClass::Fighter, 4));

    // Combat & Leveling
    Character hero = roll_character(Race::Ogre, CharacterClass::Fighter, 123);
    StatusEffects st;
    MonsterDatabase mdb;
    mdb.load_world_defaults();
    assert(!mdb.empty());
    MonsterInstance foe = mdb.spawn_for_level(0, Direction::North, 999);
    uint32_t seed = 555;
    for (int i = 0; i < 30 && foe.alive() && hero.hp > 0; ++i) {
        CombatResolver::resolve_player_attack(hero, st, foe, 6, 12, 12, 4, 5, seed);
    }

    // Audio synthesizer
    PcSpeaker spk;
    spk.play_sfx(SfxId::LevelUp);
    std::vector<int16_t> pcm(1024, 0);
    spk.mix_samples(pcm.data(), pcm.size(), 44100);
    bool nonzero = false;
    for (int16_t s : pcm) if (s != 0) nonzero = true;
    assert(nonzero);

    // Save/Load + DOS Save round-trip
    SaveGameData sd;
    sd.game_id_name = "Moraff's World (1991)";
    sd.character = hero;
    sd.dungeon_level = 3;
    sd.px = 5;
    sd.py = 9;
    const auto tmp_sav = std::filesystem::temp_directory_path() / "openmoraffs_unit_test.sav";
    const auto tmp_dos = std::filesystem::temp_directory_path() / "openmoraffs_dos_test.0";
    assert(save_game(tmp_sav, sd));
    const auto loaded = load_game(tmp_sav);
    assert(loaded.has_value() && loaded->dungeon_level == 3 && loaded->px == 5);
    assert(export_dos_save(tmp_dos, sd));
    const auto dos_in = import_dos_save(tmp_dos);
    assert(dos_in.has_value() && dos_in->character.stats.str == hero.stats.str);
    std::filesystem::remove(tmp_sav);
    std::filesystem::remove(tmp_dos);

    // Per-game palettes, video modes, Revenge roster/spells/highscores
    assert(palette_for_game(static_cast<int>(GameId::MoraffsRevenge))[15].r == 255);
    assert(video_mode_dimensions(VideoModePreset::Mode360x480).first == 360);
    std::vector<MonsterTemplate> rev_m;
    populate_revenge_monsters(rev_m);
    assert(rev_m.size() == 22);
    assert(revenge_default_spells().size() >= 14);
    std::vector<RevengeHighScore> hs;
    record_revenge_high_score(hs, {"HERO", "OGRE", 5, 1200, 12});
    assert(hs.size() == 1 && hs[0].exp == 1200);
}

static void test_real_data_if_present() {
    const char* env = std::getenv("OPENMORAFFS_TEST_DATA");
    if (!env || !*env) return;

    GameEngine engine;
    const bool ok = engine.load_game_directory(env);
    assert(ok);
    assert(engine.dungeon().active_levels > 0);
    assert(!engine.sprite_collections().empty());

    // Verify all UI modes render cleanly without crashing
    Framebuffer fb(DungeonRenderer::kLogicalWidth, DungeonRenderer::kLogicalHeight);
    DungeonRenderer renderer;
    for (UiMode m : {UiMode::Dungeon, UiMode::ExpandedMap, UiMode::SpriteViewer,
                     UiMode::HelpViewer, UiMode::CharacterCreate, UiMode::Shop,
                     UiMode::Spellbook, UiMode::InventoryView, UiMode::SectionInfo,
                     UiMode::ZoomView, UiMode::Victory, UiMode::Launcher}) {
        engine.toggle_mode(m);
        renderer.render(fb, engine);
        engine.toggle_mode(m);
    }

    // Verify mouse click dispatch & scroll/wand usage
    engine.handle_click(470, 8); // Click F:FIGHT button
    engine.search_secrets();
    engine.use_selected_item();

    // 200-step headless soak test (movement, combat, spells, tunneling, level transitions)
    for (int step = 0; step < 200; ++step) {
        engine.try_move(static_cast<Direction>(step % 4));
        if (step % 7 == 0) engine.fight_target();
        if (step % 19 == 0) engine.cast_quick_prep_spell();
        if (step % 50 == 0) engine.descend_level();
    }
    renderer.render(fb, engine);

    // If Moraff's World DOS save "0" exists, verify import_dos_save decodes it cleanly!
    const auto dos0 = std::filesystem::path(env) / "0";
    if (std::filesystem::exists(dos0)) {
        const auto imp = import_dos_save(dos0);
        assert(imp.has_value());
        assert(imp->character.name == "KF");
        assert(imp->character.stats.str == 20);
        assert(imp->character.stats.luck == 26);
    }
}

int main() {
    test_pic_rle_synthetic();
    test_font_mapping();
    test_dungeon_and_worldmap();
    test_rpg_subsystems();
    test_real_data_if_present();
    std::cout << "All OpenMoraffs tests passed!\n";
    return 0;
}
