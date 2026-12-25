# OpenMoraffs

An open-source, cross-platform C++20 / SDL2 engine reimplementation for Steve Moraff's classic DOS dungeon crawler series:

- **Moraff's World (1991)** *(primary target)*
- **Moraff's Dungeons of the Unforgiven (1993)** *(shared `.PIC`/`.FNT`/`.BIN` asset architecture)*
- **Moraff's Revenge (1988)** *(planned)*

> **Note:** OpenMoraffs does **not** include any copyrighted original game assets. Point the engine at your own copy of the original DOS game files.

## Building

Requires a C++20 compiler, CMake 3.20+, and SDL2 (`sdl2` via `pkg-config`).

```bash
cmake -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

## Usage

### Play / Explore Dungeon
```bash
./build/openmoraffs /path/to/morafwor
```
Controls:
- **Arrow keys / WASD**: Move North, South, West, East (simultaneous 4-direction view)
- **U / D** (or **PageUp / PageDown**): Ascend / Descend dungeon level
- **M**: Toggle expanded automap / overworld map (`WORLDMAP.BIN`)
- **P**: Cycle `.PIC` sprite viewer mode (inspect all decoded original sprites & walls)
- **H**: Toggle help text viewer (`*.HLP`)
- **R**: Reroll a new character
- **Esc / Q**: Quit

### CLI Asset Inspector
```bash
./build/moraff_inspect /path/to/morafwor
./build/moraff_inspect /path/to/morafwor --export-pics out_dir/
```

## Documentation

- [docs/FILE_FORMATS.md](docs/FILE_FORMATS.md) — Reverse-engineered binary format specifications
- [docs/IMPLEMENTATION_CHECKLIST.md](docs/IMPLEMENTATION_CHECKLIST.md) — 100% implementation checklist across all three Moraff dungeon crawlers

## License

GNU General Public License v3.0 — see [LICENSE](LICENSE).
