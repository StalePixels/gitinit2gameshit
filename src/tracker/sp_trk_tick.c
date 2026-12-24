/* Plays a tune on nine channels: chip 0 A, B, C, then chip 1, then chip 2.
 * Each channel reads its own events. docs/tracker.md, "The data", has the
 * format. */
#include <stdint.h>
#include <arch/zxn.h>
#include "tracker/tracker.h"

/* Events. 0 to 95 is a note, 0 for C1. 128 and up set the length, 1 to 128
 * rows, of the events after them. */
#define EV_REST    96
#define EV_HOLD    97
#define EV_GLIDE   98           /* the next note slides on from the last one */
#define EV_INS     99
#define EV_VOLUME  100
#define EV_CHORD   101          /* 0 for none */
#define EV_CALL    102          /* offset, transpose */
#define EV_RETURN  103
#define EV_JUMP    104          /* offset */
#define EV_TEMPO   105          /* ticks for a row, 8.8 */
#define EV_ENV     106          /* the envelope: shape, period */
#define EV_ENV_OFF 107
#define EV_ENV_SLIDE 108        /* step, ticks */
#define EV_NOISE   109          /* added to the noise periods of the chip */
#define EV_SLIDE   110          /* step, ticks: these four wait for the next note or hold */
#define EV_PORTA   111          /* speed, ticks */
#define EV_PLACE   112          /* tick of the instrument, note of the chord */
#define EV_GATE    113          /* ticks on, off */
#define EV_ARP     114          /* a chord, from its first note */
#define EV_PHRASE  115          /* offset: events that are there more than once */
#define EV_PHRASE_END 116
#define EV_TICKS   117          /* the tempo in whole ticks */
#define EV_LENGTH  128

/* An instrument: a head, then its steps of STEP bytes. */
#define INS_RELEASE 0           /* ticks for each volume level after a rest */
#define INS_DELAY   1           /* ticks before the vibrato */
#define INS_DEPTH   2           /* the vibrato is period >> depth; 0 is none */
#define INS_CHORD   3           /* ticks for each note of a chord */
#define INS_DETUNE  4           /* added to the period */
#define INS_SHAPE   5           /* the envelope: shape and the KIND bits, period */
#define INS_ENV_LOW 6
#define INS_ENV_HIGH 7
#define INS_BUZZ    6           /* with KIND_BUZZ: the multiplier of the period, and the shift */
#define INS_SHIFT   7
#define INS_STEPS   8

#define STEP        4
#define STEP_TICKS  0           /* 0 ends the list: go back STEP_LEVEL bytes */
#define STEP_LEVEL  1           /* volume and the bits below */
#define STEP_PITCH  2           /* semitones added to the note */
#define STEP_NOISE  3
#define LEVEL_NO_TONE 0x10
#define LEVEL_NOISE   0x20
#define LEVEL_ENV     0x40
#define LEVEL_LONG    0x80      /* two more bytes: MOVE bits, and the period's offset in bits 0 to 11 */
#define STEP_MOVE     4
#define MOVE_PERIOD   0x1000    /* the offset stays */
#define MOVE_OTHER    0x2000    /* the offset of the noise or the envelope, in STEP_NOISE, stays */
#define MOVE_UP       0x4000    /* louder by one in every tick */
#define MOVE_DOWN     0x8000

#define KIND_SLIDES 0x01        /* a slide has started in this note */
#define KIND_GATED  0x02
#define KIND_SCALE  0x10        /* from the instrument: the volume is a fraction */
#define KIND_BUZZ   0x20        /* the envelope follows the note */
#define KIND_NOTES  0x40        /* the envelope comes from EV_ENV */
#define KIND_MOVES  0x80        /* the steps have offsets */

#define ENV_ON      1           /* EV_ENV: the envelope sounds in this channel */
#define ENV_BEGIN   2           /* KIND_BUZZ: channel_step starts the envelope */
#define NO_END      0xFF        /* slide_to of a slide that goes on */

#define OFF      0
#define SOUNDS   1
#define RELEASED 2
#define MUTED    4              /* a bit: EV_GATE keeps the note silent */

typedef struct {
    const uint8_t *at;          /* the next event */
    const uint8_t *back;        /* where EV_RETURN goes */
    const uint8_t *ins;
    const uint8_t *step;
    const uint8_t *chord;
    uint16_t period;
    uint16_t target;            /* where a glide goes */
    uint8_t state;
    uint8_t transpose;
    uint8_t length;             /* rows of each event */
    uint8_t left;               /* rows left of this one */
    uint8_t volume;             /* 0 full, 15 silent */
    uint8_t fade;               /* the same, from the release */
    uint8_t fade_left;
    uint8_t note;
    uint8_t ticks;              /* left of the step */
    uint8_t chord_at;
    uint8_t chord_left;
    uint8_t wait;               /* ticks before the vibrato */
    uint8_t phase;
    uint8_t depth;              /* of the vibrato, in period units */
    uint8_t kind;               /* KIND bits; 0 for a note with none of what follows */
    uint8_t env;
    uint16_t drift;             /* what MOVE_PERIOD has added up */
    int8_t swell;               /* the same for MOVE_UP and MOVE_DOWN */
    int8_t hiss;                /* for MOVE_OTHER with noise */
    int8_t sway;                /* and without */
    int16_t slide;              /* added to the period */
    uint8_t slide_left;         /* ticks to the next step of it, 0 for none */
    uint8_t gate_left;
    uint8_t slide_ticks;
    int16_t slide_step;
    int16_t slide_goal;         /* a glide ends here, */
    uint8_t slide_to;           /* on this note */
    uint8_t gate_on, gate_off;
    const uint8_t *phrase;      /* where EV_PHRASE_END goes */
} channel_t;

/* 109375 / Hz, C1 to B8. */
static const uint16_t periods[96] = {
    3345, 3157, 2980, 2812, 2655, 2506, 2365, 2232, 2107, 1989, 1877, 1772,
    1672, 1578, 1490, 1406, 1327, 1253, 1182, 1116, 1053, 994, 939, 886,
    836, 789, 745, 703, 664, 626, 591, 558, 527, 497, 469, 443,
    418, 395, 372, 352, 332, 313, 296, 279, 263, 249, 235, 221,
    209, 197, 186, 176, 166, 157, 148, 140, 132, 124, 117, 111,
    105, 99, 93, 88, 83, 78, 74, 70, 66, 62, 59, 55,
    52, 49, 47, 44, 41, 39, 37, 35, 33, 31, 29, 28,
    26, 25, 23, 22, 21, 20, 18, 17, 16, 16, 15, 14
};

sp_trk_chip_t sp_trk_chip[SP_TRK_CHIPS];

static channel_t channel[SP_TRK_CHIPS * 3];
static const uint16_t *table;   /* the periods of the tune's notes */
static sp_trk_chip_t *now;      /* the chip of the channel that reads events */
static uint16_t tempo;
static uint16_t clock;
static uint8_t quiet;           /* levels that a fade takes off every channel */
static uint8_t fade_tick;

/* From one part of channel_step to another. */
static uint16_t move;           /* the two bytes of a long step */
static uint8_t hiss_now;        /* the noise period */

/* What waits for the end of event(). */
static int16_t next_step;
static uint8_t next_ticks;
static uint8_t next_from;       /* EV_PORTA: the last note, and its slide */
static int16_t next_slide;
static struct {
    uint8_t place, chord;       /* EV_PLACE */
    uint8_t on, off;            /* EV_GATE */
} next;

/* The routines that take time are in assembly. The numbers in it
 * are the places in channel_t (IX), sp_trk_chip_t (IY) and an instrument. The C
 * under each does the same, and the two must stay the same. */

/* Starts a tune. sp_trk_data starts with the offsets of: the instruments, the
 * chords, tunes. Nothing of the tune before can be heard: what is not set here,
 * a channel sets before it reads it. The chips of the tune get registers 11 to
 * 13 in this tick, all 0, because they can hold an envelope of that tune. */
static void start(uint8_t tune) __naked __z88dk_fastcall __preserves_regs(iyl,iyh)
{
    (void)tune;
__asm
    push ix
    ld a,l
    ld (_sp_trk_playing),a
    ld h,0
    add hl,hl
    add hl,_sp_trk_data+2
    call start_offset
    ld a,(hl)
    inc hl
    push af                     ; bit 7: the tune has a tuning
    and 0x7F
    ld (_sp_trk_chips),a
    ld ix,_channel
    ld b,9
start_channel:
    call start_offset
    ld (ix+0),l                 ; at
    ld (ix+1),h
    xor a
    ld (ix+8),a                 ; chord
    ld (ix+9),a
    ld (ix+14),a                ; state
    ld (ix+15),a                ; transpose
    ld (ix+18),a                ; volume
    ld (ix+21),a                ; note
    ld (ix+28),a                ; kind
    ld (ix+29),a                ; env
    ld (ix+35),a                ; slide
    ld (ix+36),a
    inc a
    ld (ix+16),a                ; length
    ld (ix+17),a                ; left
    ex de,hl
    ld de,49                    ; the size of channel_t
    add ix,de
    djnz start_channel
    pop af
    rla
    jr nc,start_own
    call start_offset
    jr start_table
start_own:
    ld hl,_periods
start_table:
    ld (_table),hl

    ld hl,_sp_trk_chip
    ld de,_sp_trk_chip+1
    ld bc,77                    ; the size of the three chips, less one
    ld (hl),b
    ldir
    ld a,(_sp_trk_chips)
    ld b,a
    ld hl,_sp_trk_chip+66       ; env_start of the last chip
start_chip:
    ld (hl),1
    add hl,-26
    djnz start_chip

    ld h,b
    ld l,b
    ld (_clock),hl
    ld (_sp_trk_ticks),hl
    ld a,b
    ld (_quiet),a
    ld (_fade_tick),a
    inc h
    ld (_tempo),hl              ; 256: the first row starts in this tick
    pop ix
    ret

start_offset:                   ; hl = where the offset at hl goes, de = after the offset
    ld e,(hl)
    inc hl
    ld d,(hl)
    inc hl
    ex de,hl
    add hl,_sp_trk_data
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading. It is
 * not compiled. offset is a part of the assembly too.

static const uint8_t *offset(const uint8_t *p)
{
    return sp_trk_data + (p[0] | ((uint16_t)p[1] << 8));
}

static void start(uint8_t tune)
{
    const uint8_t *p = offset(sp_trk_data + 2 + 2 * tune);
    uint8_t first = *p++;
    channel_t *c = channel;
    uint8_t *b = (uint8_t *)sp_trk_chip;
    uint8_t i;

    sp_trk_playing = tune;
    sp_trk_chips = first & 0x7F;
    for (i = 0; i < SP_TRK_CHIPS * 3; ++i, ++c) {
        c->at = offset(p);
        p += 2;
        c->chord = 0;
        c->state = OFF;
        c->transpose = 0;
        c->volume = 0;
        c->note = 0;
        c->kind = 0;
        c->env = 0;
        c->slide = 0;
        c->length = 1;
        c->left = 1;
    }
    table = periods;
    if (first & 0x80)
        table = (const uint16_t *)offset(p);
    for (i = 0; i < sizeof sp_trk_chip; ++i)
        b[i] = 0;
    for (i = SP_TRK_CHIPS - sp_trk_chips; i < SP_TRK_CHIPS; ++i)
        sp_trk_chip[i].env_start = 1;
    clock = 0;
    sp_trk_ticks = 0;
    quiet = 0;
    fade_tick = 0;
    tempo = 256;
}
 */

/* Reads events up to the next note, rest or hold. Returns what event_wait has
 * to do after it, 0 for nothing. */
static uint8_t event(channel_t *c) __naked __z88dk_fastcall __preserves_regs(iyl,iyh)
{
    (void)c;
__asm
    push ix
    push hl
    pop ix
    ld e,(ix+0)
    ld d,(ix+1)                 ; de = the next event
    ld c,0                      ; c = 1 after EV_GLIDE, and the bits of event_wait
event_next:
    ld a,(de)
    inc de
    cp 128
    jr c,event_code
    sub 127
    ld (ix+16),a                ; length
    jr event_next
event_code:
    cp 96
    jr c,event_note
    cp 98
    jr z,event_glide
    jp nc,event_change
    rra
    jr c,event_done             ; EV_HOLD
    ld c,0
    ld a,(ix+14)                ; EV_REST
    dec a
    jr nz,event_silent          ; no note sounds
    ld l,(ix+4)
    ld h,(ix+5)
    ld a,(hl)
    ld (ix+20),a                ; fade_left = the release
    or a
    jr z,event_state
    ld a,2
event_state:
    ld (ix+14),a
event_done:
    ld (ix+0),e
    ld (ix+1),d
    ld a,(ix+16)
    ld (ix+17),a                ; left = length
    res 0,c
    ld l,c
    pop ix
    ret

event_silent:
    cp 4
    jr nz,event_done
    xor a                       ; the note is muted: it ends
    jr event_state

event_glide:
    set 0,c
    jr event_next

event_note:
    add a,(ix+15)               ; transpose
    ld (ix+21),a
    push de
    ld hl,(_table)
    add hl,a
    add hl,a
    ld e,(hl)
    inc hl
    ld d,(hl)
    ld (ix+12),e                ; target
    ld (ix+13),d
    ld l,(ix+4)
    ld h,(ix+5)                 ; hl = the instrument
    bit 0,c
    jr z,event_start
    ld a,(ix+14)
    or a
    jr nz,event_vibrato         ; a glide goes on from the note that sounds
event_start:
    ld (ix+10),e                ; period
    ld (ix+11),d
    push hl
    inc hl
    ld a,(hl)
    ld (ix+25),a                ; wait
    inc hl
    inc hl
    ld a,(hl)
    ld (ix+24),a                ; chord_left
    inc hl
    inc hl
    ld a,(hl)
    and 0xF0
    or (ix+28)
    call nz,event_kind
    add hl,3
    ld (ix+6),l                 ; the first step
    ld (ix+7),h
    ld a,(hl)
    ld (ix+22),a                ; ticks
    inc hl
    xor a
    ld (ix+23),a                ; chord_at
    ld (ix+19),a                ; fade
    bit 6,(hl)
    jr z,event_phase
    ld a,(ix+28)
    and 0x60
    ld a,0
    jr nz,event_phase           ; the envelope is not a fixed one
    dec a                       ; channel_step starts the envelope
event_phase:
    ld (ix+26),a
    pop hl
event_vibrato:
    ld (ix+14),1
    inc hl
    inc hl
    ld a,(hl)
    or a
    jr z,event_depth
    ld b,a
    dec b
    bsrl de,b
    inc de
    srl d
    rr e
    ld a,e
event_depth:
    ld (ix+27),a
    pop de
    jp event_done

event_kind:                     ; hl = INS_SHAPE: a note with something of kind, or after one
    ld a,(hl)
    and 0xF0
    ld (ix+28),a
    and 0x20
    jr z,event_clear
    ld (ix+29),2                ; ENV_BEGIN
event_clear:
    push hl
    call kind_clear
    pop hl
    ret

event_change:
    sub 99
    ld hl,event_table
    add hl,a
    add hl,a
    ld a,(hl)
    inc hl
    ld h,(hl)
    ld l,a
    jp (hl)
event_table:
    defw event_ins, event_volume, event_chord, event_call, event_return, event_jump, event_tempo
    defw event_env, event_env_off, event_env_slide, event_noise, event_slide, event_porta
    defw event_place, event_gate, event_arp, event_phrase, event_phrase_end, event_ticks

event_ins:
    ld a,(de)
    inc de
    ld hl,(_sp_trk_data)
    call event_find
    ld (ix+4),l
    ld (ix+5),h
    jp event_next
event_volume:
    ld a,(de)
    inc de
    ld (ix+18),a
    jp event_next
event_arp:
    ld (ix+23),0                ; chord_at
    ld l,(ix+4)
    ld h,(ix+5)
    add hl,3
    ld a,(hl)
    ld (ix+24),a                ; chord_left
event_chord:
    ld a,(de)
    inc de
    ld l,a
    ld h,a
    or a
    jr z,event_chord_set
    dec a
    ld hl,(_sp_trk_data+2)
    call event_find
    ld a,(hl)
    and 0x7F
    dec a
    cp (ix+23)
    jr nc,event_chord_set
    ld (ix+23),0                ; a glide keeps its place, unless the new chord is shorter
event_chord_set:
    ld (ix+8),l
    ld (ix+9),h
    jp event_next
event_call:
    ld hl,2
    add hl,de
    ld a,(hl)
    ld (ix+15),a
    inc hl
    ld (ix+2),l                 ; back
    ld (ix+3),h
    jr event_jump
event_phrase:
    ld hl,2
    add hl,de
    ld (ix+47),l
    ld (ix+48),h
event_jump:
    ex de,hl
    ld e,(hl)
    inc hl
    ld d,(hl)
    ld hl,_sp_trk_data
    add hl,de
    ex de,hl
    jp event_next
event_return:
    ld e,(ix+2)
    ld d,(ix+3)
    ld (ix+15),0
    jp event_next
event_phrase_end:
    ld e,(ix+47)
    ld d,(ix+48)
    jp event_next
event_ticks:
    ld a,(de)
    inc de
    ld h,a
    ld l,0
    ld (_tempo),hl
    jp event_next
event_tempo:
    ex de,hl
    ld e,(hl)
    inc hl
    ld d,(hl)
    inc hl
    ld (_tempo),de
    ex de,hl
    jp event_next

event_env:
    ld hl,(_now)
    add hl,13
    ld a,(de)
    inc de
    ld (hl),a                   ; env_shape
    inc hl
    ld a,1
    ld (hl),a                   ; env_start
    inc hl
    ld (hl),a                   ; env_on
    ld (ix+29),a                ; ENV_ON
    inc hl
    ex de,hl
    ldi                         ; env_base
    ldi
    inc bc
    inc bc
    ex de,hl
    xor a
    ld (hl),a                   ; env_slide
    inc hl
    ld (hl),a
    add hl,6
    ld (hl),a                   ; env_left
    jp event_next
event_env_off:
    ld (ix+29),0
    jp event_next
event_env_slide:
    ld hl,(_now)
    add hl,22
    ex de,hl
    ldi                         ; env_step
    ldi
    ld a,(hl)
    ldi                         ; env_ticks
    inc bc
    inc bc
    inc bc
    ld (de),a                   ; env_left
    ex de,hl
    jp event_next
event_noise:
    ld hl,(_now)
    add hl,21
    ld a,(de)
    inc de
    ld (hl),a
    jp event_next
event_porta:
    res 1,c
    set 2,c
    jr event_step
event_slide:
    res 2,c
    set 1,c
event_step:
    ex de,hl
    ld e,(hl)
    inc hl
    ld d,(hl)
    inc hl
    ld (_next_step),de
    ld a,(hl)
    inc hl
    ld (_next_ticks),a
    ex de,hl
    ld a,(ix+21)
    ld (_next_from),a
    ld hl,0
    ld a,(_next_step+1)
    rla
    jr c,event_slid             ; this glide leaves the old slide out
    ld a,(ix+14)
    or a
    jr z,event_slid             ; the last note is over, and its slide with it
    ld l,(ix+35)
    ld h,(ix+36)
event_slid:
    ld (_next_slide),hl
    jp event_next
event_place:
    set 3,c
    ld hl,_next
    jr event_two
event_gate:
    set 4,c
    ld hl,_next+2
event_two:                      ; two bytes to hl
    ex de,hl
    ldi
    ldi
    inc bc
    inc bc
    ex de,hl
    jp event_next

event_find:                     ; hl = where entry a of the offsets at sp_trk_data + hl goes
    push de
    add hl,a
    add hl,a
    ld de,_sp_trk_data
    add hl,de
    ld a,(hl)
    inc hl
    ld h,(hl)
    ld l,a
    add hl,de
    pop de
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading. It is
 * not compiled.

static uint8_t event(channel_t *c)
{
    const uint8_t *p = c->at;
    uint16_t n;
    uint8_t glide = 0;              // 1 after EV_GLIDE, and the bits of event_wait
    uint8_t b;

    for (;;) {
        b = *p++;
        if (b >= EV_LENGTH) {
            c->length = b - (EV_LENGTH - 1);
            continue;
        }
        if (b < EV_REST) {
            b += c->transpose;
            c->note = b;
            c->target = table[b];
            if (!(glide & 1) || c->state == OFF) {
                c->step = c->ins + INS_STEPS;
                c->ticks = c->step[STEP_TICKS];
                c->period = c->target;
                c->chord_at = 0;
                c->chord_left = c->ins[INS_CHORD];
                c->wait = c->ins[INS_DELAY];
                c->phase = 0;
                c->fade = 0;
                if (c->step[STEP_LEVEL] & LEVEL_ENV)
                    c->phase = 0xFF;            // channel_step starts the envelope
                b = c->ins[INS_SHAPE] & 0xF0;
                if (b | c->kind) {
                    c->kind = b;
                    c->drift = 0;
                    c->swell = c->hiss = c->sway = 0;
                    c->slide = 0;
                    c->slide_left = c->gate_left = 0;
                    if (b & (KIND_BUZZ | KIND_NOTES))
                        c->phase = 0;
                    if (b & KIND_BUZZ)
                        c->env = ENV_BEGIN;
                }
            }
            c->state = SOUNDS;
            c->depth = 0;
            b = c->ins[INS_DEPTH];
            if (b) {
                n = c->target;
                while (--b)
                    n >>= 1;
                c->depth = (uint8_t)((n + 1) >> 1);     // rounded
            }
            break;
        }
        if (b == EV_REST) {
            if (c->state == SOUNDS) {
                c->state = RELEASED;
                c->fade_left = c->ins[INS_RELEASE];
                if (!c->fade_left)
                    c->state = OFF;
            } else if (c->state == (SOUNDS | MUTED)) {
                c->state = OFF;
            }
            glide = 0;
            break;
        }
        if (b == EV_HOLD)
            break;
        switch (b) {
        case EV_GLIDE:
            glide |= 1;
            break;
        case EV_INS:
            c->ins = offset(offset(sp_trk_data) + 2 * *p++);
            break;
        case EV_VOLUME:
            c->volume = *p++;
            break;
        case EV_ARP:
            c->chord_at = 0;
            c->chord_left = c->ins[INS_CHORD];
            // and the chord:
        case EV_CHORD:
            b = *p++;
            c->chord = b ? offset(offset(sp_trk_data + 2) + 2 * (b - 1)) : 0;
            // a glide keeps its place in the chord, unless the new one is shorter
            if (b && c->chord_at >= (c->chord[0] & 0x7F))
                c->chord_at = 0;
            break;
        case EV_CALL:
            c->transpose = p[2];
            c->back = p + 3;
            p = offset(p);
            break;
        case EV_RETURN:
            p = c->back;
            c->transpose = 0;
            break;
        case EV_JUMP:
            p = offset(p);
            break;
        case EV_TEMPO:
            tempo = p[0] | ((uint16_t)p[1] << 8);
            p += 2;
            break;
        case EV_PHRASE:
            c->phrase = p + 2;
            p = offset(p);
            break;
        case EV_PHRASE_END:
            p = c->phrase;
            break;
        case EV_TICKS:
            tempo = (uint16_t)*p++ << 8;
            break;
        case EV_ENV:
            now->env_shape = p[0];
            now->env_base = p[1] | ((uint16_t)p[2] << 8);
            now->env_slide = 0;
            now->env_left = 0;
            now->env_on = 1;
            now->env_start = 1;
            c->env = ENV_ON;
            p += 3;
            break;
        case EV_ENV_OFF:
            c->env = 0;
            break;
        case EV_ENV_SLIDE:
            now->env_step = (int16_t)(p[0] | ((uint16_t)p[1] << 8));
            now->env_ticks = now->env_left = p[2];
            p += 3;
            break;
        case EV_NOISE:
            now->noise = *p++;
            break;
        case EV_SLIDE:
        case EV_PORTA:
            next_step = (int16_t)(p[0] | ((uint16_t)p[1] << 8));
            next_ticks = p[2];
            p += 3;
            glide = (glide & ~6) | (b == EV_SLIDE ? 2 : 4);
            next_from = c->note;
            next_slide = c->state == OFF || next_step < 0 ? 0 : c->slide;
            break;
        case EV_PLACE:
            next.place = *p++;
            next.chord = *p++;
            glide |= 8;
            break;
        case EV_GATE:
            next.on = *p++;
            next.off = *p++;
            glide |= 16;
            break;
        }
    }
    c->at = p;
    c->left = c->length;
    return glide & 0xFE;
}
 */

/* Does what waited for a note or a hold: the bits of what are 2 for EV_SLIDE,
 * 4 for EV_PORTA, 8 for EV_PLACE and 16 for EV_GATE. */
static void event_wait(channel_t *c, uint8_t what) __naked __z88dk_callee __preserves_regs(iyl,iyh)
{
    (void)c;
    (void)what;
__asm
    pop hl
    pop de                      ; de = c
    dec sp
    ex (sp),hl                  ; h = what; the return address goes back
    ld c,h
    push ix
    push de
    pop ix
    ld a,(ix+28)
    or a
    call z,kind_clear           ; the note had none of this until now
    bit 3,c
    jr z,wait_slide

    ld a,(_next)                ; EV_PLACE: the tick of the instrument
    inc a
    jr z,wait_chord
    dec a
    ld b,a
    ld l,(ix+4)
    ld h,(ix+5)
    add hl,5
    ld a,(ix+28)
    xor (hl)
    and 0x0F
    xor (hl)
    ld (ix+28),a                ; the kind of this instrument
    add hl,3
    ld a,b
wait_step:                      ; a = ticks to go from the start of the step at hl
    cp (hl)
    jr c,wait_here
    sub (hl)
    ld b,a
    call step_after
    ld a,b
    jr wait_step
wait_here:
    ld (ix+6),l
    ld (ix+7),h
    ld b,a
    ld a,(hl)
    sub b
    ld (ix+22),a
wait_chord:
    ld a,(_next+1)
    ld e,a
    inc a
    jr z,wait_slide
    ld l,(ix+8)
    ld h,(ix+9)
    ld a,h
    or a
    jr z,wait_slide
    ld a,(hl)
    and 0x7F
    dec a
    cp e
    jr nc,wait_chord_at
    ld e,0
wait_chord_at:
    ld (ix+23),e

wait_slide:
    ld a,c
    and 6
    jr z,wait_gate
    set 0,(ix+28)
    ld (ix+38),0                ; gate_left
    ld hl,(_next_step)
    ld a,(_next_ticks)
    ld (ix+39),a
    ld (ix+37),a                ; slide_left
    bit 2,c
    jr nz,wait_porta
    ld (ix+44),0xFF             ; NO_END
    or a
    jr nz,wait_step_put
    inc (ix+37)
    jr wait_step_put
wait_porta:
    res 7,h
    push hl
    ld a,(ix+21)
    ld (ix+44),a                ; the note where it ends
    call note_period
    push de
    ld a,(_next_from)
    call note_set
    pop hl
    or a
    sbc hl,de
    ld (ix+42),l                ; slide_goal
    ld (ix+43),h
    ld de,(_next_slide)
    ld (ix+35),e
    ld (ix+36),d
    or a
    sbc hl,de
    bit 7,h
    pop hl
    jr z,wait_step_put
    xor a
    sub l
    ld l,a
    sbc a,a
    sub h
    ld h,a
wait_step_put:
    ld (ix+40),l
    ld (ix+41),h

wait_gate:
    bit 4,c
    jr z,wait_end
    set 1,(ix+28)
    ld hl,(_next+2)
    ld (ix+45),l
    ld (ix+38),l
    ld (ix+46),h
    call slide_none
wait_end:
    pop ix
    ret

note_set:                       ; the channel has note a: also de = its period
    ld (ix+21),a
    call note_period
    ld (ix+10),e
    ld (ix+11),d
    ld (ix+12),e
    ld (ix+13),d
    ret

note_period:                    ; de = the period of note a
    ld hl,(_table)
    add hl,a
    add hl,a
    ld e,(hl)
    inc hl
    ld d,(hl)
    ret

slide_none:
    xor a
    ld (ix+35),a
    ld (ix+36),a
    ld (ix+37),a
    ret

kind_clear:                     ; drift to gate_left are 0
    push ix
    pop hl
    add hl,30
    xor a
    ld b,9
kind_clear_one:
    ld (hl),a
    inc hl
    djnz kind_clear_one
    ret

step_after:                     ; hl = the step after hl, a = its ticks
    inc hl
    bit 7,(hl)
    jr z,step_after_short
    inc hl
    inc hl
step_after_short:
    add hl,3
    ld a,(hl)
    or a
    ret nz
    inc hl
    ld a,(hl)                   ; the end of the list: go back
    or a
    jr z,step_after_far
    ld e,a
    ld d,0
    dec hl
step_after_back:
    sbc hl,de                   ; or a cleared the carry
    ld a,(hl)
    ret
step_after_far:                 ; the way back is in the next two bytes
    inc hl
    ld e,(hl)
    inc hl
    ld d,(hl)
    dec hl
    dec hl
    dec hl
    jr step_after_back
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading. It is
 * not compiled. step_after is a part of the assembly too.

static const uint8_t *step_after(const uint8_t *s)
{
    s += s[STEP_LEVEL] & LEVEL_LONG ? STEP + 2 : STEP;
    if (!s[STEP_TICKS])
        s -= s[STEP_LEVEL] ? s[STEP_LEVEL] : s[2] | ((uint16_t)s[3] << 8);
    return s;
}

static void event_wait(channel_t *c, uint8_t what)
{
    const uint8_t *s;
    uint8_t n;

    if (!c->kind) {
        c->drift = 0;
        c->swell = c->hiss = c->sway = 0;
        c->slide = 0;
        c->slide_left = c->gate_left = 0;
    }
    if (what & 8) {
        n = next.place;
        if (n != 0xFF) {
            c->kind = (c->kind & 0x0F) | (c->ins[INS_SHAPE] & 0xF0);
            s = c->ins + INS_STEPS;
            while (n >= s[STEP_TICKS]) {
                n -= s[STEP_TICKS];
                s = step_after(s);
            }
            c->step = s;
            c->ticks = s[STEP_TICKS] - n;
        }
        n = next.chord;
        if (n != 0xFF && c->chord)
            c->chord_at = n < (c->chord[0] & 0x7F) ? n : 0;
    }
    if (what & 6) {
        c->kind |= KIND_SLIDES;
        c->gate_left = 0;
        c->slide_step = next_step;
        c->slide_ticks = c->slide_left = next_ticks;
        if (what & 2) {
            c->slide_to = NO_END;
            if (!next_ticks)
                c->slide_left = 1;
        } else {
            n = c->note;
            c->slide_to = n;
            c->note = next_from;
            c->period = c->target = table[next_from];
            c->slide = next_slide;
            c->slide_goal = (int16_t)(table[n] - c->target);
            c->slide_step &= 0x7FFF;
            if ((int16_t)(c->slide_goal - next_slide) < 0)
                c->slide_step = -c->slide_step;
        }
    }
    if (what & 16) {
        c->kind |= KIND_GATED;
        c->gate_on = c->gate_left = next.on;
        c->gate_off = next.off;
        c->slide = 0;
        c->slide_left = 0;
    }
}
 */

/* One tick of a channel, n from 0 to 2 on chip h. */
static void channel_step(channel_t *c, sp_trk_chip_t *h, uint8_t n) __naked __z88dk_callee
{
    (void)c;
    (void)h;
    (void)n;
__asm
    pop hl
    pop de                      ; de = c
    pop bc                      ; bc = h
    dec sp
    ex (sp),hl                  ; h = n; the return address goes back
    ld a,h
    push ix
    push de
    pop ix
    push bc
    pop iy
    ld c,a                      ; c = n, to the end

    ld a,(ix+14)
    cp 2
    jr c,step_sounds
    jp nz,step_muted
    dec (ix+20)                 ; RELEASED
    jr nz,step_sounds
    ld e,(ix+4)
    ld d,(ix+5)
    ld a,(de)
    ld (ix+20),a
    inc (ix+19)
step_sounds:
    ld l,(ix+6)
    ld h,(ix+7)                 ; hl = the step
    ld a,(ix+22)
    or a
    jr nz,step_goes_on
    call step_after
    ld (ix+6),l
    ld (ix+7),h
step_goes_on:
    dec a
    ld (ix+22),a

    inc hl
    ld b,(hl)                   ; b = STEP_LEVEL
    ld a,(ix+28)
    or a
    jp nz,step_kind
    ld a,(_quiet)
    add a,(ix+18)
    add a,(ix+19)
    ld e,a
    ld a,b
    and 15
    sub e
    jr z,step_silent
    jr nc,step_volume
step_silent:
    ld a,(ix+19)
    or a
    jr z,step_volume
    xor a
    ld (ix+14),a                ; a released note has ended
step_volume:
    ld e,a                      ; e = the volume, with bit 7 for a channel with a kind
step_pitch:
    inc hl
    push hl
    ld d,(hl)                   ; d = STEP_PITCH
    ld l,(ix+8)
    ld h,(ix+9)
    ld a,h
    or a
    jr z,step_no_chord
    ld a,(ix+23)
    inc a
    push hl
    add hl,a
    ld a,(hl)
    pop hl
    add a,(ix+21)
    add a,d
    ld d,a
    dec (ix+24)
    jr nz,step_period
    ld a,(ix+23)
    inc a
    xor (hl)
    jr z,step_chord_at          ; the end: back to the first note
    cp 0x80
    jp z,step_chord_loop
    xor (hl)
step_chord_at:
    ld (ix+23),a
    ld l,(ix+4)
    ld h,(ix+5)
    inc hl
    inc hl
    inc hl
    ld a,(hl)
    ld (ix+24),a
    jr step_period
step_no_chord:
    ld a,d
    or a
    jr z,step_glide
    add a,(ix+21)
    ld d,a
step_period:
    ld a,d
    ld hl,(_table)
    add hl,a
    add hl,a
    ld a,(hl)
    inc hl
    ld h,(hl)
    ld l,a
    jr step_detune
step_glide:
    push de
    ld e,(ix+10)
    ld d,(ix+11)
    ld l,(ix+12)
    ld h,(ix+13)
    sbc hl,de                   ; or a cleared the carry
    jr z,step_there
    ld a,h
    or a
    jr z,step_up
    inc a
    jr nz,step_quarter
    ld a,l
    cp 0xFD
    jr nc,step_near
    jr step_quarter
step_up:
    ld a,l
    cp 4
    jr c,step_near
step_quarter:
    sra h
    rr l
    sra h
    rr l
step_near:
    add hl,de
    ld (ix+10),l
    ld (ix+11),h
    jr step_glided
step_there:
    ex de,hl
step_glided:
    pop de

step_detune:                    ; hl = the period
    push hl
    ld l,(ix+4)
    ld h,(ix+5)
    add hl,4
    ld a,(hl)
    pop hl
    add hl,a

    bit 7,e
    jp nz,kind_period
    bit 6,b
    jr z,step_wait
    call step_envelope
    jr step_put
step_wait:
    ld a,(ix+25)
    or a
    jr z,step_vibrato
    dec (ix+25)
    jr step_put
step_chord_loop:                ; back to the note that follows the notes
    push hl
    ld a,(hl)
    and 0x7F
    inc a
    add hl,a
    ld a,(hl)
    pop hl
    jp step_chord_at
step_muted:
    ld a,(ix+38)                ; gate_left
    or a
    jp z,step_end
    dec a
    ld (ix+38),a
    jp nz,step_end
    res 2,(ix+14)
    ld a,(ix+45)
    ld (ix+38),a
    jp step_end
step_vibrato:
    ld a,(ix+27)
    or a
    call nz,step_wave

step_put:                       ; hl = the period, e = the volume, b = STEP_LEVEL
    push de
    ex de,hl
    push iy
    pop hl
    ld a,c
    add a,a
    add hl,a
    ld (hl),e
    inc hl
    ld (hl),d
    pop de
    ld a,7
    sub c
    add hl,a                    ; from the high byte of the period to the volume
    ld (hl),e
    pop hl
    ld a,b
    and 0x30
    jr z,step_end
    ld a,c
    inc a
    cp 3
    jr nz,step_bit
    inc a
step_bit:                       ; 1, 2 or 4, the tone bit of the channel
    ld d,a
    bit 4,b
    jr z,step_noise
    or (iy+7)
    ld (iy+7),a
step_noise:
    bit 5,b
    jr z,step_end
    inc hl
    ld a,(hl)
    add a,(iy+21)
    ld (iy+6),a
    ld a,d
    add a,a
    add a,a
    add a,a
    cpl
    and (iy+7)
    ld (iy+7),a
step_end:
    pop ix
    ret

step_wave:                      ; the vibrato of depth a: 0, 1, 2, 1, 0, -1, -2, -1 times it
    push de
    ld d,0
    ld e,a
    ld a,(ix+26)
    inc (ix+26)
    bit 0,a
    jr nz,step_wave_add
    bit 1,a
    jr z,step_wave_end
    sla e
    rl d
step_wave_add:
    and 4
    jr nz,step_wave_down
    add hl,de
    jr step_wave_end
step_wave_down:
    sbc hl,de
step_wave_end:
    pop de
    ret

step_envelope:                  ; a fade has to reach these notes too, so they use their own volume then
    ld a,(_quiet)
    or a
    jr nz,step_envelope_start
    or e
    jr z,step_envelope_start
    ld e,16
step_envelope_start:
    ld a,(ix+26)
    inc a
    ret nz
    ld (ix+26),a
    ld (iy+15),a                ; env_on
    push hl
    call ins_shape
    ld (iy+13),a
    inc hl
    ld a,(hl)
    ld (iy+11),a
    inc hl
    ld a,(hl)
    ld (iy+12),a
    ld (iy+14),1
    pop hl
    ret

ins_shape:                      ; hl = INS_SHAPE of the instrument, a = the shape
    ld l,(ix+4)
    ld h,(ix+5)
    add hl,5
    ld a,(hl)
    and 15
    ret

step_kind:                      ; a channel with a kind: the volume. a = kind, hl = STEP_LEVEL
    push hl
    ld de,0
    add a,a
    ld a,b
    jr nc,kind_fraction         ; not KIND_MOVES
    rla
    jr nc,kind_move
    add hl,3
    ld e,(hl)
    inc hl
    ld d,(hl)
kind_move:
    ld a,(ix+32)                ; swell
    bit 6,d
    jr z,kind_down
    cp 15
    jr z,kind_down
    inc a
kind_down:
    bit 7,d
    jr z,kind_swell
    cp -15
    jr z,kind_swell
    dec a
kind_swell:
    ld (ix+32),a
    ld l,a
    ld a,b
    and 15
    add a,l
    jp p,kind_top
    xor a
kind_top:
    cp 16
    jr c,kind_fraction
    ld a,15
kind_fraction:                  ; de = the MOVE number
    ld (_move),de
    and 15
    ld e,a
    ld a,(_quiet)
    add a,(ix+19)
    ld l,a                      ; l = what comes off
    bit 4,(ix+28)
    jr z,kind_steps
    ld a,15
    sub (ix+18)
    ld d,a
    mul d,e
    ld d,17
    mul d,e
    add de,136
    ld a,d
    jr kind_cut
kind_steps:
    add a,(ix+18)
    ld l,a
    ld a,e
kind_cut:
    sub l
    jr z,kind_silent
    jr nc,kind_volume
kind_silent:
    ld a,(ix+19)
    or a
    jr z,kind_volume
    xor a
    ld (ix+14),a                ; a released note has ended
kind_volume:
    or 0x80
    ld e,a
    pop hl
    jp step_pitch

kind_period:                    ; hl = the period, e = the volume with bit 7
    res 7,e
    push de
    ld e,(ix+35)                ; slide
    ld d,(ix+36)
    add hl,de
    bit 7,(ix+28)
    jr z,kind_period_end
    ld de,(_move)
    add hl,de
    ld a,l
    add a,(ix+30)               ; drift
    ld l,a
    ld a,h
    adc a,(ix+31)
    ld h,a
    bit 4,d
    jr z,kind_period_end
    ld a,e
    add a,(ix+30)
    ld (ix+30),a
    ld a,d
    adc a,(ix+31)
    ld (ix+31),a
kind_period_end:
    pop de

    bit 6,b
    jr z,kind_wait
    ld a,(ix+28)
    and 0x60
    jr nz,kind_envelope
    call step_envelope
    jr kind_mask
kind_envelope:
    ld a,(_quiet)
    or a
    jr nz,kind_begin
    bit 6,(ix+28)
    jr z,kind_loud
    ld a,(ix+29)
    and 1
    jr z,kind_begin
    jr kind_sounds
kind_loud:
    or e
    jr z,kind_begin
kind_sounds:
    ld e,16
kind_begin:
    bit 1,(ix+29)
    jr z,kind_wait
    push hl
    call ins_shape
    pop hl
    ld (iy+13),a
    xor a
    ld (ix+29),a
    ld (iy+18),a                ; env_slide
    ld (iy+19),a
    ld (iy+25),a                ; env_left
    inc a
    ld (iy+14),a                ; env_start
    ld (iy+15),a                ; env_on
kind_wait:
    ld a,(ix+25)
    or a
    jr z,kind_vibrato
    dec (ix+25)
    jr kind_mask
kind_vibrato:
    ld a,(ix+27)
    or a
    call nz,step_wave
kind_mask:
    ld a,h
    and 15
    ld h,a

    bit 6,b
    jr z,kind_moves
    bit 5,(ix+28)
    jr z,kind_moves
    push de                     ; the envelope follows the note
    push bc
    push hl
    ex de,hl                    ; de = the period
    call ins_shape
    bit 5,(hl)
    jr z,kind_buzzed            ; EV_INS has another one for the next note
    inc hl
    ld c,(hl)                   ; the multiplier
    inc hl
    ld b,(hl)                   ; the shift
    dec b
    ld l,e
    ld e,c
    mul d,e
    ex de,hl                    ; hl = its high byte times c, e = its low byte
    ld d,c
    mul d,e
    ld a,d
    add hl,a
    ex de,hl
    bsrl de,b
    inc de
    srl d
    rr e
    ld (iy+16),e                ; env_base
    ld (iy+17),d
kind_buzzed:
    pop hl
    pop bc
    pop de
kind_moves:
    bit 7,(ix+28)
    jr z,kind_slide
    ex (sp),hl                  ; hl = STEP_PITCH
    inc hl
    ld a,(_move+1)
    ld d,a
    ld a,(hl)
    bit 5,b
    jr z,kind_sway
    add a,(ix+33)               ; hiss
    bit 5,d
    jr z,kind_hiss
    ld (ix+33),a
kind_hiss:
    ld hl,_hiss_now
    ld (hl),a
    jr kind_moved
kind_sway:
    add a,(ix+34)
    bit 5,d
    jr z,kind_sways
    ld (ix+34),a
kind_sways:
    add a,(iy+20)
    ld (iy+20),a                ; env_add
kind_moved:
    dec hl
    ex (sp),hl

kind_slide:
    ld a,(ix+37)                ; slide_left
    or a
    jr z,kind_gate
    dec a
    ld (ix+37),a
    jr nz,kind_gate
    push de
    push hl
    ld a,(ix+39)
    ld (ix+37),a
    ld l,(ix+35)
    ld h,(ix+36)
    ld e,(ix+40)
    ld d,(ix+41)
    add hl,de
    ld (ix+35),l
    ld (ix+36),h
    ld a,(ix+44)
    inc a
    jr z,kind_slid              ; NO_END
    ld a,d                      ; the way of the step
    ld e,(ix+42)
    ld d,(ix+43)
    or a
    sbc hl,de
    jr z,kind_there
    xor h
    jp m,kind_slid
kind_there:
    ld a,(ix+44)
    call note_set
    call slide_none
kind_slid:
    pop hl
    pop de
kind_gate:
    ld a,(ix+38)                ; gate_left
    or a
    jp z,step_put
    dec a
    ld (ix+38),a
    jp nz,step_put
    set 2,(ix+14)
    ld a,(ix+46)
    ld (ix+38),a
    jp step_put
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading. It is
 * not compiled.

static void channel_step(channel_t *c, sp_trk_chip_t *h, uint8_t n)
{
    static const uint8_t tone_off[3] = { 0x01, 0x02, 0x04 };
    static const uint8_t noise_on[3] = { 0xF7, 0xEF, 0xDF };
    const uint8_t *s;
    uint8_t kind = c->kind;
    uint8_t level, cut, v, b;
    uint16_t p;
    int16_t d;

    if (c->state & MUTED) {
        if (c->gate_left && !--c->gate_left) {
            c->state &= ~MUTED;
            c->gate_left = c->gate_on;
        }
        return;
    }
    s = c->step;
    if (!c->ticks) {
        s = step_after(s);
        c->step = s;
        c->ticks = s[STEP_TICKS];
    }
    --c->ticks;

    if (c->state == RELEASED && !--c->fade_left) {
        c->fade_left = c->ins[INS_RELEASE];
        ++c->fade;
    }
    level = s[STEP_LEVEL];
    v = level & 15;
    cut = c->volume + c->fade + quiet;
    move = 0;
    if (level & LEVEL_LONG)
        move = s[STEP_MOVE] | ((uint16_t)s[STEP_MOVE + 1] << 8);
    if (kind & KIND_MOVES) {
        if ((move & MOVE_UP) && c->swell < 15)
            ++c->swell;
        if ((move & MOVE_DOWN) && c->swell > -15)
            --c->swell;
        v += c->swell;
        if (v & 0x80)
            v = 0;
        else if (v > 15)
            v = 15;
    }
    if (kind & KIND_SCALE) {
        v = (uint8_t)((v * (15 - c->volume) * 17 + 136) >> 8);
        cut -= c->volume;
    }
    if (v > cut) {
        v -= cut;
    } else {
        v = 0;
        if (c->fade)
            c->state = OFF;
    }

    b = s[STEP_PITCH];
    if (c->chord) {
        b += c->note + c->chord[1 + c->chord_at];
        p = table[b];
        if (!--c->chord_left) {
            c->chord_left = c->ins[INS_CHORD];
            b = c->chord[0];
            if (++c->chord_at == (b & 0x7F))
                c->chord_at = b & 0x80 ? c->chord[1 + (b & 0x7F)] : 0;
        }
    } else if (b) {
        b += c->note;
        p = table[b];
    } else {
        p = c->period;
        if (p != c->target) {
            d = (int16_t)(c->target - p);
            if (d > 3 || d < -3)
                d >>= 2;
            p += d;
            c->period = p;
        }
    }
    p += c->ins[INS_DETUNE];
    if (kind)
        p += c->slide;
    if (kind & KIND_MOVES) {
        p += c->drift + move;
        if (move & MOVE_PERIOD)
            c->drift += move;               // only bits 0 to 11 count
    }

    if (level & LEVEL_ENV) {
        // A fade has to reach these notes too, so they use their own volume then.
        if (!quiet && (kind & KIND_NOTES ? c->env & ENV_ON : v))
            v = 16;
        if (kind & (KIND_BUZZ | KIND_NOTES)) {
            if (c->env & ENV_BEGIN) {
                c->env = 0;
                h->env_shape = c->ins[INS_SHAPE] & 15;
                h->env_start = 1;
                h->env_on = 1;
                h->env_slide = 0;
                h->env_left = 0;
            }
        } else if (c->phase == 0xFF) {
            c->phase = 0;
            h->env_low = c->ins[INS_ENV_LOW];
            h->env_high = c->ins[INS_ENV_HIGH];
            h->env_shape = c->ins[INS_SHAPE] & 15;
            h->env_start = 1;
            h->env_on = 0;
        }
    }
    if (!(level & LEVEL_ENV) || (kind & (KIND_BUZZ | KIND_NOTES))) {
        if (c->wait) {
            --c->wait;
        } else if (c->depth) {
            // 0, 1, 2, 1, 0, -1, -2, -1 times the depth
            b = c->phase++;
            if (b & 3) {
                d = c->depth;
                if (!(b & 1))
                    d += d;
                if (b & 4)
                    p -= d;
                else
                    p += d;
            }
        }
    }
    if (kind)
        p &= 0xFFF;
    if ((kind & KIND_BUZZ) && (level & LEVEL_ENV) && (c->ins[INS_SHAPE] & KIND_BUZZ)) {
        b = c->ins[INS_BUZZ];
        d = (int16_t)((p >> 8) * b + (((p & 0xFF) * b) >> 8));
        h->env_base = ((d >> (c->ins[INS_SHIFT] - 1)) + 1) >> 1;
    }

    b = s[STEP_NOISE];
    if (kind & KIND_MOVES) {
        if (level & LEVEL_NOISE) {
            b += c->hiss;
            if (move & MOVE_OTHER)
                c->hiss = b;
            hiss_now = b;
        } else {
            b += c->sway;
            if (move & MOVE_OTHER)
                c->sway = b;
            h->env_add += b;
        }
    }
    if (level & LEVEL_NO_TONE)
        h->reg[7] |= tone_off[n];
    if (level & LEVEL_NOISE) {
        h->reg[7] &= noise_on[n];
        h->reg[6] = b + h->noise;
    }
    h->reg[8 + n] = v;
    n <<= 1;
    h->reg[n] = (uint8_t)p;
    h->reg[n + 1] = (uint8_t)(p >> 8);

    if (!kind)
        return;                             // slide_left and gate_left can be from another tune
    if (c->slide_left && !--c->slide_left) {
        c->slide_left = c->slide_ticks;
        c->slide += c->slide_step;
        if (c->slide_to != NO_END) {
            d = c->slide - c->slide_goal;
            if (!d || (d < 0) == (c->slide_step < 0)) {
                c->note = c->slide_to;
                c->period = c->target = table[c->note];
                c->slide = 0;
                c->slide_left = 0;
            }
        }
    }
    if (c->gate_left && !--c->gate_left) {
        c->state |= MUTED;
        c->gate_left = c->gate_off;
    }
}
 */

/* Moves the envelope of a chip, after its channels. */
static void envelope_step(sp_trk_chip_t *h) __naked __z88dk_fastcall __preserves_regs(iyl,iyh)
{
    (void)h;
__asm
    push ix
    push hl
    pop ix
    ld c,(ix+18)                ; env_slide
    ld b,(ix+19)
    ld a,(ix+20)                ; env_add
    ld l,a
    rla
    sbc a,a
    ld h,a
    add hl,bc
    ld e,(ix+16)                ; env_base
    ld d,(ix+17)
    add hl,de
    ld (ix+11),l
    ld (ix+12),h
    ld a,(ix+14)
    or a
    jr nz,envelope_slide
    ld (ix+14),2                ; only the period
envelope_slide:
    ld a,(ix+25)
    or a
    jr z,envelope_end
    dec a
    ld (ix+25),a
    jr nz,envelope_end
    ld a,(ix+24)
    ld (ix+25),a
    ld l,(ix+22)                ; env_step
    ld h,(ix+23)
    add hl,bc
    ld (ix+18),l
    ld (ix+19),h
envelope_end:
    pop ix
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading. It is
 * not compiled.

static void envelope_step(sp_trk_chip_t *h)
{
    uint16_t p = h->env_base + h->env_slide + h->env_add;

    h->env_low = (uint8_t)p;
    h->env_high = (uint8_t)(p >> 8);
    if (!h->env_start)
        h->env_start = 2;
    if (h->env_left && !--h->env_left) {
        h->env_left = h->env_ticks;
        h->env_slide += h->env_step;
    }
}
 */

/* Moves the tune on by one tick. */
static void step(void)
{
    uint8_t want = sp_trk_tune;
    channel_t *c;
    sp_trk_chip_t *h;
    uint8_t i, n, row;

    if (want != sp_trk_playing) {
        /* The old tune fades out, a level every second tick. */
        if (sp_trk_playing) {
            if (++fade_tick & 1)
                ++quiet;
            if (quiet == 15) {
                sp_trk_playing = 0;
                sp_trk_chips = 0;
            }
        } else {
            start(want);
        }
    } else if (quiet) {
        --quiet;
    }

    n = (uint8_t)(SP_TRK_CHIPS - sp_trk_chips);           /* the first chip of the tune */
    for (i = 0, h = sp_trk_chip; i < SP_TRK_CHIPS; ++i, ++h) {
        if (i < n)
            for (row = 0; row < 7; ++row)
                h->reg[row] = 0;            /* the effects start from the same chip every time */
        h->reg[7] = 0x38;
        h->reg[8] = h->reg[9] = h->reg[10] = 0;
    }
    if (!sp_trk_playing)
        return;

    ++sp_trk_ticks;
    row = 0;
    clock += 256;
    if (clock >= tempo) {
        clock -= tempo;
        row = 1;
    }
    c = &channel[n + n + n];
    for (h = &sp_trk_chip[n]; h != &sp_trk_chip[SP_TRK_CHIPS]; ++h) {
        now = h;
        h->env_add = 0;
        for (n = 0; n < 3; ++n, ++c) {
            if (row && !--c->left) {
                i = event(c);
                if (i)
                    event_wait(c, i);
            }
            if (c->state)
                channel_step(c, h, n);
        }
        if (h->env_on)
            envelope_step(h);
    }
}

/* Chooses chip n and writes its registers. env_start is 0 for the next tick. */
static void chip_write(uint8_t n) __naked __z88dk_fastcall __preserves_regs(iyl,iyh)
{
    (void)n;
__asm
    ld a,0xFF
    sub l
    ld bc,0xFFFD
    out (c),a                   ; the chip
    ld e,l
    ld d,26                     ; the size of sp_trk_chip_t
    mul d,e
    ld hl,_sp_trk_chip
    add hl,de
    push hl
    ld de,0x000B                ; register 0, 11 to write
    call chip_write_some
    ex (sp),hl
    ld a,14
    add hl,a
    ld a,(hl)
    ld (hl),0
    pop hl
    or a
    ret z                       ; env_start
    ld e,3
    dec a
    jr z,chip_write_some
    dec e                       ; registers 11 and 12 only
chip_write_some:
    ld b,0xFF
    out (c),d
    ld b,0xBF
    ld a,(hl)
    out (c),a
    inc hl
    inc d
    dec e
    jr nz,chip_write_some
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading. It is
 * not compiled.

static void chip_write(uint8_t n)
{
    sp_trk_chip_t *h = &sp_trk_chip[n];
    const uint8_t *r = h->reg;
    uint8_t i;

    IO_FFFD = (uint8_t)(0xFF - n);
    for (i = 0; i < 11; ++i, ++r) {
        IO_FFFD = i;
        IO_BFFD = *r;
    }
    if (h->env_start) {
        IO_FFFD = 11;
        IO_BFFD = h->env_low;
        IO_FFFD = 12;
        IO_BFFD = h->env_high;
        if (h->env_start == 1) {
            IO_FFFD = 13;
            IO_BFFD = h->env_shape;
        }
        h->env_start = 0;
    }
}
 */

void *sp_trk_tick(void)
{
    step();
    if (sp_trk_fx)
        sp_trk_fx();
    chip_write(0);
    chip_write(1);
    chip_write(2);
    return 0;
}
