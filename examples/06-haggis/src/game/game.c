/* The states of the game, and what all the rules use. */
#include <arch/zxn.h>

#include "input/input.h"
#include "mem/mem.h"
#include "tracker/tracker.h"
#include "../iso/iso.h"
#include "../iso/iso_pages.h"
#include "../shared.h"
#include "game.h"

#define SHORTEST 30                 /* seconds: no round has less */

uint8_t state, round_now, seconds, penned, eaten;
uint16_t score, best;

static uint8_t part;                /* passes of this second */
static uint8_t pause;               /* passes before fire works again */
static uint8_t ground[GLEN_ROWS * GLEN_COLUMNS];    /* HARD and PEN bits */

/* --- what the rules use ------------------------------------------------------*/

/* WORKAROUND(z88dk bank-static-local-init): plain is a static in chance(). In a bank it would start at 0. */
static uint16_t dice = 1745;

uint8_t chance(void)
{
    dice ^= dice << 7;
    dice ^= dice >> 9;
    dice ^= dice << 8;
    return (uint8_t)dice;
}

/* The longer side and half of the shorter one: close enough to the real distance. */
uint8_t is_near(int16_t x, int16_t y, int16_t to_x, int16_t to_y, uint8_t units)
{
    int16_t across = x - to_x, down = y - to_y;

    if (across < 0)
        across = -across;
    if (down < 0)
        down = -down;
    return (across > down ? across + (down >> 1) : down + (across >> 1)) < AT(units);
}

static uint8_t blocked(int16_t x, int16_t y, uint8_t not)
{
    uint8_t column = (uint16_t)x >> 8, row = (uint16_t)y >> 8;

    if (column >= GLEN_COLUMNS || row >= GLEN_ROWS)     /* a place below 0 is a large column */
        return 1;
    return ground[row * GLEN_COLUMNS + column] & not;
}

/* Looks at the four corners of a square, size from its middle. */
uint8_t is_free(int16_t x, int16_t y, uint8_t size, uint8_t not)
{
    return !blocked(x - size, y - size, not) && !blocked(x + size, y - size, not)
        && !blocked(x - size, y + size, not) && !blocked(x + size, y + size, not);
}

/* The engine's place of a mover is the far corner of its cell, 8 units from its feet. */
void show(uint8_t mover, int16_t x, int16_t y, int16_t z, uint8_t pic)
{
    sp_iso_mover_t *m = iso_movers + mover;

    m->x = (x >> 4) - 8;
    m->y = (y >> 4) - 8;
    m->z = z;
    m->pic = pic;
}

void look(uint8_t mover, int8_t across)
{
    if (across)
        iso_movers[mover].flags = across < 0 ? SP_ISO_MIRROR : 0;
}

void hide(uint8_t mover)
{
    iso_movers[mover].pic = SP_ISO_NONE;
}

static void area(int16_t x, int16_t y, int16_t width, int16_t height, uint8_t bits)
{
    uint8_t column, row;

    for (row = y / GLEN_CELL; row < (y + height) / GLEN_CELL; ++row)
        for (column = x / GLEN_CELL; column < (x + width) / GLEN_CELL; ++column)
            ground[row * GLEN_COLUMNS + column] |= bits;
}

/* What is where comes from the map: its blocks, and its areas. */
static void ground_read(void)
{
    uint8_t n, old3 = ZXN_READ_MMU3();
    const sp_iso_block_t *b;

    ZXN_WRITE_MMU3(ISO_MAP_PAGE);
    b = (const sp_iso_block_t *)SP_PTR(0x6000);
    for (n = GLEN_BLOCKS; n; --n, ++b)
        if (!(b->flags & SP_ISO_FLOOR) && b->pic != PIC_THISTLE)    /* you can walk through a thistle */
            ground[(b->y / GLEN_CELL) * GLEN_COLUMNS + b->x / GLEN_CELL] = HARD;
    ZXN_WRITE_MMU3(old3);
    area(GLEN_LOCH_X, GLEN_LOCH_Y, GLEN_LOCH_XSIZE, GLEN_LOCH_YSIZE, HARD);
    area(GLEN_PEN_X, GLEN_PEN_Y, GLEN_PEN_XSIZE, GLEN_PEN_YSIZE, PEN);
}

/* --- the controls ------------------------------------------------------------*/

static const uint8_t letters[8] = {
    SP_KEY_P, SP_KEY_O, SP_KEY_A, SP_KEY_Q, SP_KEY_SPACE, SP_KEY_NONE, SP_KEY_NONE, SP_KEY_NONE
};
static sp_controls_t pad;
static uint8_t stick;               /* 1 when port 0x1F has a joystick */

static void controls_start(void)
{
    uint8_t mode = ZXN_READ_REG(REG_PERIPHERAL_1);
    uint8_t left = SP_JOY_MODE_1(mode), right = SP_JOY_MODE_2(mode);

    stick = left == SP_JOY_KEMPSTON1 || left == SP_JOY_MD1 || right == SP_JOY_KEMPSTON1 || right == SP_JOY_MD1;
}

static void controls_read(void)
{
    static uint8_t rows[8];
    uint8_t now;

    sp_keys_scan(rows);
    now = sp_keys_map(rows, letters) | sp_keys_map(rows, sp_keys_cursor);
    if (stick)
        now |= sp_joy1_read();
    sp_controls_update(&pad, now);
}

/* --- the states --------------------------------------------------------------*/

static void enter(uint8_t next)
{
    state = next;
    pause = ISO_SECOND / 2;
    rain = next == TITLE || next == LOST;
    panel_state();
}

static void everybody(void)
{
    penned = 0;
    piper_start();
    haggis_start();
    nessie_start();
    notes_start();
    midges_start();
}

static void round_start(void)
{
    uint8_t less = (round_now - 1) * GLEN_PEN_LESS;

    seconds = less < GLEN_PEN_SECONDS - SHORTEST ? GLEN_PEN_SECONDS - less : SHORTEST;
    part = 0;
    everybody();
    enter(PLAY);
}

void *game_start(void)
{
    controls_start();
    ground_read();
    panel_start();
    sp_trk_init(SP_BANK16(MUSIC_BANK), effects);
    sp_trk_tune = 1;                /* it always plays. The effects make it silent while the pipes rest */
    round_now = 1;
    everybody();
    enter(TITLE);
    return 0;
}

static void play(void)
{
    if (++part == ISO_SECOND) {
        part = 0;
        --seconds;
        if (seconds && seconds <= 10)
            sound = SOUND_TICK;
        panel_numbers();
    }
    if (penned == GLEN_HAGGIS_COUNT)
        enter(WON);
    else if (!seconds) {
        sound = SOUND_LOST;
        enter(LOST);
    }
}

void *game_pass(void)
{
    uint8_t held;

    controls_read();
    if (pause)
        --pause;
    else if (state != PLAY && pad.pressed & SP_JOY_FIRE1) {
        if (state == LOST)
            enter(TITLE);
        else {
            if (state == WON)
                ++round_now;
            else {
                round_now = 1;
                score = 0;
                eaten = 0;
            }
            round_start();
        }
    }
    /* out of a round, he stands and plays, but not when it is lost */
    held = state == PLAY ? pad.held : state == LOST ? 0 : SP_JOY_FIRE1;
    piper_pass(held);
    haggis_pass();
    nessie_pass();
    midges_pass();
    notes_pass();
    panel_pass();
    if (state == PLAY)
        play();
    return 0;
}
