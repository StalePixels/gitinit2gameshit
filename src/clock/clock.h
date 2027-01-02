#ifndef SP_CLOCK_H
#define SP_CLOCK_H

#include <stdint.h>
#include "irq/irq.h"

/*
 * The frame interrupt as a clock, and rules that run at their own rate.
 *
 * Time is in units of 1/300 s: a frame is SP_CLOCK_UNITS_50 units at 50 Hz
 * and SP_CLOCK_UNITS_60 at 60 Hz, so both are whole numbers.
 *
 * sp_clock_state.c and sp_clock_frame.c must link in main memory: the
 * interrupt uses them while any bank is mapped. The other files can be in a
 * bank.
 */

#define SP_CLOCK_SECOND    300    /* units in a second */
#define SP_CLOCK_UNITS_50  6      /* units in a frame at 50 Hz */
#define SP_CLOCK_UNITS_60  5      /* units in a frame at 60 Hz */

/* In sp_clock_state.c. Both counts wrap from 255 to 0. */
extern volatile uint8_t sp_clock_frames;  /* frames of the display */
extern volatile uint8_t sp_clock_ticks;   /* fiftieths of a second, at 50 and 60 Hz */
extern uint8_t sp_clock_units;            /* units in a frame: 6 at 50 Hz, 5 at 60 Hz */
extern uint8_t sp_clock_part;             /* units of the tick that has begun; for sp_clock_frame */
extern uint8_t sp_clock_seen;             /* sp_clock_frames at the last sp_clock_wait */
extern uint8_t sp_clock_table[63];        /* room for the aligned 32-byte vector table */

/*
 * sp_clock_start - set the counts to 0, read the display rate into
 * sp_clock_units, and start hardware IM2 with sp_irq_im2_on and the vector
 * table in sp_clock_table.
 *   handler: the program's C handler, which calls sp_clock_frame once in
 *            each frame; or 0, and sp_clock_frame is the handler.
 *   Interrupts are on afterwards. Changes what sp_irq_im2_on changes.
 *   MMU: none. Calls: sp_irq_im2_on, sp_video_is_60hz, sp_clock_frame,
 *   sp_clock_state.
 */
void sp_clock_start(sp_irq_handler_t handler);

/*
 * sp_clock_frame - count one frame: sp_clock_frames goes up by 1, and
 * sp_clock_ticks by 1, or at 60 Hz by 0 in one frame of six.
 *   Call it from the frame interrupt handler only.
 *   MMU: none. Calls: sp_clock_state.
 */
void sp_clock_frame(void);

/*
 * sp_clock_wait - wait until a frame has begun since the last call. When one
 * has begun already, it returns at once.
 *   Returns the frames that have begun since the last call: 1 when the
 *   program is on time, more when it is late. The count is modulo 256, so
 *   each 256 frames of lateness are lost.
 *   It never returns when interrupts are off or the handler does not call
 *   sp_clock_frame.
 *   MMU: none. Calls: sp_clock_state.
 */
uint8_t sp_clock_wait(void);

/* The time of a pass of the rules, in units of 1/300 s. */
typedef struct {
    uint16_t length;    /* from one pass to the next */
    uint16_t at;        /* since the last pass */
} sp_pass_t;

/*
 * sp_pass_start - set the length of a pass. The first pass is due `length`
 * units from now.
 *   length: 6 to 65535. Not checked: with 0, sp_pass_step never returns;
 *           with 1 to 5, its result can go past 255 and wrap.
 *   MMU: none. Calls: none.
 */
void sp_pass_start(sp_pass_t *p, uint16_t length);

/*
 * sp_pass_step - move the time on by `frames` frames.
 *   frames: 0 to 255, from sp_clock_wait.
 *   Returns the passes that are due now, 0 or more.
 *   MMU: none. Calls: sp_clock_state (sp_clock_units).
 */
uint8_t sp_pass_step(sp_pass_t *p, uint8_t frames);

/*
 * sp_pass_part - how far the time is from the last pass to the next.
 *   Returns at * 256 / length, rounded down: 0 at the pass, 128 half way.
 *   255 when at is not below length.
 *   MMU: none. Calls: none.
 */
uint8_t sp_pass_part(const sp_pass_t *p) __preserves_regs(iyl,iyh) __z88dk_fastcall;

#endif
