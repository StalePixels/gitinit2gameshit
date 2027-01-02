#ifndef SP_ROOM_H
#define SP_ROOM_H

#ifdef dotn
#error "room works in a NEX only: a dot command has no pages of its own for the three pictures"
#endif

#include <stdint.h>
#include "input/input.h"

/*
 * A room seen from the side, and characters who walk in it: Layer 2 in
 * 320x256 mode, 8 bits for each pixel.
 *
 * The program has the story. The engine draws the characters behind and in
 * front of the scenery, moves them round obstacles, and says what is at a
 * place on the screen.
 *
 * Every place is a pixel of the screen: x 0 to 319, y 0 to 255. The place of
 * a character is between its feet. Who has the larger y is in front.
 *
 * There is one engine. Its settings are in sp_room and the characters in
 * sp_room_cast. docs/room.md has the RAM that it takes, the form of the data
 * and a complete program.
 *
 * sp_room_state.c and sp_room_show.c link in main memory. All the other files
 * link in one 16K bank.
 */

#define SP_ROOM_CAST     8      /* most characters */
#define SP_ROOM_POINTS   12     /* corners of a path that are kept at a time */
#define SP_ROOM_CHANGES  8      /* changes of the picture that are kept apart */

/* facing */
#define SP_ROOM_RIGHT    0
#define SP_ROOM_LEFT     1
#define SP_ROOM_FRONT    2      /* towards the player */
#define SP_ROOM_BACK     3

/* action. The others, from 2, are the program's. */
#define SP_ROOM_STAND    0
#define SP_ROOM_WALK     1

/* What sp_room_at returns: a shape's name, 1 to 127, or this bit and the
 * number of a character. */
#define SP_ROOM_NOTHING  0
#define SP_ROOM_SOMEBODY 0x80

#define SP_ROOM_NO_POINTER 0xFF

typedef struct {
    int16_t x;              /* between the feet */
    uint8_t y;
    uint8_t figure;         /* first 8K page of its pictures. 0: nobody */
    uint8_t speed_x;        /* most pixels across in a pass, from 1 */
    uint8_t speed_y;        /* and down */
    /* the program only reads these */
    uint8_t facing;         /* SP_ROOM_RIGHT ... */
    uint8_t action;         /* SP_ROOM_STAND ... */
    uint8_t walking;        /* 1 until it is there */
    uint8_t playing;        /* 1 until the last step of the action has ended */
    uint8_t step;           /* of the action */
    uint8_t left;           /* passes of the step that are left. 0: it has not begun */
} sp_room_char_t;

typedef struct {
    uint8_t bank[2];        /* 16K banks of the two pictures that show, five in a row each */
    uint8_t clean;          /* first 8K page of the room's picture, ten in a row */
    uint8_t data;           /* first 8K page of the room's data */
    uint8_t work;           /* first 8K page of the engine's tables, two in a row */
    uint8_t pointer;        /* 8-bit sprite pattern of the pointer, or SP_ROOM_NO_POINTER */
    uint8_t hot_x, hot_y;   /* the pixel of the pattern that points */
} sp_room_t;

typedef struct {
    uint8_t buttons;        /* SP_MOUSE_* that went down, 0: none */
    int16_t x;
    uint8_t y;
} sp_room_click_t;

extern sp_room_t sp_room;                       /* these three in sp_room_state.c */
extern sp_room_char_t sp_room_cast[SP_ROOM_CAST];
extern sp_mouse_t sp_room_mouse;                /* x and y: where the pointer is */

/*
 * sp_room_start - start the engine: Layer 2 in 320x256 mode at
 * sp_room.bank[0], no characters, the pointer in the middle.
 *   Set bank and work first. It writes no palette, no layer order, and does
 *   not switch Layer 2 or the sprites on.
 *   MMU: 2, 3, put back.
 */
void sp_room_start(void);

/*
 * sp_room_scene - begin a room. sp_room.clean has its picture, and
 * sp_room.data its data. The next sp_room_picture shows it. Until then the
 * old one stays.
 *   The characters stay as they are, and stand still.
 *   MMU: 0 to 3, put back.
 */
void sp_room_scene(void);

/*
 * sp_room_put - place character n at once, standing.
 *   x can be outside the screen.
 *   MMU: none.
 */
void sp_room_put(uint8_t n, int16_t x, uint8_t y, uint8_t facing);

/*
 * sp_room_walk - send character n to a place. A walk that it was on ends.
 *   When nobody can stand there, or no path goes there, it goes to the
 *   nearest place that it can reach.
 *   Returns 1 when it walks, and 0 when it is there already.
 *   MMU: 2, 3, put back.
 */
uint8_t sp_room_walk(uint8_t n, int16_t x, uint8_t y);

/* sp_room_stop - character n stands where it is. MMU: none. */
void sp_room_stop(uint8_t n);

/*
 * sp_room_act - start an action of character n from its first step. A walk
 * that it was on ends. `playing` of the character is 1 until the last step
 * has ended, and stays 1 for an action that repeats.
 *   MMU: none.
 */
void sp_room_act(uint8_t n, uint8_t action, uint8_t facing);

/*
 * sp_room_pass - move the characters that walk, and their animations, one
 * pass on.
 *   MMU: 2, 3, put back.
 */
void sp_room_pass(void);

/*
 * sp_room_picture - draw the characters where they are now. The next frame
 * shows it. When the last picture has not been shown yet, it waits for that
 * first. Interrupts must be on.
 *   MMU: 0 to 3, put back.
 */
void sp_room_picture(void);

/*
 * sp_room_show - show the picture that waits, read the mouse and place the
 * pointer. The frame interrupt calls it once in each frame.
 *   MMU: none. Calls: sp_room_state, sp_mouse_320_update.
 */
void sp_room_show(void);

/*
 * sp_room_click - the last press of a mouse button that it has not given yet.
 *   Returns c->buttons, 0 for none.
 *   MMU: none.
 */
uint8_t sp_room_click(sp_room_click_t *c) __z88dk_fastcall;

/*
 * sp_room_at - what the player sees at a place: SP_ROOM_SOMEBODY + n for a
 * character, the name of a shape, or SP_ROOM_NOTHING.
 *   MMU: 2, 3, put back.
 */
uint8_t sp_room_at(int16_t x, uint8_t y);

/*
 * sp_room_part - draw part n of the room's data on the clean picture. The
 * next sp_room_picture shows it.
 *   MMU: 0, 2, 3, put back.
 */
void sp_room_part(uint8_t n);

/*
 * sp_room_shape_set - switch shape n of the room's data on or off. One that is
 * off hides nobody, and sp_room_at does not find it.
 *   n is its place in the table, not its name.
 *   MMU: 2, 3, put back.
 */
void sp_room_shape_set(uint8_t n, uint8_t on);

#endif
