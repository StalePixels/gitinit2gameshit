#ifndef FX_H
#define FX_H

/* The fx code bank. */
#define FX_BANK 40

/* Moves every ball one frame, bounces it off the edges and the paddle, and
 * adds to the score. Call it with sp_far16(fx_step, SP_BANK16(FX_BANK)). */
void *fx_step(void);

#endif
