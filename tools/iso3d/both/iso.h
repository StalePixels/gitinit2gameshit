#ifndef ISO_H
#define ISO_H

#include "iso3d/iso3d.h"
#include "clock/clock.h"

/* --- for main.c: these are in main memory (iso_main.c) ---------------------*/

/* The handler for sp_clock_start. A program with a handler of its own calls
 * sp_clock_frame and sp_iso_show from it, each once in a frame. */
void iso_interrupt(void);

/* Draws the first picture. Call it once, after sp_clock_start. */
void iso_start(void);

/* The next picture, and the rules when they are due. Call it all the time. */
void iso_frame(void);

/* --- in the bank ------------------------------------------------------------*/

#define ISO_PASS  12            /* 1/300 s from one run of the rules to the next: 25 a second */

/* The pictures of blocks have the numbers of the tiles in art/map/blocks.png. */
enum { PIC_FLOOR_A, PIC_FLOOR_B, PIC_STONE, PIC_WOOD, PIC_WINDOW, PIC_WALKER, ISO_PICS };

extern const sp_iso_pic_t iso_pics[ISO_PICS];

#define ISO_MOVERS 1
extern sp_iso_mover_t iso_movers[ISO_MOVERS];   /* in main memory */

void iso_art(void);                     /* iso_art.c: the colours */
void iso_world(void);                   /* iso_world.c: the window, and the scene */
{follow}void iso_rules_start(void);             /* iso_rules.c: the movers at the start */
void iso_rules(void);                   /* one pass */

#endif
