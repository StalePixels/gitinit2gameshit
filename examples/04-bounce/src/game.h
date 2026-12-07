#ifndef GAME_H
#define GAME_H

#include <stdint.h>

/* Game state that lives in main memory. Code in the fx bank reads and
 * writes it, because a bank can call and use anything in main memory. */

#define NBALLS     6
#define BALL_SIZE  16
#define SCREEN_W   320
#define SCREEN_H   256
#define PLAY_H     256   /* the balls use the whole 320x256 area */

#define PADDLE_W   64
#define PADDLE_H   16
#define PADDLE_Y   232

typedef struct {
    int16_t x, y;      /* top left corner, in Layer 2 pixels */
    int8_t dx, dy;     /* pixels per frame */
} ball_t;

extern ball_t balls[NBALLS];
extern int16_t paddle_x;
extern uint16_t score;

#endif
