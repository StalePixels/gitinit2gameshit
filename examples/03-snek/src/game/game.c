/* Snek: a snake on the 80x32 text-mode tilemap. */
#include <stdint.h>
#include <stdlib.h>
#include <input.h>
#include <arch/zxn.h>

#include "tilemap/tilemap.h"
#include "input/input.h"
#include "mem/mem.h"
#include "palette/palette.h"
#include "rand/rand.h"
#include "game.h"

#define COLS 80
#define ROWS 32

/* The playfield is rows 2 to 30 and columns 1 to 78, inside a wall. */
#define FIELD_W 78
#define FIELD_H 29

/* In text mode a cell's attribute is a palette pair number shifted left by
 * one. A pixel's palette index is the attribute with the pixel (0 paper,
 * 1 ink) in bit 0, so pair n uses entries 2n (paper) and 2n + 1 (ink).
 * A pixel in the global transparent colour (NextReg 0x14, 0xE3 after reset)
 * is not drawn, so no entry below may be 0xE3. Pair 7 is not used. */
#define PAIR(n) ((n) << 1)
#define A_NONE  PAIR(0)
#define A_WALL  PAIR(1)
#define A_HEAD  PAIR(2)
#define A_BODY  PAIR(3)
#define A_SCORE PAIR(4)
#define A_TEXT  PAIR(5)
#define A_TITLE PAIR(6)

/* Paper and ink of each pair, as RRRGGGBB colours. */
static const uint8_t pairs[] = {
    0x00, 0xB6,  0x49, 0x92,  0x00, 0x1C,  0x00, 0x14,
    0x00, 0xFC,  0x00, 0xB6,  0x00, 0x1F,  0x00, 0x00,
    0x00, 0xE0,  0x00, 0xAF,  0x00, 0xF0,  0x00, 0xFF,
    0x00, 0x5F,  0x00, 0x9D
};

static const uint8_t food_colours[6] = {
    PAIR(8), PAIR(9), PAIR(10), PAIR(11), PAIR(12), PAIR(13)
};

/* WORKAROUND(z88dk #3217): the plain forms are the arrays sx[256], sy[256]
 * and fc[6]. A bank address has the page in bits 16-23, so z80asm warns
 * "integer range" where zsdcc takes an address high byte as (_sx)/256, as
 * it does for a uint8_t index into such an array. Through a pointer
 * variable, the code loads the whole 16-bit address. */
static uint8_t body_x[256], body_y[256];
static uint8_t *sx = body_x, *sy = body_y;   /* the snake, as a ring buffer */
static uint8_t head, tail;
static uint8_t dx, dy;             /* direction: 0, 1 or 255 (-1) */
static uint8_t mx, my;             /* direction of the last move */
static uint8_t delay, ticks;
static uint16_t score;
static uint8_t xs[FIELD_W], ys[FIELD_H];
static uint8_t food_order[6];
static uint8_t *fc = food_order;   /* WORKAROUND(z88dk #3217), as sx */
static uint8_t xi, yi, ci;

static uint8_t tile_at(uint8_t row, uint8_t col)
{
    return sp_tmap_state.map[((uint16_t)row * COLS + col) * 2];
}

static void put(uint8_t row, uint8_t col, uint8_t tile, uint8_t attr)
{
    sp_tmap_blank(row, col, 1, tile, attr);
}

static void clear_screen(void)
{
    uint8_t r;
    for (r = 0; r < ROWS; ++r)
        sp_tmap_blank(r, 0, COLS, ' ', A_NONE);
}

static void tilemap_on(void)
{
    /* Map at 0x6000, tile definitions at 0x7400, both in bank 5. */
    sp_tmap_setup(SP_PTR(0x6000), 0x20, 0x34, A_NONE,
                  RTC_ENABLE_TILEMAP | RTC_80x32_MODE |
                  RTC_ACTIVATE_TEXT_MODE | RTC_FORCE_TILEMAP_OVER_ULA);
    sp_font_rom_copy(SP_PTR(0x7400));
    sp_pal_8bit_load(RPC_SELECT_TILEMAP_PALETTE_0, 0, pairs, sizeof(pairs));
}

static void draw_walls(void)
{
    uint8_t r;
    sp_tmap_blank(1, 0, COLS, '#', A_WALL);
    sp_tmap_blank(ROWS - 1, 0, COLS, '#', A_WALL);
    for (r = 2; r < ROWS - 1; ++r) {
        put(r, 0, '#', A_WALL);
        put(r, COLS - 1, '#', A_WALL);
    }
}

static void show_score(void)
{
    sp_tmap_uint_right(0, COLS - 2, score, 5, A_SCORE);
}

static void shuffle_all(void)
{
    uint8_t i;
    for (i = 0; i < FIELD_W; ++i) xs[i] = i + 1;
    for (i = 0; i < FIELD_H; ++i) ys[i] = i + 2;
    sp_shuffle_u8(xs, FIELD_W);
    sp_shuffle_u8(ys, FIELD_H);
}

static void place_food(void)
{
    uint8_t x, y;
    for (;;) {
        if (xi >= FIELD_W) { sp_shuffle_u8(xs, FIELD_W); xi = 0; }
        if (yi >= FIELD_H) { sp_shuffle_u8(ys, FIELD_H); yi = 0; }
        x = xs[xi++];
        y = ys[yi++];
        if (tile_at(y, x) == ' ')
            break;
    }
    if (ci >= 6) { sp_shuffle_u8(fc, 6); ci = 0; }
    put(y, x, '*', fc[ci++]);
}

void *snek_new(void)
{
    uint16_t seed = 1;
    uint8_t i;

    tilemap_on();
    clear_screen();
    sp_tmap_text(10, 36, "S N E K", A_TITLE);
    sp_tmap_text(14, 24, "Q up   A down   O left   P right", A_TEXT);
    sp_tmap_text(18, 29, "Press any key to start", A_SCORE);
    /* The SPACE that ended the last game can still be down. */
    in_wait_nokey();
    while (in_inkey() == 0)
        ++seed;
    srand(seed);

    clear_screen();
    draw_walls();
    sp_tmap_text(0, 1, "SNEK", A_SCORE);
    sp_tmap_text(0, 62, "SCORE", A_TEXT);

    for (i = 0; i < 6; ++i) fc[i] = food_colours[i];
    shuffle_all();
    xi = yi = 0;
    ci = 6;

    head = 2;
    tail = 0;
    for (i = 0; i < 3; ++i) {
        sx[i] = 36 + i;
        sy[i] = 16;
        put(16, 36 + i, i == 2 ? '@' : 'o', i == 2 ? A_HEAD : A_BODY);
    }
    dx = mx = 1;
    dy = my = 0;
    delay = 8;
    ticks = 0;
    score = 0;
    show_score();
    place_food();
    return 0;
}

void *snek_step(void)
{
    uint8_t k = in_inkey();
    uint8_t nx, ny, t;

    if ((k == 'q' || k == 'Q') && my != 1)   { dx = 0; dy = 255; }
    if ((k == 'a' || k == 'A') && my != 255) { dx = 0; dy = 1; }
    if ((k == 'o' || k == 'O') && mx != 1)   { dx = 255; dy = 0; }
    if ((k == 'p' || k == 'P') && mx != 255) { dx = 1; dy = 0; }

    if (++ticks < delay)
        return 0;
    ticks = 0;
    mx = dx;
    my = dy;

    nx = sx[head] + dx;
    ny = sy[head] + dy;
    t = tile_at(ny, nx);
    if (t == '*') {
        ++score;
        show_score();
        if (delay > 2 && (score & 3) == 0)
            --delay;
    } else {
        put(sy[tail], sx[tail], ' ', A_NONE);
        ++tail;
        t = tile_at(ny, nx);
    }
    if (t != ' ' && t != '*') {
        put(sy[head], sx[head], 'X', A_SCORE);
        return (void *)1;
    }

    put(sy[head], sx[head], 'o', A_BODY);
    ++head;
    sx[head] = nx;
    sy[head] = ny;
    put(ny, nx, '@', A_HEAD);
    if (t == '*')
        place_food();
    return 0;
}

void *snek_over(void)
{
    sp_tmap_text(15, 28, "  GAME OVER - SPACE TO PLAY AGAIN  ", A_SCORE);
    sp_key_wait_one_of(" ");
    return 0;
}
