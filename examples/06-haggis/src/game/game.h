#ifndef GAME_H
#define GAME_H

#include <stdint.h>

/* --- for the rest of the program: call these with sp_far16 ------------------*/

void *game_start(void);             /* once, before the interrupt starts */
void *game_pass(void);              /* one run of the rules */

/* --- in the bank ------------------------------------------------------------*/

/* A place is where the feet are, in 1/16 of a world unit. A cell is 16 units, so
 * the high byte of x is the column and that of y the row. */
#define AT(units)   ((int16_t)(units) << 4)

enum { TITLE, PLAY, WON, LOST };
extern uint8_t state;
extern uint8_t round_now;           /* from 1 */
extern uint8_t seconds;             /* that are left */
extern uint8_t penned;              /* haggis in the pen */
extern uint16_t score, best;        /* in haggis */
extern uint8_t eaten;               /* haggis that Nessie had */

uint8_t chance(void);               /* 0 to 255 */
uint8_t is_near(int16_t x, int16_t y, int16_t to_x, int16_t to_y, uint8_t units);

#define HARD    1                   /* stones, walls and water */
#define PEN     2                   /* a wild haggis does not go in by itself */
uint8_t is_free(int16_t x, int16_t y, uint8_t size, uint8_t not);

void show(uint8_t mover, int16_t x, int16_t y, int16_t z, uint8_t pic);
void look(uint8_t mover, int8_t across);    /* more than 0: to the right, less: to the left */
void hide(uint8_t mover);

extern int16_t piper_x, piper_y;
extern uint8_t tammy;               /* 1 while he has it */
void piper_start(void);
void piper_pass(uint8_t held);      /* SP_JOY_ bits */

enum { WILD, FOLLOWS, PENNED, GONE };
typedef struct {
    int16_t x, y;
    uint8_t mode;
    uint8_t way;                    /* 0 to 7, clockwise */
    uint8_t wait;                   /* passes until it turns, or comes back */
    uint8_t round;                  /* passes that it keeps its way */
    uint8_t slot;                   /* its place in the pen */
} haggis_t;
extern haggis_t haggis[];
void haggis_start(void);
void haggis_pass(void);
void haggis_eaten(haggis_t *h);

void nessie_start(void);
void nessie_pass(void);

void notes_start(void);
void notes_pass(void);

extern uint8_t midged;              /* 1 while the midges are on the piper */
void midges_start(void);
void midges_pass(void);

void panel_start(void);
void panel_state(void);             /* the texts of a new state */
void panel_numbers(void);
void panel_say(const char *text);   /* on the line under the glen, for a while */
void panel_pass(void);

#endif
