#ifndef SNEK_GAME_H
#define SNEK_GAME_H

/* The game logic lives in this 16K bank. Main memory calls these through
 * sp_far16, so each takes no arguments and returns void *. */
#define GAME_BANK 40

/* Title screen. Waits for a key, seeds rand() from the wait, then draws
 * the board. */
void *snek_new(void);

/* One call per video frame. The snake moves every few frames. Returns 0
 * while the game runs and a non-zero value when the snake has died. */
void *snek_step(void);

/* Shows the game over message and waits for SPACE. */
void *snek_over(void);

#endif
