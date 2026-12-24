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
#define EV_LENGTH  128

/* An instrument: a head, then its steps of STEP bytes. */
#define INS_RELEASE 0           /* ticks for each volume level after a rest */
#define INS_DELAY   1           /* ticks before the vibrato */
#define INS_DEPTH   2           /* the vibrato is period >> depth; 0 is none */
#define INS_CHORD   3           /* ticks for each note of a chord */
#define INS_DETUNE  4           /* added to the period */
#define INS_SHAPE   5           /* the envelope: shape, period */
#define INS_ENV_LOW 6
#define INS_ENV_HIGH 7
#define INS_STEPS   8

#define STEP        4
#define STEP_TICKS  0           /* 0 ends the list: go back STEP_LEVEL bytes */
#define STEP_LEVEL  1           /* volume and the bits below */
#define STEP_PITCH  2           /* semitones added to the note */
#define STEP_NOISE  3
#define LEVEL_NO_TONE 0x10
#define LEVEL_NOISE   0x20
#define LEVEL_ENV     0x40

#define OFF      0
#define SOUNDS   1
#define RELEASED 2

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
static uint16_t tempo;
static uint16_t clock;
static uint8_t quiet;           /* levels that a fade takes off every channel */
static uint8_t fade_tick;

static const uint8_t *offset(const uint8_t *p)
{
    return sp_trk_data + (p[0] | ((uint16_t)p[1] << 8));
}

/* sp_trk_data starts with the offsets of: the instruments, the chords, tunes. */
static void start(uint8_t tune)
{
    const uint8_t *p = offset(sp_trk_data + 2 + 2 * tune);
    channel_t *c = channel;
    uint8_t i;

    sp_trk_chips = *p++;
    for (i = 0; i < SP_TRK_CHIPS * 3; ++i, ++c) {
        c->at = offset(p);
        p += 2;
        c->state = OFF;
        c->left = 1;
        c->length = 1;
        c->transpose = 0;
        c->chord = 0;
        c->volume = 0;
    }
    clock = 0;
    tempo = 256;
    quiet = 0;
    sp_trk_playing = tune;
    sp_trk_ticks = 0;
}

/* The two routines that run for each channel are in assembly. The numbers in
 * it are the places in channel_t (IX), sp_trk_chip_t (IY) and an instrument.
 * The C under each does the same, and the two must stay the same. */

/* Reads events up to the next note, rest or hold. */
static void event(channel_t *c) __naked __z88dk_fastcall __preserves_regs(iyl,iyh)
{
    (void)c;
__asm
    push ix
    push hl
    pop ix
    ld e,(ix+0)
    ld d,(ix+1)                 ; de = the next event
    ld c,0                      ; c = 1 after EV_GLIDE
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
    ld a,(ix+14)                ; EV_REST
    dec a
    jr nz,event_done            ; no note sounds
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
    pop ix
    ret

event_glide:
    ld c,1
    jr event_next

event_note:
    add a,(ix+15)               ; transpose
    ld (ix+21),a
    push de
    ld hl,_periods
    add hl,a
    add hl,a
    ld e,(hl)
    inc hl
    ld d,(hl)
    ld (ix+12),e                ; target
    ld (ix+13),d
    ld l,(ix+4)
    ld h,(ix+5)                 ; hl = the instrument
    ld a,c
    or a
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
    ld a,5
    add hl,a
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
event_tempo:
    ex de,hl
    ld e,(hl)
    inc hl
    ld d,(hl)
    inc hl
    ld (_tempo),de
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

static void event(channel_t *c)
{
    const uint8_t *p = c->at;
    uint16_t n;
    uint8_t glide = 0;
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
            c->target = periods[b];
            if (!glide || c->state == OFF) {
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
            }
            break;
        }
        if (b == EV_HOLD)
            break;
        switch (b) {
        case EV_GLIDE:
            glide = 1;
            break;
        case EV_INS:
            c->ins = offset(offset(sp_trk_data) + 2 * *p++);
            break;
        case EV_VOLUME:
            c->volume = *p++;
            break;
        case EV_CHORD:
            b = *p++;
            c->chord = b ? offset(offset(sp_trk_data + 2) + 2 * (b - 1)) : 0;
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
        }
    }
    c->at = p;
    c->left = c->length;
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

    ld l,(ix+6)
    ld h,(ix+7)                 ; hl = the step
    ld a,(ix+22)
    or a
    jr nz,step_goes_on
    add hl,4
    ld a,(hl)
    or a
    jr nz,step_new
    inc hl
    ld e,(hl)                   ; the end of the list: go back
    dec hl
    ld d,a
    sbc hl,de
    ld a,(hl)
step_new:
    ld (ix+6),l
    ld (ix+7),h
step_goes_on:
    dec a
    ld (ix+22),a

    ld a,(ix+14)
    cp 2
    jr nz,step_level
    dec (ix+20)
    jr nz,step_level
    ld e,(ix+4)
    ld d,(ix+5)
    ld a,(de)
    ld (ix+20),a
    inc (ix+19)
step_level:
    inc hl
    ld b,(hl)                   ; b = STEP_LEVEL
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
    ld e,a                      ; e = the volume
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
    cp (hl)
    jr nz,step_chord_at
    xor a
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
    ld hl,_periods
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

    bit 6,b
    jr nz,step_envelope
    ld a,(ix+25)
    or a
    jr z,step_vibrato
    dec (ix+25)
    jr step_put
step_vibrato:                   ; 0, 1, 2, 1, 0, -1, -2, -1 times the depth
    ld a,(ix+27)
    or a
    jr z,step_put
    push de
    ld e,a
    ld a,(ix+26)
    inc (ix+26)
    bit 0,a
    jr nz,step_vibrato_add
    bit 1,a
    jr z,step_vibrato_end
    sla e
step_vibrato_add:
    ld d,0
    and 4
    jr nz,step_vibrato_down
    add hl,de
    jr step_vibrato_end
step_vibrato_down:
    sbc hl,de
step_vibrato_end:
    pop de
    jr step_put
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
    jr nz,step_put
    ld (ix+26),a
    push hl
    ld l,(ix+4)
    ld h,(ix+5)
    add hl,5
    ld a,(hl)
    ld (iy+13),a
    inc hl
    ld a,(hl)
    ld (iy+11),a
    inc hl
    ld a,(hl)
    ld (iy+12),a
    ld (iy+14),1
    pop hl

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
    push iy
    pop hl
    ld a,c
    add a,8
    add hl,a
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
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading. It is
 * not compiled.

static void channel_step(channel_t *c, sp_trk_chip_t *h, uint8_t n)
{
    static const uint8_t tone_off[3] = { 0x01, 0x02, 0x04 };
    static const uint8_t noise_on[3] = { 0xF7, 0xEF, 0xDF };
    const uint8_t *s;
    uint8_t level, cut, v, b;
    uint16_t p;
    int16_t d;

    s = c->step;
    if (!c->ticks) {
        s += STEP;
        if (!s[STEP_TICKS])
            s -= s[STEP_LEVEL];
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
        p = periods[b];
        if (!--c->chord_left) {
            c->chord_left = c->ins[INS_CHORD];
            if (++c->chord_at == c->chord[0])
                c->chord_at = 0;
        }
    } else if (b) {
        b += c->note;
        p = periods[b];
    } else {
        p = c->period;
        if (p != c->target) {
            d = c->target - p;
            if (d > 3 || d < -3)
                d >>= 2;
            p += d;
            c->period = p;
        }
    }
    p += c->ins[INS_DETUNE];

    if (level & LEVEL_ENV) {
        // A fade has to reach these notes too, so they use their own volume then.
        if (!quiet && v)
            v = 16;
        if (c->phase == 0xFF) {
            c->phase = 0;
            h->env_low = c->ins[INS_ENV_LOW];
            h->env_high = c->ins[INS_ENV_HIGH];
            h->env_shape = c->ins[INS_SHAPE];
            h->env_start = 1;
        }
    } else if (c->wait) {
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

    if (level & LEVEL_NO_TONE)
        h->reg[7] |= tone_off[n];
    if (level & LEVEL_NOISE) {
        h->reg[7] &= noise_on[n];
        h->reg[6] = s[STEP_NOISE];
    }
    h->reg[8 + n] = v;
    n <<= 1;
    h->reg[n] = (uint8_t)p;
    h->reg[n + 1] = (uint8_t)(p >> 8);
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
        h->env_start = 0;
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
    for (h = &sp_trk_chip[n]; h != &sp_trk_chip[SP_TRK_CHIPS]; ++h)
        for (n = 0; n < 3; ++n, ++c) {
            if (row && !--c->left)
                event(c);
            if (c->state)
                channel_step(c, h, n);
        }
}

/* Chooses chip n and writes its registers. */
static void chip_write(uint8_t n) __naked __z88dk_fastcall __preserves_regs(iyl,iyh)
{
    (void)n;
__asm
    ld a,0xFF
    sub l
    ld bc,0xFFFD
    out (c),a                   ; the chip
    ld e,l
    ld d,15                     ; the size of sp_trk_chip_t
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
    pop hl
    or a
    ret z                       ; env_start
    ld e,3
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
    const sp_trk_chip_t *h = &sp_trk_chip[n];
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
        IO_FFFD = 13;
        IO_BFFD = h->env_shape;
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
