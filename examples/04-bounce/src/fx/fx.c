#include <stdint.h>
#include "../game.h"
#include "fx.h"

/* Runs at 0xC000 while sp_far16 has the bank mapped. */
void *fx_step(void)
{
    uint8_t i;
    ball_t *b;

    for (i = 0; i < NBALLS; ++i) {
        b = &balls[i];
        b->x += b->dx;
        b->y += b->dy;

        if (b->x < 0) {
            b->x = 0;
            b->dx = -b->dx;
        } else if (b->x > SCREEN_W - BALL_SIZE) {
            b->x = SCREEN_W - BALL_SIZE;
            b->dx = -b->dx;
        }
        if (b->y < 24) {
            b->y = 24;
            b->dy = -b->dy;
        } else if (b->y > PLAY_H - BALL_SIZE) {
            b->y = PLAY_H - BALL_SIZE;
            b->dy = -b->dy;
        }

        /* A falling ball that reaches the paddle's top edge bounces and scores. */
        if (b->dy > 0
            && b->y + BALL_SIZE >= PADDLE_Y
            && b->y + BALL_SIZE <= PADDLE_Y + 8
            && b->x + BALL_SIZE > paddle_x
            && b->x < paddle_x + PADDLE_W) {
            b->y = PADDLE_Y - BALL_SIZE;
            b->dy = -b->dy;
            if (score < 9999)
                ++score;
        }
    }
    return 0;
}
