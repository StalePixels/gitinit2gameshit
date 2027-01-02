#ifndef ISO_H
#define ISO_H

#include "iso3d/iso3d.h"
#include "clock/clock.h"
#include "glen.h"

/* --- for main.c: these are in main memory (iso_main.c) ---------------------*/

/* Draws the first picture. Call it once, after sp_clock_start. */
void iso_start(void);

/* The next picture, and the rules when they are due. Call it all the time. */
void iso_frame(void);

/* --- for the rules ----------------------------------------------------------*/

#define ISO_PASS    20          /* 1/300 s from one run of the rules to the next: 15 a second */
#define ISO_SECOND  15          /* passes in a second */

/* Each thing that moves has its own place in iso_movers, always the same one. */
#define NOTES 3
enum {
    PIPER,
    HAGGIS,
    NESSIE = HAGGIS + GLEN_HAGGIS_COUNT,
    NOTE,
    MIDGES = NOTE + NOTES,
    ISO_MOVERS
};
extern sp_iso_mover_t iso_movers[ISO_MOVERS];   /* in main memory */

/* The pictures. The first ones have the numbers of the tiles in art/map/glen.tmx. */
enum {
    PIC_GROUND,
    PIC_THISTLE = 8, PIC_BUSH, PIC_FENCE, PIC_STONE, PIC_SMALL_STONE,
    PIC_DOOR, PIC_WINDOW, PIC_ROOF, PIC_TELEPHONE,
    PIC_HILLS,
    PIC_PIPER = PIC_HILLS + 4,  /* looking at you: still, and two steps */
    PIC_PIPER_BACK = PIC_PIPER + 3,
    PIC_PIPER_PLAYS = PIC_PIPER_BACK + 3,
    PIC_HAGGIS = PIC_PIPER_PLAYS + 2,
    PIC_HAGGIS_HAPPY = PIC_HAGGIS + 2,
    PIC_NESSIE,
    PIC_NESSIE_EATS,
    PIC_NESSIE_TAMMY,
    PIC_BUBBLES,
    PIC_NOTE,
    PIC_MIDGES = PIC_NOTE + 3,
    ISO_PICS = PIC_MIDGES + 2
};

/* The sets of 16 colours of the movers, in the order of art/draw.py. */
enum { SET_PIPER, SET_BARE, SET_HAGGIS, SET_NESSIE, SET_MIDGES, SET_NOTE };

/* --- in the bank ------------------------------------------------------------*/

extern const sp_iso_pic_t iso_pics[ISO_PICS];

void iso_art(void);                     /* iso_art.c: the colours */
void iso_world(void);                   /* iso_world.c: the window, and the scene */

#endif
