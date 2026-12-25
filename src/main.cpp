#include "openmoraffs/core/game_detect.hpp"
#include "openmoraffs/game/engine.hpp"
#include "openmoraffs/game/persistence.hpp"
#include "openmoraffs/render/dungeon_view.hpp"
#include "openmoraffs/render/framebuffer.hpp"

#include <SDL.h>

#include <filesystem>
#include <iostream>

int main(int argc, char** argv) {
    openmoraffs::GameEngine engine;
    const auto cfg = openmoraffs::load_config("openmoraffs.cfg");

    std::filesystem::path game_dir;
    if (argc >= 2) {
        game_dir = argv[1];
    }

    if (!game_dir.empty()) {
        if (!engine.load_game_directory(game_dir)) {
            std::cerr << "Error: Could not load Moraff game from: " << game_dir << "\n";
            return 1;
        }
    } else {
        std::vector<std::filesystem::path> extras;
        if (!cfg.last_game_dir.empty()) extras.emplace_back(cfg.last_game_dir);
        const auto discovered = openmoraffs::discover_game_installs(extras);
        if (discovered.size() == 1) {
            engine.load_game_directory(discovered[0].root_dir);
        } else {
            engine.enter_launcher(discovered);
        }
    }

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_EVENTS) != 0) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << "\n";
        return 1;
    }

    SDL_AudioSpec want{}, have{};
    want.freq = 44100;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 1024;
    want.callback = &openmoraffs::PcSpeaker::audio_callback;
    want.userdata = &engine.speaker();
    SDL_AudioDeviceID audio_dev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (audio_dev != 0) {
        engine.speaker().set_sample_rate(have.freq);
        SDL_PauseAudioDevice(audio_dev, 0);
    }

    const int log_w = openmoraffs::DungeonRenderer::kLogicalWidth;
    const int log_h = openmoraffs::DungeonRenderer::kLogicalHeight;

    const std::string title = engine.install().display_name.empty()
                                  ? "OpenMoraffs Launcher"
                                  : ("OpenMoraffs - " + engine.install().display_name);
    SDL_Window* window = SDL_CreateWindow(
        title.c_str(),
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        log_w * std::max(1, cfg.window_scale), log_h * std::max(1, cfg.window_scale),
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_SHOWN);
    if (!window) {
        std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << "\n";
        if (audio_dev != 0) SDL_CloseAudioDevice(audio_dev);
        SDL_Quit();
        return 1;
    }

    SDL_Renderer* sdl_renderer = SDL_CreateRenderer(
        window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!sdl_renderer) sdl_renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    SDL_RenderSetLogicalSize(sdl_renderer, log_w, log_h);

    SDL_Texture* tex = SDL_CreateTexture(
        sdl_renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, log_w, log_h);

    openmoraffs::Framebuffer fb(log_w, log_h);
    openmoraffs::DungeonRenderer view;

    bool running = true;
    bool dirty = true;
    bool is_fullscreen = cfg.fullscreen;

    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) {
                running = false;
            } else if (ev.type == SDL_MOUSEBUTTONDOWN && ev.button.button == SDL_BUTTON_LEFT) {
                if (engine.handle_click(ev.button.x, ev.button.y)) {
                    dirty = true;
                }
            } else if (ev.type == SDL_KEYDOWN) {
                const SDL_Keycode key = ev.key.keysym.sym;
                dirty = true;

                if (key == SDLK_F11) {
                    is_fullscreen = !is_fullscreen;
                    SDL_SetWindowFullscreen(window, is_fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
                } else if (key == SDLK_F2) {
                    engine.cycle_video_mode();
                    const auto [vw, vh] = openmoraffs::video_mode_dimensions(
                        static_cast<openmoraffs::VideoModePreset>(engine.config().video_mode));
                    SDL_SetWindowSize(window, vw, vh);
                } else if (key == SDLK_ESCAPE) {
                    if (engine.ui_mode() != openmoraffs::UiMode::Dungeon &&
                        engine.ui_mode() != openmoraffs::UiMode::Launcher) {
                        engine.toggle_mode(engine.ui_mode());
                    } else {
                        running = false;
                    }
                } else if (engine.ui_mode() == openmoraffs::UiMode::Launcher) {
                    if (key == SDLK_UP) engine.next_list_cursor(-1);
                    else if (key == SDLK_DOWN) engine.next_list_cursor(+1);
                    else if (key == SDLK_RETURN) engine.launch_selected_install();
                } else if (key == SDLK_q) {
                    engine.quick_save();
                    openmoraffs::save_config("openmoraffs.cfg", engine.config());
                    running = false;
                } else if (key == SDLK_F5) {
                    engine.quick_save();
                } else if (key == SDLK_F9) {
                    engine.quick_load();
                } else if (key == SDLK_m || key == SDLK_x) {
                    engine.toggle_mode(openmoraffs::UiMode::ExpandedMap);
                } else if (key == SDLK_p) {
                    engine.toggle_mode(openmoraffs::UiMode::SpriteViewer);
                } else if (key == SDLK_h) {
                    engine.toggle_mode(openmoraffs::UiMode::HelpViewer);
                } else if (key == SDLK_n) {
                    engine.toggle_mode(openmoraffs::UiMode::CharacterCreate);
                } else if (key == SDLK_c) {
                    engine.toggle_mode(openmoraffs::UiMode::Spellbook);
                } else if (key == SDLK_i) {
                    engine.toggle_mode(openmoraffs::UiMode::InventoryView);
                } else if (key == SDLK_s) {
                    engine.toggle_mode(openmoraffs::UiMode::SectionInfo);
                } else if (key == SDLK_k) {
                    if (engine.ui_mode() == openmoraffs::UiMode::Shop) engine.toggle_mode(openmoraffs::UiMode::Shop);
                    else engine.open_shop(openmoraffs::ShopType::Store);
                } else if (key == SDLK_o) {
                    engine.toggle_wilderness();
                } else if (key == SDLK_z) {
                    engine.toggle_zoom(engine.target_dir());
                } else if (key == SDLK_g) {
                    engine.toggle_textured_walls();
                } else if (key == SDLK_b) {
                    engine.cycle_brick_speed();
                } else if (key == SDLK_v) {
                    engine.toggle_sound();
                } else if (key == SDLK_e) {
                    engine.search_secrets();
                } else if (key == SDLK_r) {
                    engine.reroll_character();
                } else if (key == SDLK_u || key == SDLK_PAGEUP) {
                    engine.ascend_level();
                } else if (key == SDLK_d || key == SDLK_PAGEDOWN) {
                    engine.descend_level();
                } else if (key == SDLK_f) {
                    engine.fight_target();
                } else if (key == SDLK_w) {
                    engine.cycle_weapon();
                } else if (key == SDLK_a) {
                    engine.cycle_armor();
                } else if (key == SDLK_t) {
                    engine.dig_tunnel(engine.target_dir());
                } else if (key == SDLK_l) {
                    engine.drop_selected_item();
                } else if (key == SDLK_1 && engine.ui_mode() == openmoraffs::UiMode::Dungeon) {
                    engine.cast_quick_prep_spell();
                } else if (engine.ui_mode() == openmoraffs::UiMode::Shop) {
                    if (key >= SDLK_1 && key <= SDLK_6) engine.open_shop(static_cast<openmoraffs::ShopType>(key - SDLK_1));
                    else if (key == SDLK_UP) engine.next_list_cursor(-1);
                    else if (key == SDLK_DOWN) engine.next_list_cursor(+1);
                    else if (key == SDLK_RETURN) engine.shop_action(engine.list_cursor());
                } else if (engine.ui_mode() == openmoraffs::UiMode::Spellbook) {
                    if (key == SDLK_UP) engine.next_list_cursor(-1);
                    else if (key == SDLK_DOWN) engine.next_list_cursor(+1);
                    else if (key == SDLK_RETURN) {
                        const int n = static_cast<int>(engine.spell_system().spells().size());
                        if (n > 0) engine.cast_spell_at_index(engine.list_cursor() % n);
                    }
                } else if (engine.ui_mode() == openmoraffs::UiMode::InventoryView) {
                    if (key == SDLK_UP) engine.next_list_cursor(-1);
                    else if (key == SDLK_DOWN) engine.next_list_cursor(+1);
                    else if (key == SDLK_RETURN) engine.use_selected_item();
                } else if (engine.ui_mode() == openmoraffs::UiMode::CharacterCreate) {
                    if (key == SDLK_LEFT) engine.set_creation_race(-1);
                    else if (key == SDLK_RIGHT) engine.set_creation_race(+1);
                    else if (key == SDLK_UP) engine.set_creation_class(-1);
                    else if (key == SDLK_DOWN) engine.set_creation_class(+1);
                    else if (key == SDLK_RETURN) engine.confirm_character();
                } else if (engine.ui_mode() == openmoraffs::UiMode::SpriteViewer) {
                    if (key == SDLK_RIGHT) engine.next_sprite(+1);
                    else if (key == SDLK_LEFT) engine.next_sprite(-1);
                    else if (key == SDLK_DOWN) engine.next_sprite_archive(+1);
                    else if (key == SDLK_UP) engine.next_sprite_archive(-1);
                } else if (engine.ui_mode() == openmoraffs::UiMode::HelpViewer) {
                    if (key == SDLK_RIGHT) engine.next_help_page(+1);
                    else if (key == SDLK_LEFT) engine.next_help_page(-1);
                } else if (engine.ui_mode() == openmoraffs::UiMode::SectionInfo) {
                    if (key == SDLK_RIGHT) engine.next_section(+1);
                    else if (key == SDLK_LEFT) engine.next_section(-1);
                } else if (engine.ui_mode() == openmoraffs::UiMode::Wilderness) {
                    if (key == SDLK_UP) engine.try_move(openmoraffs::Direction::North);
                    else if (key == SDLK_DOWN) engine.try_move(openmoraffs::Direction::South);
                    else if (key == SDLK_LEFT) engine.try_move(openmoraffs::Direction::West);
                    else if (key == SDLK_RIGHT) engine.try_move(openmoraffs::Direction::East);
                    else if (key == SDLK_RETURN) engine.enter_wilderness_landmark();
                } else if (engine.ui_mode() == openmoraffs::UiMode::Dungeon ||
                           engine.ui_mode() == openmoraffs::UiMode::ZoomView) {
                    if (key == SDLK_UP) engine.try_move(openmoraffs::Direction::North);
                    else if (key == SDLK_DOWN) engine.try_move(openmoraffs::Direction::South);
                    else if (key == SDLK_LEFT) engine.try_move(openmoraffs::Direction::West);
                    else if (key == SDLK_RIGHT) engine.try_move(openmoraffs::Direction::East);
                }
            }
        }

        if (engine.vfx().frames_remaining > 0) {
            engine.tick_vfx();
            dirty = true;
        }

        if (dirty) {
            view.render(fb, engine);
            SDL_UpdateTexture(tex, nullptr, fb.pixels(), log_w * static_cast<int>(sizeof(uint32_t)));
            SDL_RenderClear(sdl_renderer);
            SDL_RenderCopy(sdl_renderer, tex, nullptr, nullptr);
            SDL_RenderPresent(sdl_renderer);
            dirty = false;
        }
        SDL_Delay(16);
    }

    if (audio_dev != 0) SDL_CloseAudioDevice(audio_dev);
    SDL_DestroyTexture(tex);
    SDL_DestroyRenderer(sdl_renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
