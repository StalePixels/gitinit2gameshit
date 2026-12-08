# 04-bounce: Layer 2 and hardware sprites

The program is [examples/04-bounce](../../examples/04-bounce/). Six balls bounce around a Layer 2 background, and O and P move a paddle under them. Each ball that lands on the paddle bounces back up and adds one to the score at the top left.

You will learn:

- how to set up Layer 2 at 320x256 and draw on it with rectangle fills and lines;
- how to turn PNG files into sprite patterns as part of the build;
- the difference between 8-bit and 4-bit sprite patterns, and how they share pattern memory, the sprite palette and the transparent index;
- how to place sprites over the whole 320x256 area, and how to scale one;
- how to keep game state in main memory and change it from code in a bank.

Compared with [03-snek](03-snek.md), the new things are Layer 2, sprites, graphics files in the build, and game state in main memory instead of in the bank. How to call a bank with `sp_far16` is explained in [03-snek](03-snek.md#calling-the-bank). The frame loop and `in_inkey` are explained in [01-keys](01-keys.md).

## Build

From the root of the repository:

```
cd examples/04-bounce
make
```

`make` converts the PNG files in `art/`, compiles main memory and the `fx` bank, and builds `examples/04-bounce/build/debug/bounce.nex`. The bank and the converted art are both inside the NEX, so that one file is all you need to run the program. The files in `build/art/` are only used during the build, like everything else in `build/`.

## From PNG files to sprite patterns

A hardware sprite shows a pattern: 16x16 pixels in pattern memory, a 16K area inside the sprite hardware ([docs/sprite.md](../sprite.md)). The art for the patterns is in `art/` as PNG files. The `Makefile` has rules that convert them with [`sp.py gfx sprites`](../gfx.md#sppy-gfx-sprites):

From [`Makefile`](../../examples/04-bounce/Makefile):

```make
$(ART_DIR)/ball.spr $(ART_DIR)/paddle.spr: $(ART_DIR)/%.spr: art/%.png
	$(Q)mkdir -p $(ART_DIR)
	$(SAY) "  GFX   $@"
	$(Q)$(SP_PY) gfx sprites $< --std --palette none --out $@ >/dev/null

$(ART_DIR)/ball4.spr $(ART_DIR)/ball4.nxp: art/ball4.png
	$(Q)mkdir -p $(ART_DIR)
	$(SAY) "  GFX   $(ART_DIR)/ball4.spr"
	$(Q)$(SP_PY) gfx sprites $< --bits 4 --out $(ART_DIR)/ball4.spr >/dev/null
```

- `ball.png` and `paddle.png` become 8-bit patterns. Each pixel takes one byte, so each pattern is 256 bytes. `--std` gives each pixel the index of its colour in the standard palette, where index `i` is the colour `RRRGGGBB` = `i`. When a NEX starts from NextZXOS, the sprite palette holds that standard palette. See [docs/palette.md](../palette.md). Because of that, these patterns need no palette, and `--palette none` writes none.
- `ball4.png` becomes a 4-bit pattern. Each byte holds two pixels, so each pattern is 128 bytes. A 4-bit pixel is an index from 0 to 15 into a 16-entry part of the palette, so the command also writes that palette to `ball4.nxp`. The file has 16 entries, 32 bytes in all.

The files go into the program through `src/art.asm`, which is listed in `src/main.lst`:

From [`src/art.asm`](../../examples/04-bounce/src/art.asm):

```
SECTION rodata_user

PUBLIC _pattern_ball8
PUBLIC _pattern_paddle8
PUBLIC _pattern_ball4
PUBLIC _palette_ball4

_pattern_ball8:   BINARY "build/art/ball.spr"
_pattern_paddle8: BINARY "build/art/paddle.spr"
_pattern_ball4:   BINARY "build/art/ball4.spr"
_palette_ball4:   BINARY "build/art/ball4.nxp"
```

`BINARY` copies the bytes of a file into the program. Section `rodata_user` is constant data in main memory. The C names do not have the leading `_`, and `main.c` declares them:

From [`src/main.c`](../../examples/04-bounce/src/main.c):

```c
extern const uint8_t pattern_ball8[256];
extern const uint8_t pattern_paddle8[256];
extern const uint8_t pattern_ball4[128];
extern const uint8_t palette_ball4[32];
```

`$(ART_FILES)` is a prerequisite of `main.o` in the `Makefile`, so an edited PNG file is converted and compiled again by the next `make`. [`sp.py asset add`](../tools.md#sppy-asset-add) is another way to put a data file into a program. It writes a similar `.asm` file for you, in main memory or in a bank.

## Layer 2 at 320x256

Layer 2 is a bitmap screen that uses one byte for each pixel. The program uses its 320x256 mode, which covers the whole display area, border included:

From [`src/main.c`](../../examples/04-bounce/src/main.c):

```c
    sp_l2_mode_set(SP_L2_MODE_320, 0);
    sp_l2_320_clip_set(0, 319, 0, 255);
    draw_background();
    sp_l2_show();
```

- [`sp_l2_mode_set`](../layer2.md#sp_l2_mode_set) sets the resolution and the palette offset.
- [`sp_l2_320_clip_set`](../layer2.md#sp_l2_320_clip_set) is needed in this mode. It is the clip function for 320x256 mode, and it does not read the mode from NextReg 0x70. After reset, the Layer 2 clip window covers lines 0 to 191, which would hide lines 192 to 255.
- The background is drawn before [`sp_l2_show`](../layer2.md#sp_l2_show) turns Layer 2 on, so the player does not see it being drawn.

When a NEX starts, its Layer 2 palette is the standard palette. See [docs/palette.md](../palette.md). The program therefore writes colours as `RRRGGGBB` bytes, and it loads no Layer 2 palette.

The background is eight bands of colour and two lines:

From [`src/main.c`](../../examples/04-bounce/src/main.c):

```c
    for (i = 0; i < 8; ++i)
        fill(0, i * 32, SCREEN_W, 32, bands[i]);
    /* A cross of lines through the bands. */
    sp_draw_line(0, 24, 319, 255, 0xFF, sp_l2_320_pixel_put);
    sp_draw_line(319, 24, 0, 255, 0xFF, sp_l2_320_pixel_put);
```

A `#define` in `main.c` makes `fill` mean `sp_l2_320_rect_fill`. [`sp_draw_line`](../draw.md#sp_draw_line) does not write to the screen itself. It works out each pixel of the line, then calls the plot function it is given, here [`sp_l2_320_pixel_put`](../layer2.md#sp_l2_320_pixel_put). That is why the same draw functions work for every Layer 2 mode. The plot function must be in the same bank as the draw function, or in main memory. See [docs/draw.md](../draw.md). Here both are in main memory.

The score is drawn on Layer 2 too, as seven-segment digits made of small rectangles, drawn by `draw_digit`. The main loop redraws the score only when it has changed, not in every frame:

From [`src/main.c`](../../examples/04-bounce/src/main.c):

```c
        if (score != shown) {
            draw_score();
            shown = score;
        }
```

## Sprite patterns and the sprite palette

From [`src/main.c`](../../examples/04-bounce/src/main.c):

```c
    sp_spr_8bpp_pattern_upload(PAT8_BALL, 1, pattern_ball8);
    sp_spr_8bpp_pattern_upload(PAT8_PADDLE, 1, pattern_paddle8);
    sp_spr_4bpp_pattern_upload(PAT4_BALL, 1, pattern_ball4);
    sp_pal_9bit_load(RPC_SELECT_SPRITES_PALETTE_0, 0, palette_ball4, 16);
```

[`sp_spr_8bpp_pattern_upload`](../sprite.md#sp_spr_8bpp_pattern_upload) and [`sp_spr_4bpp_pattern_upload`](../sprite.md#sp_spr_4bpp_pattern_upload) copy patterns into pattern memory.

**Pattern numbers.** 8-bit and 4-bit patterns share pattern memory. 8-bit pattern n is the same 256 bytes as 4-bit patterns 2n and 2n + 1. See [docs/sprite.md](../sprite.md). The program uses 8-bit pattern 0, `PAT8_BALL`, and 8-bit pattern 1, `PAT8_PADDLE`. Together those cover 4-bit patterns 0 to 3, so its 4-bit ball is 4-bit pattern 4, `PAT4_BALL`.

**The palette.** All sprites take their colours from the same sprite palette. A 4-bit sprite with palette offset 0 uses entries 0 to 15. [`sp_pal_9bit_load`](../palette.md#sp_pal_9bit_load) loads the 16 entries of `ball4.nxp` there. The `.nxp` file uses two bytes for each entry, in the 9-bit colour form, so the count is 16, not 32. See [docs/palette.md](../palette.md).

An 8-bit pixel with offset 0 uses the entry that matches its own value, so the 16 entries just loaded also change the colour of 8-bit pixels 0x00 to 0x0F. See [docs/sprite.md](../sprite.md#sprite-palette-entries-and-the-transparent-index). The 8-bit art of this program uses no pixel value from 0x00 to 0x0F, so it keeps its standard colours. Check this when you change the art.

**Transparency.** One transparent index serves all sprites:

From [`src/main.c`](../../examples/04-bounce/src/main.c):

```c
    sp_spr_hide_all(0, 0);
    sp_spr_transparency_set(0xE3);
    sp_spr_layers_set(RSLS_SPRITES_VISIBLE | RSLS_SPRITES_OVER_BORDER | RSLS_LAYER_PRIORITY_SLU);
```

[`sp_spr_transparency_set`](../sprite.md#sp_spr_transparency_set) sets the sprite transparency index, NextReg 0x4B, to 0xE3, and that one index applies to all sprites. An 8-bit pixel is transparent when its value is 0xE3. `sp.py gfx sprites` gives transparent 8-bit pixels that value by default. See [docs/gfx.md](../gfx.md#transparent-pixels). A 4-bit pixel is transparent when its value equals the bottom four bits of the index, which is 3. `ball4.png` is a palette image, and its transparent pixels are painted with index 3.

[`sp_spr_hide_all(0, 0)`](../sprite.md#sp_spr_hide_all) clears all 128 sprite slots, so no slot shows a sprite that this program did not set.

## Sprites over the whole screen

Sprite coordinates count pixels over the whole display, border included, and the origin is the top left pixel, at 0, 0. A 320x256 Layer 2 covers the same area, so a Layer 2 pixel at x, y sits at the sprite position x, y, with no offset. See [docs/sprite.md](../sprite.md#sprite-coordinates-and-the-visible-area).

By default, sprites show only inside the 256x192 screen area. `RSLS_SPRITES_OVER_BORDER` in [`sp_spr_layers_set`](../sprite.md#sp_spr_layers_set) lets them show over the whole display area. `RSLS_LAYER_PRIORITY_SLU` sets the order of the layers. The name lists them from the top: sprites, Layer 2, then the ULA screen. The `RSLS_*` names come from z88dk's `<arch/zxn.h>`.

Each frame, `show_sprites` writes the sprite of every ball and of the paddle:

From [`src/main.c`](../../examples/04-bounce/src/main.c):

```c
        if (i & 1)
            sp_spr_attr5_set(i, b->x, b->y, PAT4_BALL,
                             SP_SPR_VISIBLE, SP_SPR_4BPP);
        else
            sp_spr_attr4_set(i, b->x, b->y, PAT8_BALL,
                             SP_SPR_VISIBLE);
```

- [`sp_spr_attr4_set`](../sprite.md#sp_spr_attr4_set) writes the short 4-byte form. It uses an 8-bit pattern and no scaling. Y goes from 0 to 255.
- [`sp_spr_attr5_set`](../sprite.md#sp_spr_attr5_set) writes the 5-byte form. The fifth byte holds the options. Here the options are `SP_SPR_4BPP`, which selects a 4-bit pattern.

The paddle is one 16x16 pattern, made four times as wide by the hardware:

From [`src/main.c`](../../examples/04-bounce/src/main.c):

```c
    sp_spr_attr5_set(PADDLE_SLOT, paddle_x, PADDLE_Y,
                     PAT8_PADDLE, SP_SPR_VISIBLE, SP_SPR_XSCALE_4X);
```

16 pixels times 4 is 64, which is the value of `PADDLE_W` in `src/game.h`. The hardware does the scaling, so the paddle needs only one 256-byte pattern.

## Game state in main memory, code in a bank

The ball movement is `fx_step` in `src/fx/fx.c`, in bank 40. Unlike 03-snek, the state it works on lives in main memory, not in the bank. A header declares it, and both sides include that header:

From [`src/game.h`](../../examples/04-bounce/src/game.h):

```c
extern ball_t balls[NBALLS];
extern int16_t paddle_x;
extern uint16_t score;
```

`main.c` defines these variables, so they live in main memory. Code in a bank can read and write main memory. See [docs/mem.md](../mem.md). That lets `fx_step` change `balls` and `score` directly. Then `main.c` reads them after the call, to draw the sprites and the score. Main memory cannot read the bank's own static data while the bank is not mapped, so state that both sides use belongs in main memory.

The main loop:

From [`src/main.c`](../../examples/04-bounce/src/main.c):

```c
        key = in_inkey();
        if (key == 'o' && paddle_x > 0)
            paddle_x -= 4;
        else if (key == 'p' && paddle_x < SCREEN_W - PADDLE_W)
            paddle_x += 4;

        sp_far16(fx_step, SP_BANK16(FX_BANK));

        sp_frame_wait(1);
        show_sprites();
```

The program calculates the new positions first. It then waits for the frame line and writes all the sprites one after another, so the positions of one frame reach the hardware together.

In `fx_step`, a ball bounces off the paddle only when it is falling and its bottom edge is within the top 8 lines of the paddle:

From [`src/fx/fx.c`](../../examples/04-bounce/src/fx/fx.c):

```c
        if (b->dy > 0
            && b->y + BALL_SIZE >= PADDLE_Y
            && b->y + BALL_SIZE <= PADDLE_Y + 8
            && b->x + BALL_SIZE > paddle_x
            && b->x < paddle_x + PADDLE_W) {
```

A ball moves at most 3 lines in a frame, since its `dy` is 1 to 3, so it cannot pass through that 8-line band between two frames.

## Limits

- `in_inkey` returns 0 while more than one key is down, so the paddle stops while O and P are both held. See [docs/input.md](../input.md).
- Pattern memory holds 64 8-bit patterns or 128 4-bit patterns, and it can hold a mix of the two in the same 16K. See [docs/sprite.md](../sprite.md).
- One transparent index serves both 8-bit and 4-bit sprites. Index 0xE3 makes 8-bit value 0xE3 transparent, and it also makes 4-bit value 3 transparent.
- The score stops at 9999 because `draw_score` draws four digits and `fx_step` stops adding at 9999.

## Try next

- Change the paddle speed. The speed is the `4` in the two `paddle_x` lines. Keep it a whole divisor of 128 and of 256, for example 2 or 8, so the paddle still stops exactly at the edges.
- To mirror the 8-bit balls, add `SP_SPR_XMIRROR` to their flags.
- Give the 4-bit balls their own part of the palette. Load the palette at entry 32 instead of 0. Add `SP_SPR_PALETTE(2)` to the flags of the 4-bit balls. Entries 0 to 15 then keep their standard colours. Choose the offset with care, because the paddle art uses pixel value 0x1F, and offset 1, which covers entries 16 to 31, would change the paddle's colour.
- Edit `art/ball.png` in an image editor and run `make`, and the rule converts it again. Keep the transparent pixels fully transparent, or paint them magenta, which is 255, 0, 255. Both become index 0xE3. See [docs/gfx.md](../gfx.md#the-standard-palette).
- To make the paddle twice as high, add `SP_SPR_YSCALE_2X` to its options with `|`. The paddle is then 32 lines high, so change `PADDLE_Y` in `src/game.h` to 224 or less to keep it on the screen.

## Next

[05-doodle](05-doodle.md) is a dot command: it reads the mouse, draws on Layer 2, and puts the screen back before it returns to NextZXOS.
