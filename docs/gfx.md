# gfx

`tools/sp_gfx.py` converts PNG and BMP images into ZX Spectrum Next data files: Layer 2 images, sprite patterns, tile definitions and tilemaps, palettes, ULA screens, 1-bit fonts, and the blocks of an `iso3d` map. Each file has the byte layout that the library functions load, or that the hardware reads.

It needs Python 3.9 or later and nothing outside Python's standard library. Run it as `sp.py gfx COMMAND ...`, or on its own as `python3 tools/sp_gfx.py COMMAND ...`. Both take the same commands and options.

`sp.py gfx --help` lists the commands. `sp.py gfx COMMAND --help` describes one command.

## Commands

| Command | Writes |
|---|---|
| `palette` | A palette file from an image's colours, or the standard palette. |
| `layer2` | A Layer 2 image (`.nxi` or `.sl2`) and its palette (`.nxp`). |
| `sprites` | Sprite patterns (`.spr`) and their palette (`.nxp`). |
| `tiles` | Tile definitions (`.nxt`), a tilemap (`.nxm`) and a palette (`.nxp`). |
| `tilemap` | A tilemap (`.nxm`) from a `.tmx` tile map file. |
| `iso3d` | The blocks of an `iso3d` map (`.blk`), a C header (`.h`) and an index (`.idx`), from an isometric `.tmx` tile map file. |
| `scr` | A ULA screen (`.scr`). |
| `font` | A 1-bit font (`.fnt`). |
| `reduce` | An 8-bit palette PNG that uses only Next colours. |
| `scale` | A PNG scaled by whole numbers. |
| `inspect` | Nothing. It describes a file. |

Each command writes its files next to the input file, with the input's name and a new extension, unless `--out` gives another name. It prints one line for each file that it writes, with the size. It never writes over its input file.

## Input images

| Format | Read |
|---|---|
| PNG | Every colour type and bit depth: greyscale (1, 2, 4, 8, 16 bits), RGB (8, 16), palette (1, 2, 4, 8), greyscale with alpha (8, 16), RGBA (8, 16). Interlaced (Adam7) or not. A `tRNS` chunk gives the alpha of palette colours, or the transparent colour of a greyscale or RGB image. |
| BMP | Uncompressed, 1, 4 or 8 bits per pixel (a palette image), with a header of 40 bytes or more. Rows stored bottom-up (positive height) or top-down (negative height). |

An image is read in one of two ways. The command prints which one it used.

- **Palette image** (a palette PNG, or any BMP that is read): each pixel keeps its palette index as it was painted. The colours come from the file's palette. This is the only way in which the artist chooses which index means what. Alpha in a palette PNG is not used.
- **True-colour image** (greyscale, RGB or alpha PNG): the command reduces the image to palette indexes first, with the same steps as the `reduce` command. The indexes are new, so use the palette that the command writes with them. A pixel whose alpha is at or below `--alpha-threshold` (default 127) gets the transparent index.

Convert other formats, and BMP files with 16, 24 or 32 bits per pixel, to PNG first.

## Colours

### 3-bit levels

A Next colour has three bits each of red, green and blue. The 8-bit value of each 3-bit level is `round(level * 255 / 7)`:

| Level | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|---|
| 8-bit value | 0 | 36 | 73 | 109 | 146 | 182 | 219 | 255 |

`--round` chooses how an 8-bit channel `c` becomes a level. Each channel is done on its own.

| `--round` | Rule | Examples |
|---|---|---|
| `nearest` (default) | The nearest of the eight values above. When `c` is exactly between two, the lower level. | 164 gives 4, 237 gives 6 |
| `round` | `c * 7 / 255`, rounded to the nearest integer, halves up. | 164 gives 5, 237 gives 7 |
| `floor` | `c * 7 / 255`, rounded down. | 35 gives 0 |
| `ceil` | `c * 7 / 255`, rounded up. | 1 gives 1 |

### Palette entries

A palette entry is two bytes, the two bytes that NextReg 0x44 takes, in that order. It is the 9-bit form of [palette.md](palette.md).

- Byte 0: `RRRGGGBB`, the red level, the green level and the top two bits of the blue level.
- Byte 1: bit 0 is the lowest bit of the blue level. Bit 7 is the Layer 2 priority bit, set only by `--priority-indexes`. The other bits are 0.

Examples:

| 8-bit colour | `--round` | Levels | Entry bytes |
|---|---|---|---|
| (0, 0, 255) | any | 0 0 7 | `03 01` |
| (164, 164, 164) | `nearest` | 4 4 4 | `92 00` |
| (164, 164, 164) | `round` | 5 5 5 | `B6 01` |
| (255, 255, 255) | `round` | 7 7 7 | `FF 01` |
| (128, 0, 0) | `round` | 4 0 0 | `80 00` |

### The standard palette

In the standard palette, index `i` has the colour `RRRGGGBB` = `i`. Its blue level is the two blue bits widened to three bits as NextReg 0x41 does: `00`, `01`, `10`, `11` become levels 0, 3, 5, 7. In the 9-bit form, entry `i` is the bytes `i` and `1` when the two blue bits are not `00`, otherwise `i` and `0`. `sp_pal_8bit_ramp` loads this palette into the hardware.

`--std` makes a command use the standard palette. Each pixel's colour becomes the standard index nearest to it: red and green by `--round`, and blue to the nearest of the levels 0, 3, 5, 7 (with `--round nearest`) or to the 3-bit level shifted right by one (with the other methods). For example, (164, 164, 164) becomes index `0x92`. Magenta (255, 0, 255) becomes index `0xE3`. `--std` is for 8-bit data only.

### Packing the colours: `--min`

`--min` makes the used colours a short list:

1. Every colour that a pixel uses is converted to levels.
2. The colours are sorted by red, then green, then blue, and repeated colours are removed.
3. The colours get indexes from 0 in that order, and every pixel gets its colour's new index. Entries after the last colour are black.

The transparent index (`--transparent-index`, or 0xE3 for 8-bit sprites) keeps its place and its colour when pixels use it. The command prints the number of colours. For 4-bit data, use `--min` when an image uses 16 colours or fewer but with indexes above 15.

### Transparent pixels

The hardware compares pixels with a transparency value that the program sets:

- Layer 2 compares the colour byte `RRRGGGBB` of the pixel with NextReg 0x14 (reset value 0xE3).
- Sprites compare the pattern pixel (the index) with NextReg 0x4B (reset value 0xE3). For 4-bit sprites only the low 4 bits are compared. See `sp_spr_transparency_set` in [sprite.md](sprite.md).
- Tiles compare the 4-bit pixel with NextReg 0x4C (reset value 0x0F).

The commands do not choose a transparent colour from a palette image. The artist paints transparent pixels with the index that the program sets. For a true-colour image, the transparent pixels get the index given by `--transparent-index`. For 8-bit data the default is 0xE3. For 4-bit and 1-bit data there is no default: when the image has transparent pixels, the command stops and asks for `--transparent-index`. In a palette that the command makes, the transparent entry is magenta (255, 0, 255), whose colour byte is 0xE3.

The `layer2` command prints a note when the image uses a palette entry whose colour byte is 0xE3, because Layer 2 does not show that colour while NextReg 0x14 holds 0xE3.

### Options shared by the image commands

`palette`, `layer2`, `sprites`, `tiles` and `reduce` take these options:

| Option | Meaning |
|---|---|
| `--round nearest\|round\|floor\|ceil` | How an 8-bit channel becomes a 3-bit level (default `nearest`). |
| `--std` | Use the standard palette. |
| `--min` | Sort the used colours, remove repeats, and number them from 0. Not for `reduce`. |
| `--dither none\|fs\|bayer4\|bayer8` | Dithering when a true-colour image is reduced (default `none`). Not used for palette images. |
| `--alpha-threshold N` | True-colour pixels with alpha N or less are transparent (default 127). |
| `--transparent-index N` | The index of transparent pixels. Numbers can be decimal or hex (`0xE3`). |

## Output files and the functions that use them

| File | Content | Loaded by |
|---|---|---|
| `.nxp` | Palette entries, 2 bytes each (the 9-bit form above). 256 entries (512 bytes), or 16 entries (32 bytes) for 4-bit data. | `sp_pal_9bit_load(palette, first, src, size / 2)`. A count of 256 becomes 0 in the `uint8_t` argument, which means 256. |
| `.rgb332` | Palette entries, 1 byte each, `RRRGGGBB`. 256 or 16 bytes. | `sp_pal_8bit_load(palette, first, src, size)`. A count of 256 becomes 0 in the `uint8_t` argument, which means 256. The hardware sets the lowest blue bit to the OR of the two blue bits. |
| `.act` | 256 entries of 3 bytes: red, green, blue as 8-bit values. No header. | No library function. It is for image editors. |
| `.nxi` | A Layer 2 image, with an optional palette first. | No library function loads a whole image. The program copies the bytes into Layer 2 memory in the order of the "Memory order" table in [layer2.md](layer2.md). The 16K parts of `--split` can be compressed with z88dk's zx7 compressor and loaded with the zx7 load function of the image's mode, for example `sp_l2_320_zx7_load(part, src)`. |
| `.sl2` | A Layer 2 image, with an optional palette last. | As `.nxi`. |
| `.spr` | Sprite patterns, 256 bytes (8-bit) or 128 bytes (4-bit) each, with an optional palette first. | `sp_spr_8bpp_pattern_upload(first, size / 256, src)` or `sp_spr_4bpp_pattern_upload(first, size / 128, src)`. With an embedded palette, `src` starts after the palette (512 or 32 bytes). |
| `.nxt` | Tile definitions, 32 bytes (4-bit) or 8 bytes (text mode) each. | No library function. Copy it to the tile definitions address set with `sp_tmap_setup` (`defs_base`, NextReg 0x6F). Tile `n` is at `32 * n` (4-bit) or `8 * n` (text mode). |
| `.nxm` | A tilemap, 1 or 2 bytes per entry, row by row. | `sp_tmap_restore(buf)`, when the map is 40x32 or 80x32 and its entry size is the cell size given to `sp_tmap_setup`. Other sizes: copy each row into the map. See [tilemap.md](tilemap.md). |
| `.blk` | Blocks of `iso3d`, 8 bytes each. | No library function. The program's blocks function gives them to `sp_iso_block`. |
| `.idx` | The index of a `.blk` file, 2 bytes per entry. | No library function. The program's blocks function reads it. |
| `.scr` | A ULA screen, 6912 bytes (or 6144 with `--attrs no`). | No library function. Copy it to the ULA screen at 0x4000. |
| `.fnt` | A 1-bit font, 8 bytes per character. | No library function. It has the text-mode tile layout that `sp_font_rom_copy` writes. Copy it to `defs + 8 * code`, where `code` is the first character's code. |
| `.png` | An 8-bit palette PNG from `reduce`. | The other commands read it as a palette image. |

To load a palette, choose the palette with an `RPC_SELECT_*` value (see [palette.md](palette.md)). A 16-entry palette for a 4-bit layer with palette offset `k` goes at `first = 16 * k`.

## sp.py gfx palette

```
sp.py gfx palette [IMAGE] [--bits 8|4] [--format nxp|rgb332|act] [--priority-indexes LIST] [--out FILE]
                  [shared options]
```

Writes a palette file from the colours of `IMAGE`. For a palette image these are the file's palette colours, converted to levels. For a true-colour image these are the colours of the reduced image. With `--std` and no `IMAGE`, it writes the standard palette, and `--out` is needed.

- `--bits 8` (default): 256 entries. Entries past the image's palette are black.
- `--bits 4`: 16 entries. The image must use only indexes 0 to 15 (`--min` can pack them).
- `--format nxp` (default): 2 bytes per entry, extension `.nxp`. `--format rgb332`: 1 byte per entry, extension `.rgb332`. `--format act`: 768 bytes, extension `.act`; it always has 256 entries, and with `--bits 4` the entries after 15 are black.
- `--priority-indexes LIST`: set bit 7 of byte 1 (the Layer 2 priority bit) in these entries. LIST is numbers and ranges, for example `1,2,16-31`. For `--format nxp` only.

Example: a 4-entry palette image with black, red (255, 0, 0), green (0, 255, 0) and blue (0, 0, 255) gives a `.nxp` that starts `00 00 E0 00 1C 00 03 01`, followed by 504 zero bytes.

```
sp.py gfx palette --std --out std.nxp
sp.py gfx palette hero.png --bits 4 --min --out hero.nxp
```

## sp.py gfx layer2

```
sp.py gfx layer2 IMAGE --mode 256x192|320x256|640x256 [--format nxi|sl2] [--palette sep|embed|none]
                 [--priority-indexes LIST] [--split] [--out FILE] [shared options]
```

Writes a Layer 2 image. The image must be exactly the mode's size, or the command stops.

| `--mode` | Pixel | Bytes | Byte of pixel (x, y) |
|---|---|---|---|
| `256x192` | 8 bits | 49152 | `y*256 + x` (rows) |
| `320x256` | 8 bits | 81920 | `x*256 + y` (columns, each top to bottom) |
| `640x256` | 4 bits | 81920 | `(x/2)*256 + y`. Even `x` is bits 7:4, odd `x` is bits 3:0. |

In 640x256 mode every pixel must use an index from 0 to 15. The palette has 16 entries. The program chooses the palette offset with `sp_l2_mode_set`.

- `--palette sep` (default): the palette goes in a `.nxp` file with the same name. `embed`: the palette goes in the image file: first for `--format nxi`, last for `--format sl2`. `none`: no palette.
- The palette is 512 bytes (256 entries) for the 8-bit modes and 32 bytes (16 entries) for 640x256.
- `--format nxi` (default) or `sl2` chooses the extension and where an embedded palette goes. Without an embedded palette the two files are the same.
- `--split`: writes the image as 16384-byte files `NAME_0.nxi`, `NAME_1.nxi`, and so on, one for each 16K part of Layer 2: 3 for 256x192, 5 for the other modes. Not with `--palette embed`.

A 320x256 image and a 640x256 image without a palette are the same size. The file does not say which it is; the program must know.

```
sp.py gfx layer2 title.png --mode 320x256
sp.py gfx layer2 title.png --mode 256x192 --palette embed --format sl2
sp.py gfx layer2 back.png --mode 320x256 --split --palette sep
```

## sp.py gfx sprites

```
sp.py gfx sprites IMAGE [--bits 8|4] [--cell WxH] [--transparent-index N] [--remap-transparent N=M] [--skip-empty]
                  [--palette sep|embed|none] [--out FILE] [shared options]
```

Cuts a sprite sheet into cells and writes one pattern for each cell. Cells are taken left to right, then the next row of cells down. The image width and height must be whole numbers of cells.

| `--bits` | Pattern | Bytes |
|---|---|---|
| 8 (default) | 16 rows of 16 pixels, one byte per pixel, row by row. | 256 |
| 4 | 16 rows of 8 bytes. Each byte holds two pixels: the left pixel in bits 7:4, the right pixel in bits 3:0. | 128 |

For example, a 4-bit row of indexes 0 to 15 gives the bytes `01 23 45 67 89 AB CD EF`.

- `--cell WxH`: the cell size, default `16x16`, the hardware pattern size. Other sizes write `W*H` bytes (8-bit) or `W*H/2` bytes (4-bit) per cell, in the same order; they are not sprite patterns as they are. For 4-bit, `W` must be even.
- 4-bit patterns use indexes 0 to 15 only. The program gives the palette offset in the sprite attributes.
- `--transparent-index N`: the transparent index. Default 0xE3 for 8-bit. For 4-bit it is 0 to 15 and has no default.
- `--remap-transparent N=M`: every pixel with index N gets index M, and palette entry M gets the colour of entry N. This is done before `--min`.
- `--skip-empty`: a cell whose pixels all have the transparent index is not written. The command prints the cells it skipped, so pattern numbers after a skipped cell are one lower. For 4-bit, `--transparent-index` is needed.
- `--palette sep` (default): a `.nxp` file with the same name. `embed`: the palette first in the `.spr` file. `none`: no palette. The palette is 256 entries for 8-bit and 16 entries for 4-bit.
- The command warns when there are more patterns than pattern RAM holds at once (64 8-bit or 128 4-bit).

```
sp.py gfx sprites hero.png
sp.py gfx sprites bullets.png --bits 4 --transparent-index 0 --skip-empty
```

## sp.py gfx tiles

```
sp.py gfx tiles IMAGE [--bits 4|1] [--text-mode] [--dedupe none|repeat|mirror|rotate]
                [--pal-offset N | --pal-from-index] [--tile-offset N] [--map-entry 1|2]
                [--palette sep|none] [--out PREFIX] [shared options]
```

Cuts the image into 8x8 cells, left to right then down, and writes `PREFIX.nxt` (tile definitions), `PREFIX.nxm` (the map, one entry per cell) and `PREFIX.nxp` (the palette). The default PREFIX is the input file name without its extension. The image width and height must be multiples of 8.

### Tile definitions (`.nxt`)

| Mode | Bytes per tile | Layout |
|---|---|---|
| `--bits 4` (default) | 32 | Four bytes per row, top row first. Each byte holds two pixels, the left pixel in bits 7:4. Byte `4*row + column/2`. |
| `--bits 1` or `--text-mode` | 8 | One byte per row, top row first. Bit 7 is the leftmost pixel. The text-mode tile format (NextReg 0x6B bit 3). |

For example, a 4-bit row of indexes 1, 4, 7, 3, 6, 2, 5, 1 gives the bytes `14 73 62 51`.

4-bit pixels must be indexes 0 to 15, unless `--pal-from-index` is used. In text mode a pixel is 1 when its index is not 0, unless `--pal-from-index` is used. A true-colour image is reduced to 16 colours (4-bit) or 2 colours (text mode); in text mode the first of the two colours in red, green, blue order becomes 0.

### Repeated tiles: `--dedupe`

| `--dedupe` | A cell reuses an earlier tile when |
|---|---|
| `none` (default) | Never. Every cell is a new tile. |
| `repeat` | The cell is equal to the tile. |
| `mirror` | The cell is equal to the tile shown with no flags, X mirror, Y mirror, or both. |
| `rotate` | As `mirror`, and also with the rotate flag and each mirror. All 8 views. |

The views are the hardware's. For a screen pixel at column `x`, row `y` of a cell: `fx` is `7-x` when the X mirror bit is not equal to the rotate bit, otherwise `x`; `fy` is `7-y` when the Y mirror bit is set, otherwise `y`. Without rotate the hardware shows the tile's pixel at column `fx`, row `fy`. With rotate it shows column `fy`, row `fx`.

The command tries the views in this order and uses the first one that matches any earlier tile: no flags, X, Y, X+Y, rotate, rotate+X, rotate+Y, rotate+X+Y. The map entry gets the flags of that view. Text mode has no mirror or rotate, so it allows `none` and `repeat` only.

### Map entries (`.nxm`)

Entries are row by row, left to right, one for each cell. The map is `width/8` by `height/8` entries. The tile number is the tile's position in the `.nxt` file plus `--tile-offset N` (default 0).

- `--map-entry 2` (default): two bytes, the hardware tilemap entry. Byte 0 is tile number bits 7:0. Byte 1 is the attribute: bits 7:4 palette offset, bit 3 X mirror, bit 2 Y mirror, bit 1 rotate, bit 0 tile number bit 8. In text mode byte 1 is the palette offset in bits 7:1 and tile number bit 8 in bit 0. Tile numbers go up to 511; numbers above 255 need 512-tile mode (NextReg 0x6B bit 1).
- `--map-entry 1`: one byte, the tile number, 0 to 255 (NextReg 0x6B bit 5 mode; every cell takes its attribute from NextReg 0x6C). The command refuses `--dedupe mirror`, `--dedupe rotate`, `--pal-offset` and `--pal-from-index` with 1-byte entries, because they need the attribute byte.

For example, tile 5 with palette offset 3 and X mirror is the entry `05 38`.

### Palette offsets

- `--pal-offset N`: every entry gets palette offset N: 0 to 15 for 4-bit tiles, 0 to 127 for text mode.
- `--pal-from-index`: each cell takes its palette offset from its pixel indexes. For 4-bit tiles, all pixels of a cell must use indexes `16k` to `16k+15`; the tile holds the low 4 bits and the entry gets offset `k`. In text mode, all pixels of a cell must use indexes `2k` and `2k+1`; the tile holds the lowest bit and the entry gets offset `k`. A cell that mixes offsets stops the command with its position. With `--dedupe`, cells with the same tile data share a tile even when their offsets differ.

### Palette (`.nxp`)

- 4-bit tiles: 16 entries (32 bytes). With `--pal-from-index`: 256 entries (512 bytes).
- Text mode: no palette, because the pixels are 0 or 1. With `--pal-from-index`: 256 entries.
- `--palette none`: no palette file.

The command prints a note when the map is not 40x32 or 80x32, the sizes that `sp_tmap_restore` copies.

```
sp.py gfx tiles level1.png --dedupe rotate --out build/level1
sp.py gfx tiles font.png --text-mode --dedupe repeat --pal-offset 2
```

## sp.py gfx tilemap

```
sp.py gfx tilemap FILE.tmx [--blank N] [--map-entry 1|2] [--out FILE]
```

Converts the first tile layer of a `.tmx` tile map (XML) into a `.nxm` map. The layer data must be in CSV form, and the map must have a fixed size. Base64 data and maps made of chunks are refused. When the file has more than one tile layer, the command converts the first and prints a note.

- Each cell value is a tile number plus flip flags. The tile number is the cell value minus the `firstgid` of the tileset. With more than one tileset, the lowest `firstgid` is used.
- A cell value of 0 is an empty cell. It gets tile `--blank N` (default 0) and no flags.
- The flags in the top bits of the cell value become attribute bits. Bit 31 is the horizontal flag (H), bit 30 the vertical flag (V), bit 29 the diagonal flag (D). The diagonal flag swaps x and y first; the horizontal and vertical flags then mirror the result.

| Flags | Attribute bits | Byte 1 |
|---|---|---|
| none | none | `00` |
| H | X mirror | `08` |
| V | Y mirror | `04` |
| H V | X mirror, Y mirror | `0C` |
| D | rotate, X mirror | `0A` |
| D H | rotate | `02` |
| D V | rotate, X mirror, Y mirror | `0E` |
| D H V | rotate, Y mirror | `06` |

- `--map-entry 2` (default): two bytes per entry, as for `tiles`. Tile numbers 0 to 511.
- `--map-entry 1`: one byte per entry, tile numbers 0 to 255. A flipped cell stops the command, with its position.

To make the tile definitions for the map, convert the tile set image with `sp.py gfx tiles --dedupe none`, so that tile `n` of the image is tile `n` of the `.nxt` file.

```
sp.py gfx tilemap level1.tmx --out build/level1.nxm
```

## sp.py gfx iso3d

```
sp.py gfx iso3d FILE.tmx [--cell N] [--step N] [--depth DX,DY,DZ] [--index] [--project FILE] [--out PREFIX]
```

Converts an isometric `.tmx` tile map into the blocks that the `iso3d` folder draws, and a C header with the sizes and places of the map. The map is text, so it can be edited in Tiled or in a plain editor, and the files that the command writes are build output.

The map must be isometric and have a fixed size, with its tile layers in CSV form and outside layer groups. The tilesets are in the map, or in `.tsx` files that it names.

| Option | Meaning |
|---|---|
| `--cell N` | World units in a cell, along x and along y. Default 16. |
| `--step N` | World units of height between tile layers that have no property `z`. Default 16. |
| `--depth DX,DY,DZ` | Sort the blocks from back to front. Give `dx`, `dy` and `dz` of the program's `sp_iso_view_t`. When DX is negative, write `--depth=-1,1,1`. |
| `--index` | Group the blocks by cell, and write `PREFIX.idx`. |
| `--project FILE` | The `.tiled-project` file with the classes of the objects. |
| `--out PREFIX` | Write `PREFIX.blk`, `PREFIX.h` and `PREFIX.idx`. Default: the name of the map without `.tmx`. |

```
sp.py gfx iso3d art/map/world.tmx --project art/map/game.tiled-project --depth 1,1,1 --out build/map/world
```

### Tile layers

A tile layer is one height of the world. Each cell with a tile makes a block:

- x is the column times `--cell`, and y is the row times `--cell`.
- z is the layer's property `z`, a whole number. A layer without it gets `--step` times the number of tile layers below it.
- pic is the cell value minus the lowest `firstgid` of the map: tile 0 of the first tileset is picture 0. It is at most 255. With more than one tileset, the order of their `firstgid` must be the order of your table of pictures.
- A tile that is flipped horizontally gets `SP_ISO_MIRROR`. Any other flip or rotation stops the command.
- The blocks of a layer with the property `floor`, a bool that is true, get `SP_ISO_FLOOR`.

Hidden layers are converted too.

### Sizes and heights

The height of a block comes from `z` only. With these values in the file, the picture of the map in an editor agrees with the engine's:

| In the `.tmx` file | Value |
|---|---|
| `tilewidth` of the map | `2 * ((cell * xx) >> shift)` |
| `tileheight` of the map | `2 * ((cell * yx) >> shift)` |
| `offsety` of a layer | `-((z * yz) >> shift)` |

The names are those of `sp_iso_view_t`, for a view where `xy` is `-xx` and `yy` is `yx`. With cells of 16 units and the view 2, -2, 1, 1, 2, shift 1, the tiles are 32x16 and the offset is `-z`.

The bottom left corner of a tile's picture is at the bottom left corner of its cell. So for a picture of `h` rows, `left` in `sp_iso_pic_t` is minus half the `tilewidth`, and `up` is the `tileheight` minus `h`.

### Objects

An object with a name makes names in the header. Only points and rectangles along the cells are converted; any other shape stops the command. z is that of the object layer, by the same rule as for a tile layer. The numbers are in world units, rounded to the nearest. An object without a name is left out, and the command prints a note.

Several objects with the same name make a list. They must be all points or all rectangles, with the same class.

With `--project`, an object with a class that the project does not have for objects stops the command. Each member of the class that is an int, a bool or an enum makes a name too. Its value is that of the object, or the default in the project. Any other type of member stops the command. An enum gives the place of the value in its list, from 0. An enum of flags gives the sum of the bits, 1 for the first value. Properties of an object that its class does not have are not converted. Without `--project`, classes are not used.

### The header

The names start with the name of the map file, in capitals, with `_` for each run of other characters than letters and digits. `world.tmx` with an object `hero` of a class with the member `speed` gives:

| Name | Value |
|---|---|
| `WORLD_BLOCKS` | The number of blocks. |
| `WORLD_COLUMNS`, `WORLD_ROWS` | The size of the map in cells. |
| `WORLD_CELL` | `--cell`. |
| `WORLD_HERO_COUNT` | The number of objects called `hero`. |
| `WORLD_HERO_X`, `_Y`, `_Z` | The place. Only when there is one `hero`. |
| `WORLD_HERO_XSIZE`, `_YSIZE` | The size of a rectangle. Only when there is one `hero`. |
| `WORLD_HERO_LIST` | `{ x, y, z }` or `{ x, y, z, xsize, ysize }` for each `hero`, with commas between. |
| `WORLD_HERO_SPEED` | The member. Only when there is one `hero`. |
| `WORLD_HERO_SPEED_LIST` | The member for each `hero`, in the order of `WORLD_HERO_LIST`. |

```c
static const int16_t guards[WORLD_GUARD_COUNT][3] = { WORLD_GUARD_LIST };
static const uint8_t guard_speeds[WORLD_GUARD_COUNT] = { WORLD_GUARD_SPEED_LIST };
```

### Blocks (`.blk`)

Each block is an `sp_iso_block_t`, 8 bytes, with the low byte of each word first:

| Bytes | Field |
|---|---|
| 0, 1 | x |
| 2, 3 | y |
| 4, 5 | z |
| 6 | pic |
| 7 | flags |

There are at most 65535 blocks. An 8K page holds 1024, and no block crosses from one page to the next: block `n` is at byte `(n & 1023) * 8` of page `n >> 10`.

Without `--depth`, the blocks are in the order of the layers, and by row and column in each. With it, the floor blocks come first, then the others with the smallest depth first. Blocks of the same depth stay in the order of the layers.

### Index (`.idx`)

With `--index`, the blocks are grouped by cell: row by row, and by column in each row. In a cell they have the order above. The index has a 2-byte entry for each cell, low byte first, with the number of the cell's first block, and one more entry at the end with the number of blocks. So the blocks of a cell go from its entry up to the next entry, and the cells of a row that are side by side have their blocks side by side:

```c
/* the blocks of columns c0 to c1 of a row, with the .idx and the .blk file each in one page */
const uint16_t *cell = index + row * WORLD_COLUMNS;
const sp_iso_block_t *b = blocks + cell[c0], *end = blocks + cell[c1 + 1];
while (b != end)
    sp_iso_block(b++);
```

An 8K page holds 4096 entries. In a larger index, an entry and the next one can be in different pages.

### In a Makefile

One run writes all the files, so the rule is a pattern rule with all of them as targets. The map's `.tsx` files and the project file are prerequisites too:

```make
MAP_DIR := $(BUILD_DIR)/map

$(MAP_DIR)/%.blk $(MAP_DIR)/%.h $(MAP_DIR)/%.idx: art/map/%.tmx art/map/blocks.tsx art/map/$(NAME).tiled-project
	$(Q)mkdir -p $(MAP_DIR)
	$(SAY) "  MAP   $<"
	$(Q)$(SP_PY) gfx iso3d $< --project art/map/$(NAME).tiled-project --depth 1,1,1 --index --out $(MAP_DIR)/$* >/dev/null
```

## sp.py gfx scr

```
sp.py gfx scr IMAGE [--attrs yes|no] [--out FILE]
```

Writes a ULA screen from a 256x192 image (any input type). The file is 6912 bytes: 6144 bytes of bitmap, then 768 attribute bytes. With `--attrs no` it is the 6144 bitmap bytes only.

- **Bitmap.** Pixel (x, y) is in the byte at `((y & 0xC0) << 5) | ((y & 7) << 8) | ((y & 0x38) << 2) | (x >> 3)`, bit `7 - (x & 7)`. A set bit shows the ink colour.
- **Attributes.** One byte for each 8x8 cell, row by row: bit 7 flash (always 0), bit 6 bright, bits 5:3 paper, bits 2:0 ink.

Each pixel becomes the nearest of the 15 ULA colours. A channel that is on has the value 205 or 215 (normal) or 255 (bright); black is (0, 0, 0) and has no bright form. The command warns when pixels are more than 40 from every ULA colour (straight-line distance in 8-bit RGB).

| Colour number | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|---|
| Colour | black | blue | red | magenta | green | cyan | yellow | white |

Each cell is made by these rules:

1. A cell can have two colours. A third colour stops the command, with the cell's column and row and its colours.
2. The first colour in the cell (reading row by row, left to right) is the paper, and the other colour is the ink. Pixels of the ink colour are set bits.
3. A cell with one colour: look at the previous cell (to the left, or the end of the row above) as it was finally stored, after its rule 4 swap. When its paper colour is this cell's colour, its ink colour becomes this cell's second colour. Otherwise the second colour is black. Rule 4 then runs on this pair. Examples, for a blue-only cell: after a cell of blue then green (stored as `21`), it gets `01` with all pixel bytes `FF`; after a cell of blue then bright green (stored as `4C`), it gets `4C` with all pixel bytes `00`.
4. The paper field is the paper's colour number times 8, plus 0x40 when the paper is bright. The ink field is the ink's colour number, plus 0x40 when the ink is bright. When the paper field is higher than the ink field, the two colours are swapped and every bit of the cell is inverted. The picture does not change. Examples (first colour, second colour: attribute): white, red: `17` (swapped); white, bright red: `7A` (not swapped, 0x38 is lower than 0x42); bright red, white: `7A` (swapped); bright white, blue: `4F` (swapped).
5. The attribute is the paper field, OR the ink field, OR 0x40 when either colour is bright.
6. A cell with a bright colour and a normal colour (neither black) shows both bright; the command warns and lists those cells.

```
sp.py gfx scr loading.png
```

## sp.py gfx font

```
sp.py gfx font IMAGE [--threshold N] [--out FILE]
```

Cuts a sheet of 8x8 characters, left to right then down, and writes 8 bytes for each character: one byte per row, top row first, bit 7 the leftmost pixel. The image width and height must be multiples of 8.

- Palette image: a pixel is set when its index is not 0.
- True-colour image: a pixel is set when its alpha is 128 or more and its red, green and blue are all `--threshold` or more (default 128).

For example, a character with a diagonal line from the top left gives `80 40 20 10 08 04 02 01`.

```
sp.py gfx font charset.png --out build/charset.fnt
```

## sp.py gfx reduce

```
sp.py gfx reduce IMAGE [--colors N | --std | --palette-from FILE] [--dither none|fs|bayer4|bayer8]
                 [--alpha-threshold N] [--transparent-index N] [--round METHOD] [--out PNG]
```

Turns any image into an 8-bit palette PNG whose colours are all Next colours. The other commands then read it as a palette image. The default output is `IMAGE_reduced.png`. The image commands do the same steps themselves when they are given a true-colour image.

The palette is one of these:

- **A new palette** of at most `--colors N` entries (1 to 256, default 256). Each pixel is first moved to its nearest Next colour with `--round`. When the image then has `N` colours or fewer, those colours are the palette. Otherwise the palette is chosen by median cut: all colours start in one box; the box with the widest range in one channel is split at the median along that channel, until there are `N` boxes. Each box's colour is its average, moved to the nearest Next colour. The palette is sorted by red, then green, then blue.
- **The standard palette**, with `--std`.
- **A palette file**, with `--palette-from FILE`: a `.nxp` file (2 to 512 bytes), a `.act` file (768 bytes, or 772 with a colour count at the end), or a text `.pal` file whose first line is `JASC-PAL`, then a version line, then the colour count, then one `R G B` line per colour.

Each pixel then gets the palette entry nearest to it (straight-line distance in 8-bit RGB; when two are equal, the lower index).

- `--dither none` (default): no dithering. The output is the same each time.
- `--dither fs`: error diffusion. Rows are done top to bottom, left to right. The difference between a pixel and its chosen colour goes 7/16 to the pixel on the right, and 3/16, 5/16 and 1/16 to the pixels below left, below and below right.
- `--dither bayer4` and `bayer8`: ordered dithering with a 4x4 or 8x8 threshold matrix. Before the nearest colour is chosen, each channel gets an offset of up to half of one 3-bit step (about 18), from the matrix position of the pixel. This is good for sprites and animation, because it does not move from frame to frame.

Transparent pixels (alpha at or below `--alpha-threshold`, default 127) get the index `--transparent-index`, which no other pixel uses. The default is 0xE3 when the palette has more than 0xE3 entries. Otherwise, an image with transparent pixels needs `--transparent-index`, and it must be lower than `--colors`. In a new palette that entry is magenta (255, 0, 255). The PNG marks it as transparent in its `tRNS` chunk.

```
sp.py gfx reduce photo.png --colors 256 --dither fs
sp.py gfx reduce hero.png --colors 16 --transparent-index 0 --out hero16.png
sp.py gfx sprites hero16.png --bits 4 --transparent-index 0
```

## sp.py gfx scale

```
sp.py gfx scale IN OUT [--x N] [--y M]
```

Scales an image by whole numbers, with no smoothing: each pixel of `IN` becomes a block of N by M pixels in `OUT`. `IN` is any image that the commands read (PNG or BMP). `OUT` is an 8-bit RGB PNG, or an 8-bit RGBA PNG when any pixel of `IN` has alpha other than 255. A palette image is written as its colours. `--x` and `--y` are 1 to 64 (default 1). `OUT` cannot be `IN`.

Screen snapshots of the Next from an emulator can have pixels twice as tall as they are wide. To show one with the right shape, double its height:

```
sp.py gfx scale snap.png snap_view.png --y 2
```

## sp.py gfx inspect

```
sp.py gfx inspect FILE
```

Prints what a file is, from its extension and its size: `.nxi`, `.sl2` (the Layer 2 modes and palette sizes that match), `.nxp` (entries, priority bits, and the first 16 entries as levels), `.spr` (number of 8-bit and 4-bit patterns), `.nxt` (number of tiles), `.nxm` (map sizes that match, and with 2-byte entries the tile range, palette offsets and flag counts), `.scr`, `.fnt`. For a PNG or BMP image it prints the size, the type, and the number of colours.

## Errors

Every error is one line on standard error, `sp.py gfx: error: ...` (`sp_gfx.py: error: ...` when run on its own), with no traceback. The lines printed before it show what the command had done. A file that the command had already written stays. The exit status is 0 for success, 1 for an error and 2 for a usage error (an unknown option or a missing argument).

| Message contains | Cause |
|---|---|
| `no such file` | The input file does not exist. |
| `is not a PNG or BMP file` | The input is another format. |
| `PNG chunk ... is damaged`, `ends early`, `image data is damaged` | The PNG file is damaged or cut short. |
| `bits per pixel; only 1, 4 and 8-bit` | A BMP with 16, 24 or 32 bits per pixel. Save it as PNG. |
| `is compressed` | A compressed BMP. |
| `needs exactly` | The image is not the size of the Layer 2 mode. |
| `is not a whole number of` | The image size is not a multiple of the cell, tile or character size. |
| `uses index N ... 0 to 15` | 4-bit data with an index above 15. Repaint, or use `--min` or `--pal-from-index`. |
| `has transparent pixels` | A true-colour image has transparent pixels, and there is no default transparent index (4-bit or 1-bit data, or a palette of 0xE3 entries or fewer). Give `--transparent-index`. |
| `mixes palette offsets` | With `--pal-from-index`, one cell uses indexes from two palette offsets. |
| `only 2-byte map entries have`, `1-byte map entries` | An option or a cell needs the attribute byte. Use `--map-entry 2`. |
| `more than 511` | More tiles than a tilemap can number. |
| `has 3 colours` (or more) | A ULA cell with more than two colours. The message gives the cell and its colours. |
| `the layer data is not CSV` | The `.tmx` file stores its layer in another form. |
| `not isometric`, `is infinite`, `layer group` | `iso3d` cannot convert this kind of map. |
| `is flipped vertically or rotated` | A block can only be flipped horizontally. |
| `is not in a tileset of the map` | A cell has a tile number that no tileset of the map has. |
| `has no such class for objects` | The object's class is not in the `--project` file, or the project does not let objects use it. |
| `only int, bool and enum members` | The object's class has a member of another type. |
| `both make the name` | Two objects or members give the same name in the header. Rename one. |
| `cannot write` | The output file cannot be written, for example because its folder does not exist. |

## Tests

`tools/tests/test_sp_gfx.py` checks every output format byte by byte, with small images that the test builds itself. `tools/tests/test_sp_gfx_iso3d.py` does the same for `iso3d`, with small maps. Run them in the `tools` folder:

```
python3 -m unittest
```
