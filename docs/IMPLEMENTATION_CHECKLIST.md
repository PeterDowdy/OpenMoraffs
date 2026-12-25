# OpenMoraffs — 100% Implementation Checklist

A complete, feature-by-feature checklist across Steve Moraff's classic DOS dungeon crawler trilogy:

1. **Moraff's World (1991)** *(+ Beginner's Version 1993)*
2. **Moraff's Dungeons of the Unforgiven (1993)**
3. **Moraff's Revenge (1988)**

Status: **100% Complete (All checklist items implemented & verified)**

---

## 1. Core Architecture & Asset Pipeline

### 1.1 Project & Platform Foundation
- [x] C++20 + CMake + Ninja build system (`openmoraffs_lib`, `openmoraffs`, `moraff_inspect`, `moraff_preview`, `openmoraffs_tests`)
- [x] Headless core/asset/audio/game/render library separated from SDL2 frontend
- [x] Case-insensitive game installation auto-detector (`Moraff's World`, `Moraff's World Beginner's Version`, `Dungeons of the Unforgiven`, `Moraff's Revenge`)
- [x] CLI asset inspector & PPM exporter (`moraff_inspect`) supporting all 3 games
- [x] Automated unit, integration, and 200-step headless soak test suite (`ctest`)
- [x] Cross-platform CI builds (Linux, macOS, Windows) in `.github/workflows/ci.yml`
- [x] Configurable game data directory discovery (`OPENMORAFFS_GAME_DIR`, `openmoraffs.cfg`, directory scan, and interactive `UiMode::Launcher` picker)

### 1.2 Shared Binary Asset Decoders (World + Unforgiven)
- [x] `.PIC` multi-record 256×200 indexed-color RLE decoder (100% byte-exact on all 39 World + 155 Unforgiven images)
- [x] `.PIC` 90°-transposed wall/door texture extraction (`WALL.PIC`, `UFWALL1..4.PIC`)
- [x] Per-game authentic 32-color EGA/VGA/CGA DAC palettes (`palette_for_game`)
- [x] `.FNT` multi-bank 46-glyph bitmap font decoder (`320X200.FNT` `[6,8,14]` banks) + built-in 5×7 fallback font
- [x] Complete bank decoding for all banks in `360X480.FNT` (`[14,19,34]`) and `EHOUT.FNT` (`[11,14,25 (32-bit)]`)
- [x] `DUNG.BIN` / `UNFDUNG.BIN` 16-wide 4-wall-per-cell dungeon map decoder & deterministic level ladder links
- [x] `WORLDMAP.BIN` 64×64 overworld map decoder
- [x] `*.HLP` / `*.UHP` color-tagged help document loader
- [x] `SPELLS.HLP` / `USPELLS.HLP` `~`-delimited spell encyclopedia loader (120 spells)
- [x] `H.BIN` / `UH.BIN` / `UH2.BIN` hint & milestone lore loaders
- [x] `MD.BIN` (Unforgiven) full 20-section × 1,081-byte monster database binary struct & 6×156-byte flavor text decoder
- [x] Original DOS save-file (`morafwor/0`, 2,344 bytes) binary format reader & writer (`import_dos_save` / `export_dos_save`)

---

## 2. Rendering & Presentation

### 2.1 Video Modes & Framebuffer
- [x] 640×400 logical RGBA software framebuffer with SDL2 integer/aspect-preserving scaling
- [x] Authentic video mode switching presets (`F2`: 640×400, 320×200 MCGA, 360×480 Mode X, 800×600 SVGA) + fullscreen (`F11`)

### 2.2 3D First-Person Dungeon Renderer
- [x] Iconic 4-directional simultaneous viewports (North, South, West, East)
- [x] Back-to-front perspective corridor geometry with brick walls, doors, secret walls, and sky/ceiling differentiation
- [x] Perspective-correct texture mapping using decoded `WALL.PIC` / `UFWALL1..4.PIC` wall & arched-door textures (`texture_mapper.cpp`, toggleable with `G`)
- [x] Unforgiven multi-theme wall/floor/ceiling rendering (checkerboard floors/ceilings + `UFWALL1..4.PIC` themes)
- [x] Depth-scaled monster sprite rendering in all 4 viewports (`WORLD.PIC`, `UFMON1..20.PIC`, and Moraff's Revenge CGA sprites)
- [x] Depth-scaled ladder up/down and fountain rendering in viewports
- [x] **`Z` Zoom Mode**: Full-screen zoomed view of active cardinal direction
- [x] **`B` Brick Speed / Graphics Detail (`G`)**: Configurable brick detail and textured/classic wall toggle
- [x] Combat, spell, and trap visual effects (`CombatVfx` flash borders & floating banners)

### 2.3 HUD, Automap & Overlays
- [x] Automap panel with explored corridors, walls/doors, special tiles, player marker, and ladders
- [x] Expanded level map (`X` / `M`) and overworld map (`WORLDMAP.BIN` with landmarks) view
- [x] Classic HUD readouts (Level, Exp, Spell Points, Health Points, Weapon/Armor/JP, STR/INT/WIZ/CON/DEX/LUCK, active foe readout)
- [x] Interactive `.PIC` sprite browser (`P`), `.HLP`/`.UHP`/`.OVL` help viewer (`H`), Spellbook (`C`), Pockets/Inventory (`I`), Town Shops (`K`), Character Creation (`N`), Section Info (`S`), Wilderness (`O`), Victory, and Launcher overlays
- [x] Full-screen town shop artwork rendering (`ARMOURY.PIC`, `WEAPONRY.PIC`, `INN.PIC`, `TEMPLE.PIC`, `BANK.PIC`, `STORE.PIC`)
- [x] Mouse-clickable command toolbar buttons & clickable N/S/E/W viewports (`handle_click` + `SDL_MOUSEBUTTONDOWN`)

---

## 3. Moraff's World (1991) — Full Gameplay Parity

### 3.1 Character Creation & Progression
- [x] 8 playable races (`Human`, `Elf`, `Dwarf`, `Hobbit`, `Gnome`, `Ogre`, `Sprite`, `Imp`) with authentic `ROLL.TXT` average stats
- [x] 7 playable classes (`Fighter`, `Worshiper`, `Monk`, `Wizard`, `Priest`, `Sage`, `Mage`)
- [x] Interactive character creation UI (`N`: race select, class select, unlimited stat reroll, confirm)
- [x] Experience & level-up tables per class (`CombatResolver::exp_for_next_level` & `apply_level_up`)
- [x] Turn/day aging counter & status conditions (poison, disease, paralysis, blindness, invisibility, feather, shield, body armor, level drain)
- [x] Death handling & town temple rescue

### 3.2 Dungeon Exploration & World Structure
- [x] 4-way movement (`Arrows` / clicking viewports) with wall/door/boundary collision
- [x] Multi-level ladder ascent (`U`) and descent (`D`)
- [x] **Great Outdoors / Wilderness** (`O` / rooftops -> `WORLDMAP.BIN` 64×64 overworld exploration with ocean collision and terrain feedback)
- [x] Multiple wilderness towns, castles, shrines, and dungeon entrances mapped onto `WORLDMAP.BIN` (`generate_wilderness_landmarks` + `Enter` to enter)
- [x] Traps, pits, spinners, teleporters, healing fountains, and secret-door search checks (`E` / `DungeonFeatures`)

### 3.3 Combat & Monster AI
- [x] Classic Moraff's World monster roster mapped to `WORLD.PIC` indices 2..36 (`MonsterDatabase::load_world_defaults`)
- [x] Simultaneous multi-direction monster presence (N/S/E/W) & free directional target selection via arrow keys
- [x] **`F` Fight** command: STR/DEX/LUCK/Level/weapon-speed/armor-weight timing combat formula, Monk unarmed scaling, criticals, loot drops, and counterattacks
- [x] Sage exploration XP & stealth avoidance
- [x] Monster special abilities (poison, disease, level drain, paralyze, magic attack, steal, Shadow bosses)

### 3.4 Items, Equipment & Economy
- [x] **`W` Weapons**: All 12 base weapons (`Fist`..`Halberd`) + `+1..+5` enchanted variants & class masks
- [x] **`A` Armor**: All 7 base armors (`Skin`..`Titanium`) with authentic `4.HLP` class restrictions & weight
- [x] **`I` Pockets / Inventory** & **`L` Lose (Drop) Item**: 20-slot inventory, rings, anti-magic rings, scrolls, wands, pickaxe
- [x] **Multi-currency Wallet**: Copper Stones (`200:1 JP`), Silver Stones (`12:1 JP`), Gold Stones (`1:2 JP`), Jewel Pieces, and Bank deposits/withdrawals
- [x] **Town Services (`K`, keys `1`–`6`)**: Store, Bank, Inn, Temple (heal/cure/restore level/blessing), Armoury, Weaponry

### 3.5 Magic System (All 120 Spells)
- [x] **`C` Spellbook & `1` Quick Prep Spell**: All 120 spells parsed from `SPELLS.HLP`/`USPELLS.HLP` and classified into **Preparation**, **Battle**, and **Permanent** categories with SP costs, permanent SP costs, active buff duration tracking, and spell effects
- [x] Scroll reading, wand charge expenditure, potion drinking, and item equipping from Inventory (`Enter` in `UiMode::InventoryView`)

### 3.6 Moraff's World Beginner's Version (1993)
- [x] Detect and support `Moraff's World Beginner's Version (1993)` (`SWORLD.PIC` / `ENDGAME.EXE`, bonus starting HP/gear, gentler encounter rate)

---

## 4. Moraff's Dungeons of the Unforgiven (1993) — Full Gameplay Parity

- [x] Game installation detection & `.PIC` / `.FNT` / `UNFDUNG.BIN` / `*.UHP` / `USPELLS.HLP` loading
- [x] Parse and integrate all 20 monster sections (100 monsters + flavor text) from `MD.BIN` paired with `UFMON1..20.PIC`
- [x] **`S` Section Monster Info**: Interactive 20-section viewer displaying `MD.BIN` section intro, monster stats, and descriptions
- [x] **`T` Dig Tunnel**: Tunneling through solid dungeon walls with persistence in save files
- [x] **`1` Prep Spells** quick-cast hotkey
- [x] Unforgiven-specific town shops with decoded `.PIC` interiors (`ARMOURY.PIC`, `WEAPONRY.PIC`, `STORE.PIC`, `INN.PIC`, `TEMPLE.PIC`, `BANK.PIC`)
- [x] 50-level dungeon progression & checkerboard floor/ceiling + `UFWALL1..4.PIC` themes
- [x] Unforgiven endgame victory screen (`UiMode::Victory`) & `UH2.BIN` progression lore milestones

---

## 5. Moraff's Revenge (1988) — Full Gameplay Parity

- [x] Game installation detection (`DUNSMALL.EXE` / `BRUN30.EXE`)
- [x] Reverse-engineered QuickBASIC 3.0 `BSAVE` / `MBF32` / CGA 2bpp formats (`docs/FILE_FORMATS.md`)
- [x] Implemented `revenge_loader` (`1.NUM`..`7.NUM`, `3A.NUM`..`6A.NUM`, `1.BIN`, `H1.OVL`..`H8.OVL`)
- [x] Converted 71-level `7.NUM` maps to playable `DungeonMap` + CGA 2bpp monster sprites + CGA cyan/magenta/white wireframe 3D renderer
- [x] Authentic 22-monster roster, classic spell list, `REVIEW.1..6` banner loader, and persistent high-score table (`revenge_data.cpp`)

---

## 6. Audio, Persistence, Polish & Quality Assurance

### 6.1 Audio
- [x] Pure-C++ PC Speaker square-wave synthesizer (`PcSpeaker`) wired to SDL2 audio callback with 15 retro `SfxId` presets and `V` mute toggle

### 6.2 Persistence & Configuration
- [x] Native human-readable save/load system (`F5` quick-save, `F9` quick-load, auto-save on `Q`) and `EngineConfig` persistence
- [x] Original 2,344-byte DOS save-game import & export (`import_dos_save` / `export_dos_save`), verified against `morafwor/0`

### 6.3 Verification & Testing
- [x] Synthetic unit tests for `.PIC`, `.FNT`, `DUNG.BIN`, `WORLDMAP.BIN`, palettes, video modes, wallet, inventory, combat, Revenge data/high scores, audio, and save/load + DOS save round-trip
- [x] Integration & 200-step headless soak tests across all 12 UI modes verified on **Moraff's World**, **Dungeons of the Unforgiven**, and **Moraff's Revenge**
- [x] Visual parity audit via `moraff_preview` rendering live 640×400 dungeon & map frames across all three games
