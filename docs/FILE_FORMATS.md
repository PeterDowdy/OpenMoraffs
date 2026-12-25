# Moraff Series Binary File Formats

Reverse-engineered specifications covering **Moraff's World (1991)**, **Moraff's Dungeons of the Unforgiven (1993)**, and **Moraff's Revenge (1988)**.

## 1. `.PIC` Image Archives (`WALL.PIC`, `WORLD.PIC`, `UFMON*.PIC`, `UFWALL*.PIC`, `*.PIC`)

A `.PIC` file is a concatenation of one or more **256×200** indexed-color RLE sprite/image records.

### Record Layout
| Offset | Size | Type | Description |
|--------|------|------|-------------|
| `0` | 2 | `uint16 BE` | `data_size`: byte length of the scanline payload section (including its 2-byte LE size prefix) |
| `2` | 400 | `200 × uint16 LE` | `row_offsets[0..199]`: byte offset of scanline `y` relative to `record_start + 402` |
| `402` | 2 | `uint16 LE` | Duplicate of `data_size` (hence `row_offsets[0] == 2`) |
| `404` | `data_size - 2` | `uint8[]` | RLE-encoded scanline data |

Total record size is `402 + data_size` bytes.

### Scanline RLE Decoding
For scanline `y` (`0..199`):
- `start = row_offsets[y]`, `end = (y < 199) ? row_offsets[y + 1] : data_size`
- If `start >= end`, the scanline is empty (transparent).
- Otherwise, `x = payload[start]` is the starting X coordinate (`0..255`).
- Remaining bytes are RLE tokens: `count = byte >> 5`, `color = byte & 0x1F` (`0` = transparent). If `count == 0`, the next byte is an 8-bit `count`.

Note: Wall/door textures in `WALL.PIC` and `UFWALL1..4.PIC` are stored **transposed** (rotated 90°) for fast vertical-column texture mapping.

## 2. `.FNT` Bitmap Fonts (`320X200.FNT`, `360X480.FNT`, `EHOUT.FNT`)

All three files are byte-for-byte identical between Moraff's World and Dungeons of the Unforgiven. Each contains **3 bank-major font banks** of **46 glyphs** (`'-'`, `'A'..'Z'`, `'0'..'9'`, `','`, `'.'`, `'?'`, `'!'`, `'('`, `')'`, `'\''`, `'$'`, `':'`), LSB = leftmost pixel:

- `320X200.FNT` (2,576 B = `46 × 28 × 2`): 3 banks of `uint16 LE` rows, heights **`[6, 8, 14]`**.
- `360X480.FNT` (6,164 B = `46 × 67 × 2`): 3 banks of `uint16 LE` rows, heights **`[14, 19, 34]`**.
- `EHOUT.FNT` (6,900 B = `46 × 75 × 2`): Bank 0 (`11 × uint16 LE`), Bank 1 (`14 × uint16 LE`), Bank 2 (**`25 × uint32 LE`** hollow/outlined title font, 20px wide).

## 3. `DUNG.BIN` / `UNFDUNG.BIN` Dungeon Maps (12,800 bytes)

A 16-column grid (`16 bytes/row × 800 rows = 12,800 bytes`) organized into levels of `16×16` cells (256 bytes/level, up to 50 levels). Each byte encodes 4 walls using 2 bits per direction (`0xC0` North, `0x30` East, `0x0C` South, `0x03` West): `0` = open, `1` = door, `2` = secret, `3` = solid wall.

## 4. `WORLDMAP.BIN` Overworld Map (4,096 bytes)

A `64 × 64` raw ASCII grid: `' '` = ocean, `'O'` = coastline/plains, `'P'` = interior/highlands.

## 5. `MD.BIN` Unforgiven Monster Database (21,620 bytes)

20 sections × **1,081 bytes** (matching `UFMON1.PIC`..`UFMON20.PIC`):
- **`0x000..0x090` (5 × 29 = 145 B)**: 5 monster structs (slot 0 = Shadow boss, slots 1–4 = regular monsters):
  - `+0x00` (`char[19]`): NUL-padded name
  - `+0x13` (`uint8`): sprite slot index
  - `+0x15` (`int8`): level drain; `+0x16` (`int8`): stat drain
  - `+0x17` (`uint8`): breath weapon (`1` = fire, `2` = water/cold)
  - `+0x18` (`uint8`): special (`100` = Shadow Boss, `1` = Poison, `2` = Disease)
  - `+0x19` (`uint8`): combat tier; `+0x1A` (`uint8`): secondary combat tier
- **`0x091..0x438` (6 × 156 = 936 B)**: Six 4×39-char space-padded flavor text blocks (section intro + 5 monster descriptions).

## 6. DOS Save Files (`morafwor/0`, 2,344 bytes)

- `0x0000`: NUL-padded character name
- `0x07AC..0x07AF`: `uint16 LE` Current HP, Max HP
- `0x0806..0x080B`: `uint16 LE` Current HP, Max HP, Jewel Pieces / Gold
- `0x0812..0x081D`: 6 × `uint16 LE` primary stats (`STR, INT, WIZ, CON, DEX, LUCK`)

## 7. Moraff's Revenge (1988) QuickBASIC 3.0 Files (`morafrev/`)

All `.NUM` and `.BIN` files use a 7-byte QuickBASIC `BSAVE` header (`0xFD`, `uint16 LE seg`, `off`, `payload_len`) + trailing `0x1A` EOF byte. Floats use 4-byte Microsoft Binary Format (`MBF32`).

- **`4.NUM` / `4A.NUM`** (8,007 B): 16 slots × 500 B of near CGA 2bpp `GET`/`PUT` sprites (2 scales per slot: 36×24 at `+0`, 27×19 at `+250`).
- **`6.NUM` / `6A.NUM`** (5,137 B): 19 slots × 270 B of far CGA 2bpp sprites (3 scales per slot: 20×14 at `+0`, 15×11 at `+90`, 12×9 at `+180`).
- **`3.NUM` / `3A.NUM` / `5.NUM` / `5A.NUM`** (100 B): 23 `MBF32` monster-to-sprite lookup indices.
- **`1.NUM` / `2.NUM`** (5,609 B): 70 levels × 40 `uint16 LE` spawn positions (`1.NUM`) and monster HP/strength (`2.NUM`).
- **`7.NUM` / `1.BIN`** (6,053 B): 71 levels × 21 rows of `MBF32` 20-bit column bitmasks (`7.NUM` = master dungeon layout; `1.BIN` = slot 1 explored fog-of-war).
- **`H1.OVL`..`H8.OVL`**: Plain ASCII help overlays (`~` = highlighted header).
