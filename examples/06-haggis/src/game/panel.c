/* The cloth round the glen and the texts, on the tilemap. The rain, on the ULA screen. */
#include <string.h>
#include <arch/zxn.h>

#include "mem/mem.h"
#include "palette/palette.h"
#include "text/text.h"
#include "tilemap/tilemap.h"
#include "../iso/iso.h"
#include "../shared.h"
#include "game.h"

extern const uint8_t panel_colours[];

#define MAP         0x6000          /* in page 11, the second half of bank 5 */
#define TILES_PAGE  14              /* the first half of bank 7: block RAM, which the tilemap reads */

/* The sets of 16 colours of the tiles, as attributes, in the order of art/draw.py. */
enum { TEXT = 0x00, GOLDEN = 0x10, TARTAN = 0x20, LOGO = 0x30, DRAM = 0x40, ICON = 0x50, FADED = 0x60 };

#define T_HAGGIS    16              /* two tiles */
#define T_TAMMY     18              /* two tiles */
#define T_CLEAR     ' '
#define T_LOGO      96              /* 24 x 4 tiles */
#define T_DRAM      192             /* 6 x 7 tiles */

/* The glen is 32 x 24 of the 40 x 32 tiles. */
#define GLEN_LEFT   4
#define GLEN_TOP    4
#define WIDE        32
#define HIGH        24
#define TOP_LINE    1
#define ICON_LINE   2
#define SAY_LINE    29
#define KEY_LINE    30

#define RAIN_INK    7               /* entry of the ULA palette for ink 7 */
#define RAIN_PAPER  16              /* and for paper 0, which the border has too */
#define CLEAR       0xE3            /* the global transparent colour */
#define NIGHT       0x21            /* what is behind the texts round the glen */

static uint8_t said;                /* passes until the line is empty */

static void clear(uint8_t row, uint8_t col, uint8_t count)
{
    sp_tmap_blank(row, col, count, T_CLEAR, TEXT);
}

static void centre(uint8_t row, const char *text, uint8_t colours)
{
    sp_tmap_text(row, GLEN_LEFT + ((WIDE - strlen(text)) >> 1), text, colours);
}

/* Tiles that are side by side in the set, as a picture. */
static void picture(uint8_t row, uint8_t col, uint8_t tile, uint8_t width, uint8_t height, uint8_t colours)
{
    uint8_t x;

    for (; height; --height, ++row)
        for (x = 0; x != width; ++x)
            sp_tmap_blank(row, col + x, 1, tile++, colours);
}

static void number(uint8_t col, const char *name, uint16_t value)
{
    char digits[4];

    digits[3] = 0;
    sp_u16_digits(digits, value, 3, '0');
    sp_tmap_text(TOP_LINE, col, name, TEXT);
    sp_tmap_text(TOP_LINE, col + strlen(name) + 1, digits, GOLDEN);
}

void panel_numbers(void)
{
    uint8_t n;

    number(GLEN_LEFT, "HAGGIS", score);
    number(GLEN_LEFT + 12, "TIME", seconds);
    number(GLEN_LEFT + 22, "BEST", best);
    if (state == TITLE)
        return;
    for (n = 0; n != GLEN_HAGGIS_COUNT; ++n)
        picture(ICON_LINE, GLEN_LEFT + n * 2, T_HAGGIS, 2, 1, n < penned ? ICON : FADED);
    picture(ICON_LINE, GLEN_LEFT + WIDE - 2, T_TAMMY, 2, 1, tammy ? ICON : FADED);
}

void panel_say(const char *text)
{
    if (state != PLAY)              /* the line has the text of the state */
        return;
    clear(SAY_LINE, GLEN_LEFT, WIDE);
    centre(SAY_LINE, text, GOLDEN);
    said = 3 * ISO_SECOND;
}

void panel_pass(void)
{
    if (said && !--said)
        clear(SAY_LINE, GLEN_LEFT, WIDE);
}

/* WORKAROUND(z88dk bank-static-local-init): plain is a static in panel_state(). In a bank it would be empty. */
static char round_text[] = "ROUND 00";

void panel_state(void)
{
    uint8_t row;

    for (row = 0; row != HIGH; ++row)
        clear(GLEN_TOP + row, GLEN_LEFT, WIDE);
    clear(ICON_LINE, GLEN_LEFT, WIDE);
    clear(SAY_LINE, GLEN_LEFT, WIDE);
    clear(KEY_LINE, GLEN_LEFT, WIDE);
    said = 0;
    /* the rain is always on the screen: only its colour comes and goes */
    sp_pal_9bit_set(RPC_SELECT_ULA_PALETTE_0, RAIN_INK, rain ? sp_rgb333_to_9bit(5, 6, 7) : CLEAR);
    panel_numbers();
    switch (state) {
    case TITLE:
        picture(GLEN_TOP + 1, GLEN_LEFT + 4, T_LOGO, 24, 4, LOGO);
        centre(ICON_LINE, "FORECAST: RAIN, THEN RAIN", TEXT);
        centre(GLEN_TOP + 21, "PRESS FIRE", GOLDEN);
        centre(SAY_LINE, "HOLD FIRE: PLAY, AND THEY FOLLOW", TEXT);
        centre(KEY_LINE, "Q A O P SPACE, OR JOYSTICK", TEXT);
        break;
    case PLAY:
        sp_u16_digits(round_text + 6, round_now, 2, ' ');
        centre(KEY_LINE, round_text, TEXT);
        panel_say("LEAD THE HAGGIS TO THE PEN");
        break;
    case WON:
        picture(GLEN_TOP + 6, GLEN_LEFT + 13, T_DRAM, 6, 7, DRAM);
        centre(GLEN_TOP + 21, "SLAINTE!", GOLDEN);
        centre(SAY_LINE, "THE PEN IS FULL. SO IS THE GLASS", GOLDEN);
        centre(KEY_LINE, "FIRE: THE NEXT LOT ARE FASTER", TEXT);
        break;
    default:
        centre(GLEN_TOP + 21, "PRESS FIRE", GOLDEN);
        centre(SAY_LINE, "OCH. HERE COMES THE RAIN.", GOLDEN);
        centre(KEY_LINE, "THE HAGGIS WENT HOME.", TEXT);
    }
}

/* Streaks that fit together when the screen scrolls round. */
static void rain_draw(void)
{
    uint8_t n, k, x, y;

    memset(SP_PTR(0x4000), 0, 6144);
    memset(SP_PTR(0x5800), 0x07, 768);          /* ink 7, paper 0 */
    for (n = 110; n; --n) {
        x = chance();
        do
            y = chance();
        while (y >= 192);
        for (k = 9; k; --k) {
            SP_PTR(0x4000)[(uint16_t)(y & 0xC0) << 5 | (uint16_t)(y & 7) << 8 | (y & 0x38) << 2 | x >> 3] |= 0x80 >> (x & 7);
            if (k % 3 == 0)
                --x;
            if (++y == 192)
                y = 0;
        }
    }
}

void panel_start(void)
{
    uint8_t row, col, old0 = ZXN_READ_MMU0(), old1 = ZXN_READ_MMU1();

    ZXN_WRITE_MMU0(PANEL_PAGE);
    ZXN_WRITE_MMU1(TILES_PAGE);
    memcpy(SP_PTR(0x2000), SP_PTR(0), 0x2000);
    ZXN_WRITE_MMU0(old0);
    ZXN_WRITE_MMU1(old1);
    sp_pal_9bit_load(RPC_SELECT_TILEMAP_PALETTE_0, 0, panel_colours, 0);
    sp_pal_9bit_set(RPC_SELECT_ULA_PALETTE_0, RAIN_PAPER, CLEAR);
    sp_pal_9bit_set(RPC_SELECT_ULA_PALETTE_0, RAIN_INK, CLEAR);
    IO_FE = 0;                                  /* the border: paper 0 */
    ZXN_NEXTREG(REG_FALLBACK_COLOR, NIGHT);
    rain_draw();

    sp_tmap_transparency_set(0);
    sp_tmap_setup(SP_PTR(MAP), 0x20, 0x80, 0, RTC_ENABLE_TILEMAP);
    for (row = 0; row != SP_TMAP_ROWS; ++row)
        for (col = 0; col != 40; ++col)         /* a piece of cloth of 4 x 4 tiles, again and again */
            sp_tmap_blank(row, col, 1, (row & 3) << 2 | (col & 3), TARTAN);
    for (row = TOP_LINE; row <= ICON_LINE; ++row)
        clear(row, GLEN_LEFT, WIDE);
}
