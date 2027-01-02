# 06-haggis: an isometric game from a map

The program is [examples/06-haggis](../../examples/06-haggis/), a NEX. You are a piper in a glen, seen from above and from the side. Wild haggis run about in it. They follow your pipes, and you lead them into a pen before the time is over.

You will learn:

- how to start a game with the isometric engine, and how to give it your own pictures;
- how to make the world as a map in Tiled, with the places of the characters and the numbers that a player feels;
- how the engine decides what is in front, and how to choose the numbers for it;
- how rules that run 15 times a second and a picture in every frame work together;
- how to make small effects, such as music notes that rise and sway;
- how to put a panel, big letters and rain over the engine's picture;
- how to play a tune that other parts of the game can follow, with sound effects beside it.

Compared with [05-doodle](05-doodle.md), this tutorial adds these topics: the [iso3d](../iso3d.md), [clock](../clock.md) and [tracker](../tracker.md) folders, a map as source, held keys together with a joystick, 4-bit tiles, and the ULA scroll. [03-snek](03-snek.md#calling-the-bank) explains calling a bank, and [04-bounce](04-bounce.md) explains sprites and palettes.

The first half makes the game from an empty folder. The second half explains how it works. To read only the second half, build the example as it is:

```
cd examples/06-haggis
make
```

## Controls

| Input | Action |
|---|---|
| `Q` `A` `O` `P`, the cursor keys, or a joystick | walks up, down, left and right on the screen |
| `SPACE`, `0` or fire, held | plays the pipes: haggis that hear them follow |

## Step 1: the start project

Run these commands in an empty folder. Put the path of your clone of the framework in the first line.

```sh
python3 path/to/gitinit2gameshit/tools/sp.py new haggis --iso3d
cd haggis
make
```

`build/debug/haggis.nex` shows a small room, and a figure that walks behind its blocks. [`sp.py new`](../tools.md#sppy-new) with `--iso3d` made the engine's bank, the RAM plan, a Tiled project with a map, and the main loop. The game keeps all of these and changes what is in them.

The next steps use two short names. Set them again when you open another terminal:

```sh
SP="python3 lib/gitinit2gameshit/tools/sp.py"
EX=lib/gitinit2gameshit/examples/06-haggis
```

Some files of the game are long, and typing them teaches little. So the steps copy them from the example in the framework, and the second half of this tutorial explains them.

## Step 2: the pictures

One Python script draws every picture of the game. It takes the place of the start project's pictures:

```sh
rm art/walker.png art/map/blocks.png art/map/blocks.tsx art/map/world.tmx
cp $EX/art/draw.py art/
python3 art/draw.py
```

The script writes the tiles of the map to `art/map/` and the characters to `art/`:

| File | Pictures | What |
|---|---|---|
| `art/map/ground.png` | 32x24 | grass, flowers, water, straw and paving. Each tile is 16 rows of ground and 8 rows of earth under it |
| `art/map/things.png` | 32x48 | thistle, heather, fence and two standing stones |
| `art/map/buildings.png` | 32x48 | the three parts of the tower, and a telephone box |
| `art/map/hills.png` | 128x64 | the sky and the mountains, in four parts |
| `art/piper.png` and the others | | the movers |
| `art/panel.png` | 8x8 | the letters, the tartan and the big pictures of the panel |

You can draw over these files in an image editor instead. Keep the sizes, and keep the palette of each file.

## Step 3: the map

The glen is a map for [Tiled](https://www.mapeditor.org), a free map editor. Copy it with its tilesets and its project:

```sh
cp $EX/art/map/*.tsx $EX/art/map/glen.tmx $EX/art/map/haggis.tiled-project art/map/
```

To look at it and change it, open `art/map/haggis.tiled-project` in Tiled. [Tiled's manual](https://doc.mapeditor.org) describes the editor. All these files are text, so a plain editor works too.

This is what the game needs from them. [`sp.py gfx iso3d`](../gfx.md#sppy-gfx-iso3d) describes what it reads in full.

**The map** is isometric, 8 by 8 cells, with a tile size of 32 by 16. That size comes from the engine's view.

**The tilesets** are `ground`, `things`, `buildings` and `hills`, in this order. The order gives each tile its number, and the numbers are those of the pictures in the program.

**The layers** have the properties `z` and `floor`, and `offsety` puts each one at its height in the editor:

| Layer | `z` | `floor` | `offsety` | What is there |
|---|---|---|---|---|
| `hills` | 0 | true | 0 | the lower half of the mountains, in two parts |
| `sky` | 64 | true | -64 | the upper half, in the same two cells |
| `ground` | -8 | true | 8 | a tile in every cell: grass, water, straw and paving |
| `things` | 0 | | 0 | stones, thistles, heather, fences, the lowest part of the tower, and the telephone box |
| `middle` | 16 | | -16 | the part of the tower with the windows |
| `top` | 32 | | -32 | the roof of the tower |

One of the fences is a tile that is flipped from left to right. The engine mirrors it.

**The places** are objects in the layer `places`: a point for `piper`, for `nessie`, for `midges` and for each `haggis`, and a rectangle for the `pen` and for the `loch`. Each has a class with the same name.

**The classes** are in `haggis.tiled-project`. Their members are the numbers that a player feels:

| Class | Members |
|---|---|
| `piper` | `speed`, `slow` while he plays, and `hear`: how far the pipes reach |
| `haggis` | `speed` |
| `nessie` | `wait` and `stay` in seconds, `reach`, and `fear`: how near the pipes must be |
| `midges` | `speed` |
| `pen` | `seconds` of the first round, and `less` in each one after it |
| `loch` | |

## Step 4: the pages and the rules of the build

The start project has one page of pictures. This game has more. First take out the start project's data, then copy the build rules for the new files:

```sh
$SP asset remove iso_blocks_pixels isoart
$SP asset remove iso_walker_pixels isoart
$SP asset remove iso_walker_colours isoart
$SP asset remove iso_map_blocks isomap
cp $EX/src/iso/iso.mk src/iso/
mkdir music
cp $EX/music/pipes.spm music/
```

`banks.mk` includes `src/iso/iso.mk`, which has a rule for each kind of file. This is the rule for the map:

From [`src/iso/iso.mk`](../../examples/06-haggis/src/iso/iso.mk):

```make
build/map/%.blk build/map/%.h: art/map/%.tmx $(TILESETS) art/map/haggis.tiled-project
	$(Q)mkdir -p build/map
	$(SAY) "  MAP   $<"
	$(Q)$(ISO_SP) gfx iso3d $< --project art/map/haggis.tiled-project --depth 1,1,0 --out build/map/$* >/dev/null
```

It writes the blocks for the engine and a C header with the places. Both go in `build/`, so there is no converted map in git.

Make a page for each group of pictures, a bank for the rules and a bank for the music:

```sh
$SP bank add things 27 --page
$SP bank add buildings 28 --page
$SP bank add piper 29 --page
$SP bank add beasts 30 --page
$SP bank add panel 31 --page
$SP bank add hills_a 40 --page
$SP bank add hills_b 41 --page
$SP bank add hills_c 42 --page
$SP bank add hills_d 43 --page
$SP bank add game 22
$SP bank add music 23
```

Now convert the files once, and put each one in its page. `--no-size` keeps the length out of the page, because some of these files fill it:

```sh
make build/map/glen.blk build/art/ground.spr build/art/things.spr build/art/buildings.spr build/art/hills_aa
make build/art/movers.nxp build/art/piper.spr build/art/haggis.spr build/art/nessie.spr build/art/notes.spr build/art/midges.spr
make build/art/panel.nxt build/music/pipes.bin
$SP asset add build/art/ground.spr isoart --symbol art_ground --no-size
$SP asset add build/art/movers.nxp isoart --symbol art_colours --no-size
$SP asset add build/map/glen.blk isomap --symbol glen_blocks --no-size
$SP asset add build/art/things.spr things --symbol art_things --no-size
$SP asset add build/art/buildings.spr buildings --symbol art_buildings --no-size
$SP asset add build/art/piper.spr piper --symbol art_piper --no-size
$SP asset add build/art/haggis.spr beasts --symbol art_haggis --no-size
$SP asset add build/art/nessie.spr beasts --symbol art_nessie --no-size
$SP asset add build/art/notes.spr beasts --symbol art_notes --no-size
$SP asset add build/art/midges.spr beasts --symbol art_midges --no-size
$SP asset add build/art/hills_aa hills_a --symbol art_hills_a --no-size
$SP asset add build/art/hills_ab hills_b --symbol art_hills_b --no-size
$SP asset add build/art/hills_ac hills_c --symbol art_hills_c --no-size
$SP asset add build/art/hills_ad hills_d --symbol art_hills_d --no-size
$SP asset add build/art/panel.nxt panel --symbol art_panel --no-size
$SP asset add build/art/panel.nxp game --symbol panel_colours --no-size
$SP asset add build/music/pipes.bin music --symbol sp_trk_data --no-size
```

The order of the assets in `isoart` and `beasts` is their order in the page. `iso_art.c` counts on it.

## Step 5: the code

Copy the source files. `iso_rules.c` of the start project goes, because the rules get a bank of their own:

```sh
rm src/iso/iso_rules.c
cp $EX/src/main.c $EX/src/shared.h src/
cp $EX/src/iso/*.c $EX/src/iso/*.h src/iso/
cp $EX/src/game/*.c $EX/src/game/*.h src/game/
cp $EX/src/music/effects.c src/music/
```

Each bank has a list of its files. Take `iso_rules.c` out of one, and put the new files in the others:

```sh
grep -v iso_rules.c src/iso/iso.lst > iso.new && mv iso.new src/iso/iso.lst
printf '%s\n' game.c piper.c haggis.c nessie.c notes.c midges.c panel.c >> src/game/game.lst
echo effects.c >> src/music/music.lst
```

Add the library functions. Each command also adds what the function calls:

```sh
$SP lib add sp_trk_frame main
$SP lib add sp_trk_tick music
$SP lib add sp_trk_init game
$SP lib add sp_keys_scan game
$SP lib add sp_keys_map game
$SP lib add sp_keys_cursor game
$SP lib add sp_controls_update game
$SP lib add sp_joy1_read game
$SP lib add sp_tmap_setup game
$SP lib add sp_tmap_text game
$SP lib add sp_tmap_blank game
$SP lib add sp_tmap_transparency_set game
$SP lib add sp_u16_digits game
$SP lib add sp_pal_9bit_load game
$SP lib add sp_pal_9bit_set game
$SP lib add sp_rgb333_to_9bit game
```

The warnings quote the rules in the docs about where a function may be. This plan keeps them: all tilemap functions are in one bank with their state, and `sp_trk_frame` is in main memory.

The last change is in `zpragma.inc`. It tells the linker where the banks run:

```sh
cat >> zpragma.inc <<'END'
// The banks run at 0xC000.
#pragma output CRT_ORG_BANK_19 = 0xC000
#pragma output CRT_ORG_BANK_22 = 0xC000
#pragma output CRT_ORG_BANK_23 = 0xC000
END
```

## Step 6: play, and move a stone

```sh
make
```

Put `build/debug/haggis.nex` on the SD card and open it in the NextZXOS browser.

Now move a standing stone, in Tiled or in a plain editor. It is in the layer `things`, at column 3, row 3. Put it at column 2, row 2. In `art/map/glen.tmx` the stone is the number 12. The rows before:

```
0,0,0,0,0,0,0,11,
10,0,0,12,0,0,0,0,
```

and after:

```
0,0,12,0,0,0,0,11,
10,0,0,0,0,0,0,0,
```

Run `make` again. The stone is at its new place, the piper walks where it was, and he cannot walk where it is. No C file changed. Move the pen in the same way: move its rectangle, its straw and its fences.

To make all the haggis faster, change `speed` of the class `haggis` in the project. To change one of them, give its object a `speed` of its own.

## The RAM

| RAM | What |
|---|---|
| 16K bank 19 | the engine and `src/iso` |
| 16K bank 22 | the rules and the panel |
| 16K bank 23 | the tracker's player, the tune and the effects |
| 16K banks 9 to 11 and 16 to 18 | the two Layer 2 pictures |
| 8K page 24 | the engine's tables |
| 8K pages 25, 27 to 30, 40 to 43 | the pixels of the pictures |
| 8K page 26 | the blocks of the map |
| 8K page 31 | the tiles of the panel, which the program copies to page 14 at the start |
| 8K page 14 | the tiles, where the tilemap reads them |
| 8K pages 10 and 11 | the ULA screen with the rain, and the tilemap |

Main memory has the interrupt, the movers and a few variables that more than one bank uses (`src/shared.h`).

## From the map to the screen

### Blocks and pictures

`glen.tmx` becomes a list of blocks. The engine calls `iso_blocks` in `iso_world.c`, which gives it all of them. Each block has the number of its tile, and `iso_pics` in `iso_art.c` says where the pixels of that number are.

From [`src/iso/iso_art.c`](../../examples/06-haggis/src/iso/iso_art.c):

```c
#define TILE(page, n, w, h) { page, (n) * ((w) * (h)), w, h, -16, 16 - (h) }
```

The last two numbers are `left` and `up`: from the projected place of the block to the top left corner of its picture. These numbers put the bottom left corner of each picture at the bottom left corner of its cell. So one line is right for tiles of every size in the map.

The mountains are blocks too. They have `SP_ISO_FLOOR`, from the property `floor` of their layers, so the engine draws them first and they never hide anybody.

The ground is at z -8 and its blocks are 8 high, so its top is at z 0, where everybody walks. The earth under each tile is covered by the tile in front of it, except at the front edges of the glen.

### What is in front

From [`src/iso/iso_world.c`](../../examples/06-haggis/src/iso/iso_world.c):

```c
    static const sp_iso_view_t view = { 2, -2, 1, 1, 2, 1, 1, 1, 0 };
```

The first six numbers are the projection. The last three are the depth: `x * 1 + y * 1 + z * 0`. The larger depth is nearer.

The start project has 1 for z, and this game has 0. Think of a music note 50 units above the piper, with a stone in front of him. With a 1, the height makes the note nearer than the stone, and the note is drawn over it. With a 0, only the place on the ground counts, so the note stays behind the stone and behind the tower. The blocks of the tower have the same x and y, so they have the same depth, and the engine draws them in the order of the layers, from the bottom to the top.

This works because everybody in this game stands on the ground. In a game where a figure stands on a block, read [What is in front](../iso3d.md#what-is-in-front).

The converter sorts the blocks with the same three numbers: `--depth 1,1,0` in `iso.mk`.

### Places with names

The header `glen.h` has a name for each object. The code uses only these names:

From [`src/game/piper.c`](../../examples/06-haggis/src/game/piper.c):

```c
    piper_x = AT(GLEN_PIPER_X);
    piper_y = AT(GLEN_PIPER_Y);
```

Objects with the same name make a list. `GLEN_HAGGIS_COUNT` is the number of them, and it sizes the array of movers, so a fifth haggis in the map is a fifth haggis in the game.

### The ground of the rules

The engine draws and knows no rules. What a character can walk on is the game's business, and `ground_read` in `game.c` works it out from the same blocks, once. Each cell of a small table gets a bit when a block that is not floor is there, and the rectangles of the loch and the pen set bits too. `is_free` looks at the four corners of a character in this table.

A place in the rules is in 1/16 of a unit. A cell has 16 units, so a cell is 256, and the high byte of `x` is the column. No division is needed.

## Passes and pictures

From [`src/iso/iso_bank.c`](../../examples/06-haggis/src/iso/iso_bank.c):

```c
    uint8_t n, frames = sp_iso_wait();

    late += frames - 1;
    for (n = sp_pass_step(&pass, frames); n; --n) {
        sp_far16(game_pass, SP_BANK16(GAME_BANK));
        sp_iso_pass();
    }
    sp_iso_picture(sp_pass_part(&pass));
```

- `game_pass` is one pass: one run of all the rules. `ISO_PASS` is 20, in units of 1/300 of a second, so there are 15 passes in a second at 50 Hz and at 60 Hz.
- `sp_iso_pass` takes the new places of the movers.
- `sp_iso_picture` makes the picture for one frame. Its argument says how far the time is between two passes, and the engine puts each mover at that part of its way. So a haggis that moves 2 units in a pass still moves smoothly.
- The rules are in another bank, so the call goes through `sp_far16`. It is in main memory, and puts the engine's bank back.
- `late` counts the frames that showed the last picture again. Look at it while you add to a game.

### What costs time

The engine cuts a mover's pixels where a nearer block hides them, in tiles of 16x16. That is most of its work, and two choices in this game keep it small:

- **The sizes of the pictures.** A haggis is 24x16, which is two tiles. One more row would make it four tiles, and there are four haggis. The midges are one tile.
- **The number of passes.** With fewer passes there are fewer searches for what is in front. The picture still moves in every frame.

## The characters

Each character is a file in `src/game/`, with a start function and a pass function. At the end of its pass, it puts its place and its picture in its mover with `show`. The index of each mover is fixed, in `iso.h`, because the engine compares each index with itself in the last pass.

### The piper, with keys and a joystick

From [`src/game/game.c`](../../examples/06-haggis/src/game/game.c):

```c
    sp_keys_scan(rows);
    now = sp_keys_map(rows, letters) | sp_keys_map(rows, sp_keys_cursor);
    if (stick)
        now |= sp_joy1_read();
    sp_controls_update(&pad, now);
```

`sp_keys_scan` reads the whole keyboard once. `sp_keys_map` turns eight keys into the eight bits of a joystick, so two sets of keys and a joystick join with an OR. `pad.held` has what is down now, for walking and playing. `pad.pressed` has what went down in this pass, for the menus.

The world is turned by 45 degrees on the screen. So a step to the right of the screen is more x and less y:

From [`src/game/piper.c`](../../examples/06-haggis/src/game/piper.c):

```c
    dx = (down + across) * speed;
    dy = (down - across) * speed;
```

When the way is blocked, the piper tries x alone and then y alone, and so he slides along a wall.

### A haggis turns one way

A haggis has one of eight ways, and the only change is `h->way + 1`, which is clockwise. Its rules are:

- It walks on. When something is in the way, it turns.
- While it is wild, it also turns now and then.
- When it hears the pipes, it turns until its way is right, or one step beside it. Then it walks to the piper. When the piper is a little to its left, it has to go nearly all the way round.
- After it meets a stone, it keeps its new way for some passes before it turns to the noise again. Without this, it would turn back into the stone for ever.

The pen has a bit of its own in the table of the ground. It stops a wild haggis and not one that follows, so no haggis walks into the pen by accident.

### Nessie

Nessie has four modes: under the water, bubbles, up, and a mouth full of haggis. In each pass she looks for the one who is nearest to the water, and swims to the place in the loch that is next to them. The bubbles come one second before she does, so the player can act. How long she waits and stays, how far she reaches and how near the pipes must be to scare her are members of her class in the map.

### Notes: a small effect

A note is a mover that lives for 28 passes. It is the same work as for any small effect, such as smoke or sparks:

1. **Keep a few places, and use them again.** `NOTES` movers are for notes. One that is not in use has the picture `SP_ISO_NONE`.
2. **Start one.** Find a place that is free, and give it a position and the age 1.
3. **Move it by its age.** The height is the start plus the age. A table gives the sway, which is added to x and taken from y. On the screen that is straight to the side.
4. **Take it away** when it is old enough.

From [`src/game/notes.c`](../../examples/06-haggis/src/game/notes.c):

```c
        side = sway[(notes[n].age + (n << 2)) & 15];       /* more x and less y: straight across */
        show(NOTE + n, notes[n].x + side, notes[n].y - side, notes[n].z + notes[n].age + (notes[n].age >> 2),
             PIC_NOTE + n);
```

Nothing here looks at the tower or the stones. The notes have a place in the world like everybody else, so the engine puts them behind what is in front of them.

A note leaves on the beat. The tracker counts the ticks of the tune in `sp_trk_ticks`, and a quarter note of `pipes.spm` is 30 of them. Every third note is over the head of a haggis that follows.

### One picture, more colours

The sprites take the low 4 bits of a pixel, and the `palette` of the mover is the other 4. The three notes are red in `art/notes.png`. The game gives each one the next of three sets of colours.

The piper without his tammy uses the same trick. His pictures do not change. In the set `SET_BARE`, the two blues of the tammy are two shades of ginger, and the tammy is hair.

## The panel and the rain

The engine has all the sprites and both Layer 2 pictures. The panel is on the tilemap, and the rain on the ULA screen. Both are one layer for the display, and this line puts it in front:

From [`src/iso/iso_bank.c`](../../examples/06-haggis/src/iso/iso_bank.c):

```c
    sp_spr_layers_set(RSLS_SPRITES_VISIBLE | RSLS_LAYER_PRIORITY_USL);
```

The tilemap is 320x256, and the glen is 256x192 in its middle. So there are four tiles of tartan on each side. The tartan is a piece of 4x4 tiles that repeats. Over the glen, the tiles are clear except where the title or a text is.

The tiles have 16 colours, and the attribute of a cell chooses the set. The same letters are white with `TEXT` and yellow with `GOLDEN`. A haggis in the pen is brown, and one that is not there yet has the set `FADED`.

[`sp_u16_digits`](../text.md#sp_u16_digits) writes a number with leading zeros into a string, and [`sp_tmap_text`](../tilemap.md#sp_tmap_text) puts it on the map.

`rain_draw` draws streaks on the ULA screen once, at the start. They go over the bottom edge to the top and over the left edge to the right, so the screen has no seam when it scrolls. The paper is the transparent colour. To start the rain, the program gives the ink a colour. To stop it, it makes the ink transparent too. The interrupt moves the rain with two registers:

From [`src/main.c`](../../examples/06-haggis/src/main.c):

```c
        ZXN_NEXTREGA(REG_ULA_OFFSET_X, rain_x);
        ZXN_NEXTREGA(REG_ULA_OFFSET_Y, rain_y);
```

## The pipes

`music/pipes.spm` is a song for two of the three AY chips ([The song](../tracker.md#the-song)). The melody is on two channels that are slightly out of tune with each other, and under it are three drones on one note. A chanter cannot be silent between two notes, so the song has a very short high note in front of most notes, as a piper plays them.

The tune never stops. `effects` runs in every tick, between the player and the chips, and sets the volumes of the tune to 0 while nobody plays:

From [`src/music/effects.c`](../../examples/06-haggis/src/music/effects.c):

```c
    if (!pipes) {                   /* the tune goes on, and nobody hears it */
        uint8_t *tune = sp_trk_chip[1].reg, *drones = sp_trk_chip[2].reg;

        tune[8] = tune[9] = tune[10] = 0;
        drones[8] = drones[9] = drones[10] = 0;
    }
```

So the piper goes on where the tune is, instead of at its first note each time. The first chip is free, and the effects are on it: each is a line of a table with a pitch, a slide and a length. The rules ask for one with `sound = SOUND_PEN`.

## Limits

- The engine has 128 blocks for a fixed scene, and the floor counts. This glen has 64 cells, so a much larger map needs a [scrolling scene](../iso3d.md#a-scrolling-scene).
- The pen has four places, and with more than four haggis some of them share one.
- The water is where the rectangle `loch` is, and the tiles only show it. When you move one, move the other.

## Try next

- Add a fifth haggis: copy an object `haggis` in the map, and run `make`.
- Make a maze of fences in the map.
- Put the thistles to use. `ground_read` leaves them out, so everybody walks through them. Make them slow the piper down.
- Give a note to Nessie. Call `leaves` in `notes.c` with her place while she is up.
- Write another tune in `music/pipes.spm`. Keep a quarter note at 12 rows and the tempo at 2.5, or change `BEAT` in `notes.c`.
- Make the sky darker in the rain with [`sp_pal_9bit_fade`](../palette.md#sp_pal_9bit_fade).
