/* Keys: hold Q, A, O or P to move a character, press SPACE to change its
 * colour. The loop waits for the raster, so the speed is set in frames. */
#include <stdint.h>
#include <input.h>
#include <arch/zxn.h>

#include "mem/mem.h"
#include "tilemap/tilemap.h"
#include "palette/palette.h"
#include "input/input.h"
#include "irq/irq.h"

/* The character moves one cell every MOVE_FRAMES frames while a key is
 * held: 4 frames is 12.5 cells a second at 50 Hz. */
#define MOVE_FRAMES 4

/* The cells the character can reach. Rows 0 to 3 hold the text. */
#define MIN_COL 1
#define MAX_COL 38
#define MIN_ROW 5
#define MAX_ROW 30

/* In text mode a cell's attribute is a palette pair number shifted left by
 * one. Pair n uses entry 2n for paper (pixel 0) and 2n + 1 for ink
 * (pixel 1). */
#define PAIR(n) ((n) << 1)
#define A_BLANK PAIR(0)
#define A_TEXT  PAIR(1)

/* The character's colours are pairs 2 to 5. */
#define FIRST_COLOUR 2
#define COLOURS      4

/* Paper and ink of each pair, as RRRGGGBB colours. 0xE3 is not used: it is
 * the global transparent colour, and a pixel of that colour is not drawn. */
static const uint8_t pairs[] = {
    0x00, 0x00,     /* 0: black on black, empty cells */
    0x00, 0xB6,     /* 1: grey text */
    0x00, 0xFF,     /* 2: white */
    0x00, 0x1C,     /* 3: green */
    0x00, 0xE0,     /* 4: red */
    0x00, 0xFC      /* 5: yellow */
};

int main(void)
{
    uint8_t x = 20, y = 17;   /* the character's cell */
    uint8_t colour = 0;       /* 0 to COLOURS - 1 */
    uint8_t ticks = 0;        /* frames since the last move */
    uint8_t last = 0;         /* sp_key_edge's state */
    uint8_t key, row;

    /* 40x32 text-mode tilemap. Map at 0x6000, tile definitions at 0x7400,
     * both in bank 5. Tile n shows character n of the ROM font. */
    sp_tmap_setup(SP_PTR(0x6000), 0x20, 0x34, A_BLANK,
                  RTC_ENABLE_TILEMAP | RTC_ACTIVATE_TEXT_MODE |
                  RTC_FORCE_TILEMAP_OVER_ULA);
    sp_font_rom_copy(SP_PTR(0x7400));
    sp_pal_8bit_load(RPC_SELECT_TILEMAP_PALETTE_0, 0, pairs, sizeof(pairs));

    /* The map holds whatever was in memory: clear every row first. */
    for (row = 0; row < SP_TMAP_ROWS; ++row)
        sp_tmap_blank(row, 0, 40, ' ', A_BLANK);

    sp_tmap_text(1, 1, "Hold Q up  A down  O left  P right", A_TEXT);
    sp_tmap_text(3, 1, "Press SPACE to change the colour", A_TEXT);

    for (;;) {
        /* Wait for the raster to reach the line below the picture. The
         * loop runs once per frame, whatever the CPU speed. */
        sp_frame_wait(1);

        /* A single press: sp_key_edge reports SPACE once when it goes down,
         * and not again until it is released and pressed again. */
        if (sp_key_edge(&last) == ' ')
            colour = (colour + 1) % COLOURS;

        /* A held key: in_inkey gives the key that is down now, every frame
         * it is held. Move only every MOVE_FRAMES frames. */
        key = in_inkey();
        if (++ticks >= MOVE_FRAMES) {
            ticks = 0;
            sp_tmap_blank(y, x, 1, ' ', A_BLANK);   /* erase the old cell */
            if (key == 'q' && y > MIN_ROW) --y;
            if (key == 'a' && y < MAX_ROW) ++y;
            if (key == 'o' && x > MIN_COL) --x;
            if (key == 'p' && x < MAX_COL) ++x;
        }

        /* Draw the character in its cell and its colour. */
        sp_tmap_blank(y, x, 1, '@', PAIR(FIRST_COLOUR + colour));
    }
}
