/* Hello: asks for your name, reads it from the keyboard one key at a time,
 * then builds a greeting from it with the C string functions. */
#include <stdint.h>
#include <string.h>
#include <ctype.h>
#include <arch/zxn.h>

#include "mem/mem.h"
#include "tilemap/tilemap.h"
#include "palette/palette.h"
#include "input/input.h"
#include "irq/irq.h"

#define COLS 40

/* Where the name is typed: row 3, from column 3. */
#define NAME_ROW 3
#define NAME_COL 3

/* The most letters the name can hold. The buffer has one more byte for
 * the 0 that ends the string. */
#define NAME_MAX 16

/* The codes that z88dk's in_inkey gives for these keys. DELETE is CAPS
 * SHIFT + 0 on the key matrix, and the Next's own DELETE key sends the
 * same. */
#define KEY_DELETE 12
#define KEY_ENTER  13

/* In text mode a cell's attribute is a palette pair number shifted left by
 * one. Pair n uses entry 2n for paper (pixel 0) and 2n + 1 for ink
 * (pixel 1). */
#define PAIR(n) ((n) << 1)
#define A_BLANK PAIR(0)
#define A_TEXT  PAIR(1)
#define A_NAME  PAIR(2)
#define A_REPLY PAIR(3)

/* Paper and ink of each pair, as RRRGGGBB colours. */
static const uint8_t pairs[] = {
    0x00, 0x00,     /* 0: black on black, empty cells */
    0x00, 0xB6,     /* 1: grey text */
    0x00, 0xFF,     /* 2: white, the name as it is typed */
    0x00, 0xFC      /* 3: yellow, the greeting */
};

static char name[NAME_MAX + 1];

/* "Hello, " (sizeof counts its 0 byte), the name, and "!". */
static char reply[sizeof("Hello, ") + NAME_MAX + 1];

/* Reads letters and spaces into name[] until ENTER, and shows them as they
 * are typed. Returns the number of characters read. */
static uint8_t read_name(void)
{
    uint8_t len = 0;    /* characters in name[] */
    uint8_t last = 0;   /* sp_key_edge's state */
    uint8_t key;

    for (;;) {
        /* The cursor is the cell after the last character. */
        sp_tmap_blank(NAME_ROW, NAME_COL + len, 1, '_', A_NAME);

        /* One key press per frame at most. sp_key_edge reports a key once,
         * when it goes down, so a held key does not repeat. */
        sp_frame_wait(1);
        key = sp_key_edge(&last);

        if (key == KEY_ENTER && len > 0)
            break;

        if (key == KEY_DELETE && len > 0) {
            /* Erase the cursor. The cell of the removed character becomes
             * the cursor at the top of the loop. */
            sp_tmap_blank(NAME_ROW, NAME_COL + len, 1, ' ', A_BLANK);
            --len;
        } else if ((isalpha(key) || key == ' ') && len < NAME_MAX) {
            /* A full buffer ignores the key: len stops at NAME_MAX. */
            name[len] = key;
            sp_tmap_blank(NAME_ROW, NAME_COL + len, 1, key, A_NAME);
            ++len;
        }
    }

    /* End the string, and take the cursor off the screen. */
    name[len] = 0;
    sp_tmap_blank(NAME_ROW, NAME_COL + len, 1, ' ', A_BLANK);
    return len;
}

int main(void)
{
    uint8_t row;

    /* 40x32 text-mode tilemap. Map at 0x6000, tile definitions at 0x7400,
     * both in bank 5. Tile n shows character n of the ROM font. */
    sp_tmap_setup(SP_PTR(0x6000), 0x20, 0x34, A_BLANK,
                  RTC_ENABLE_TILEMAP | RTC_ACTIVATE_TEXT_MODE |
                  RTC_FORCE_TILEMAP_OVER_ULA);
    sp_font_rom_copy(SP_PTR(0x7400));
    sp_pal_8bit_load(RPC_SELECT_TILEMAP_PALETTE_0, 0, pairs, sizeof(pairs));

    /* The map holds whatever was in memory: clear every row first. */
    for (row = 0; row < SP_TMAP_ROWS; ++row)
        sp_tmap_blank(row, 0, COLS, ' ', A_BLANK);

    sp_tmap_text(1, 1, "What is your name?", A_TEXT);
    sp_tmap_text(NAME_ROW, 1, ">", A_TEXT);
    sp_tmap_text(5, 1, "DELETE removes a letter, ENTER ends", A_TEXT);

    read_name();

    /* Capitalise the first letter: "dee" becomes "Dee". toupper leaves
     * anything that is not a lower-case letter as it is. */
    name[0] = toupper(name[0]);

    /* Build "Hello, Dee!" in reply[]. strcpy copies the first part with its
     * 0 byte, and each strcat adds to the end of the string so far. */
    strcpy(reply, "Hello, ");
    strcat(reply, name);
    strcat(reply, "!");

    /* strlen counts the characters, so the greeting can be centred. */
    sp_tmap_text(8, (COLS - strlen(reply)) / 2, reply, A_REPLY);

    /* A NEX has nothing to return to: it runs until the machine is reset. */
    for (;;) {
    }
}
