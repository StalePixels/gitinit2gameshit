/*
 * speech.h - a voice: it makes speech from a text of sounds, while the
 * program runs. No recording is stored, and no word.
 *
 * The text has the symbols of the Currah uSpeech, such as "he(ll)(oo)".
 * docs/speech.md lists them. sp_say_start takes the text, and sp_say_make
 * makes the next samples, as many as the caller asks for. The caller sends
 * them to a DAC in its own way.
 *
 * A formant of a voice is a ring that dies away after each pulse of the
 * throat. The rings are waves in a table: for each pulse, sp_say_make adds
 * four of them, each with its strength. A noise is a table too.
 *
 * The tables are 30720 bytes in four 8K pages, one after the other:
 * sp_say_waves.bin, then sp_say_noises.bin. sp_say_page is the first page.
 *
 * Not checked: sp_say_page, and the buffer.
 *
 * zsdcc, -clib=sdcc_iy.
 */

#ifndef SP_SPEECH_H
#define SP_SPEECH_H

#include <stdint.h>

/* The samples in a second that the voice is made for. */
#define SP_SAY_RATE       15625U

/* No sample is higher than this, or lower than this with a minus. */
#define SP_SAY_PEAK       80

/* The first of the two MMU slots that sp_say_make maps the tables in. */
#ifndef SP_SAY_MMU_SLOT
#define SP_SAY_MMU_SLOT   2
#endif

#if SP_SAY_MMU_SLOT < 2 || SP_SAY_MMU_SLOT > 4
#error "SP_SAY_MMU_SLOT must be 2, 3 or 4: it and the slot after it must not hold ROM, DivMMC memory or banked code"
#endif

/* The segments that one text can have. A sound has one to three, a pause one. */
#ifndef SP_SAY_SEGMENTS
#define SP_SAY_SEGMENTS   80
#endif

#if SP_SAY_SEGMENTS > 250
#error "SP_SAY_SEGMENTS must be 250 or less"
#endif

/* What sp_say_start returns when the text has more segments than that. */
#define SP_SAY_CUT        255

/*
 * sp_say_state
 * The voice's state, in sp_say_state.c. The program sets sp_say_page before
 * the first sp_say_make. The rest is for the functions of this folder.
 */
typedef struct {
    uint8_t steps;              /* 2.5 ms each */
    uint8_t level[6];           /* three frequencies, then three strengths */
    uint8_t voice, breath;
    uint8_t noise, loud;        /* which one from 1, or 0 */
    uint8_t reach;              /* quarters of a step */
    uint8_t up;                 /* a raised pitch */
} sp_say_segment_t;

extern uint8_t sp_say_page;                 /* the first 8K page of the tables */
extern sp_say_segment_t sp_say_segment[];
extern uint8_t  sp_say_segments;            /* 0: nothing to say */
extern uint8_t  sp_say_now;                 /* the segment that comes next */
extern uint16_t sp_say_total;               /* steps of the whole text */

/*
 * sp_say_start
 * Takes a text of n letters. What the voice was saying ends.
 * Returns 0; or how many letters it left out, because they are no sound;
 * or SP_SAY_CUT when the text is too long and its end is left out.
 */
uint8_t sp_say_start(const char *text, uint8_t n) __z88dk_callee;

/*
 * sp_say_make
 * Makes the next n samples at to, signed. None is above SP_SAY_PEAK.
 * Returns how many it made: less than n at the end of the text, then 0.
 */
uint16_t sp_say_make(int8_t *to, uint16_t n) __z88dk_callee;

#endif
