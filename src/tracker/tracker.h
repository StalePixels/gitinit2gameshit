/*
 * tracker.h - a music player for the Next's three AY chips.
 *
 * It plays the tunes that sp.py trk compile makes from a song,
 * a .spm text file (docs/tracker.md), on one, two or three chips, from the frame interrupt. It
 * does not play .pt3 files.
 *
 * sp_trk_frame is in main memory, for the interrupt handler. It calls
 * sp_trk_tick, which is in the music bank: one 16K CODE bank with the
 * player, the compiled tunes under the C name sp_trk_data, and as a rule the
 * program's sound effects.
 *
 * Every tick the player fills sp_trk_chip, the registers of the three chips.
 * The program's own effects function can then change them, and sp_trk_tick
 * writes them out. Nothing else may write the AY chips.
 *
 * Checks: none.
 *
 * zsdcc, -clib=sdcc_iy.
 */

#ifndef SP_TRACKER_H
#define SP_TRACKER_H

#include <stdint.h>

#define SP_TRK_CHIPS 3

/* The registers of one AY chip for this tick. */
typedef struct {
    uint8_t reg[11];            /* registers 0 to 10 */
    uint8_t env_low, env_high;  /* registers 11 and 12 */
    uint8_t env_shape;          /* register 13 */
    uint8_t env_start;          /* 1: write registers 11 to 13 in this tick; 2: 11 and 12 */
    /* The rest is the player's own. */
    uint8_t env_on;             /* the tune moves the period of the envelope: */
    uint16_t env_base;          /* it is the sum of these three */
    int16_t env_slide;
    int8_t env_add;
    uint8_t noise;              /* added to the noise periods of the tune */
    int16_t env_step;           /* what env_slide moves by, */
    uint8_t env_ticks;          /* every so many ticks */
    uint8_t env_left;
} sp_trk_chip_t;

/* The program's effects: called in every tick between the player and the
 * writes to the chips, with the music bank at 0xC000-0xFFFF. */
typedef void (*sp_trk_fx_t)(void);

/*
 * sp_trk_state
 * What the program, the interrupt and the music bank share, in
 * sp_trk_state.c. Links in main memory.
 */
extern volatile uint8_t sp_trk_tune;     /* the program sets it: the tune to play, from 1; 0 for none */
extern volatile uint8_t sp_trk_hold;     /* the program sets it: sp_trk_frame does nothing while it is not 0 */
extern volatile uint8_t sp_trk_playing;  /* the tune that plays, 0 for none */
extern volatile uint8_t sp_trk_chips;    /* the chips that it uses, the last ones; 0 when none plays */
extern volatile uint16_t sp_trk_ticks;   /* ticks since it started, 50 a second */
extern sp_trk_fx_t sp_trk_fx;            /* sp_trk_init sets these three */
extern uint8_t sp_trk_page;
extern uint8_t sp_trk_60hz;

/*
 * sp_trk_init
 * Turns on the three AY chips in stereo, and tells sp_trk_frame where the
 * music bank is. Call it once, before the interrupt calls sp_trk_frame.
 * page: bank page of the music bank, SP_BANK16(n).
 * fx: the program's effects function, in the music bank or in main memory;
 * 0 for none.
 * MMU: none. Changes the NextReg selected at port 0x243B.
 * Calls: sp_trk_state, sp_video_is_60hz.
 */
void sp_trk_init(uint8_t page, sp_trk_fx_t fx);

/*
 * sp_trk_frame
 * One frame of sound. Call it in every frame interrupt, at 50 or 60 Hz. At
 * 60 Hz every sixth call does nothing, so there are 50 ticks a second. The
 * tick runs on a stack of its own.
 * MMU: puts back MMU6 and MMU7. Changes the NextReg selected at port 0x243B.
 * Links in main memory. Calls: sp_trk_state, sp_far16, and sp_trk_tick
 * through sp_far16.
 */
void sp_trk_frame(void);

/*
 * sp_trk_tick
 * One tick: moves the tune on, calls the effects function, and writes the
 * three chips. sp_trk_frame calls it. Link it in the music bank with
 * sp_trk_data. Returns 0.
 * MMU: none. Calls: sp_trk_state, the effects function.
 */
void *sp_trk_tick(void);

/* In the music bank: the registers for this tick, for the effects function. */
extern sp_trk_chip_t sp_trk_chip[SP_TRK_CHIPS];

/* In the music bank: what sp.py trk compile wrote. The program adds it with
 * "sp.py asset add FILE BANK --symbol sp_trk_data --no-size". */
extern const uint8_t sp_trk_data[];

#endif
