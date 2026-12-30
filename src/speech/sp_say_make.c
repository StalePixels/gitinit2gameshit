#include <string.h>
#include <arch/zxn.h>
#include "mem/mem.h"
#include "speech/speech.h"
#include "speech/sp_say_tables.h"

#define STEP          39                /* samples in a step */
#define WAVES         ((uint8_t)(SP_SAY_MMU_SLOT << 5))     /* the high byte of the slots' address */
#define NOISE         2048              /* samples of a noise */

/* ---- the inner loops ---- */

static uint8_t wave[4];                 /* the high byte of each wave */
static uint8_t loud[4];
static uint8_t wave_at;                 /* the next sample of all four */
static uint8_t turned;                  /* 1: the other way up */
static int8_t *to;
static uint8_t many;                    /* samples, 1 to 255 */
static uint16_t level;                  /* takes the 127 of silence away, and rounds */

/* Writes many samples: the first wave less the second, and the third less the fourth. */
static void waves_mix(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld hl,_wave
    ld a,(hl)
    ld (mix_wave_1+1),a
    inc hl
    ld a,(hl)
    ld (mix_wave_2+1),a
    inc hl
    ld a,(hl)
    ld (mix_wave_3+1),a
    inc hl
    ld a,(hl)
    ld (mix_wave_4+1),a
    ld hl,_loud
    ld a,(hl)
    ld (mix_loud_1+1),a
    inc hl
    ld a,(hl)
    ld (mix_loud_2+1),a
    inc hl
    ld a,(hl)
    ld (mix_loud_3+1),a
    inc hl
    ld a,(hl)
    ld (mix_loud_4+1),a
    ld hl,(_level)
    ld (mix_level+1),hl
    ld a,(_turned)
    or a,a
    ld hl,0                     ; two nops
    jr z,mix_way
    ld hl,0x44ED                ; neg
mix_way:
    ld (mix_turn),hl
    ld a,(_wave_at)
    ld c,a
    exx
    ld hl,(_to)
    ld a,(_many)
    ld b,a
    exx
mix_wave_1:
    ld b,0
    ld a,(bc)
    ld e,a
mix_loud_1:
    ld d,0
    mul d,e
    ex de,hl
mix_wave_2:
    ld b,0
    ld a,(bc)
    ld e,a
mix_loud_2:
    ld d,0
    mul d,e
    or a,a
    sbc hl,de
mix_wave_3:
    ld b,0
    ld a,(bc)
    ld e,a
mix_loud_3:
    ld d,0
    mul d,e
    add hl,de
mix_wave_4:
    ld b,0
    ld a,(bc)
    ld e,a
mix_loud_4:
    ld d,0
    mul d,e
    or a,a
    sbc hl,de
mix_level:
    ld de,0
    add hl,de
    ld a,h
mix_turn:
    nop
    nop
    inc c
    exx
    ld (hl),a
    inc hl
    dec b
    exx
    jr nz,mix_wave_1
    ld a,c
    ld (_wave_at),a
    ret
__endasm;
}
/* The same in C, for reference: not compiled.

static void waves_mix(void)
{
    uint8_t n;
    uint16_t sum;
    int8_t v;

    for (n = 0; n != many; ++n, ++wave_at) {
        sum = (uint16_t)*SP_PTR((uint16_t)wave[0] << 8 | wave_at) * loud[0];
        sum -= (uint16_t)*SP_PTR((uint16_t)wave[1] << 8 | wave_at) * loud[1];
        sum += (uint16_t)*SP_PTR((uint16_t)wave[2] << 8 | wave_at) * loud[2];
        sum -= (uint16_t)*SP_PTR((uint16_t)wave[3] << 8 | wave_at) * loud[3];
        sum += level;
        v = (int8_t)(uint8_t)(sum >> 8);
        to[n] = turned ? -v : v;
    }
}
*/

static const uint8_t *hiss;             /* the next sample of the noise */
static uint8_t hiss_loud;

/* Adds many samples of the noise. They do not go over the end of its table. */
static void noise_mix(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld a,(_hiss_loud)
    ld (hiss_loud_1+1),a
    ld d,a
    ld e,127
    mul d,e
    ld a,d
    ld (hiss_level+1),a
    ld hl,(_to)
    ld bc,(_hiss)
    exx
    ld a,(_many)
    ld b,a
    exx
hiss_next:
    ld a,(bc)
    inc bc
    ld e,a
hiss_loud_1:
    ld d,0
    mul d,e
    ld a,d
hiss_level:
    sub a,0
    add a,(hl)
    ld (hl),a
    inc hl
    exx
    dec b
    exx
    jr nz,hiss_next
    ld (_hiss),bc
    ret
__endasm;
}
/* The same in C, for reference: not compiled.

static void noise_mix(void)
{
    uint8_t n, silence = (uint8_t)((uint16_t)hiss_loud * 127 >> 8);

    for (n = 0; n != many; ++n)
        to[n] += (int8_t)((uint8_t)((uint16_t)*hiss++ * hiss_loud >> 8) - silence);
}
*/

/* ---- a pulse ---- */

static sp_say_segment_t *seg, *last;    /* now, and the last of the text */
static uint8_t step, step_left;         /* of the segment, and the samples left of the step */
static uint16_t steps_gone;             /* of the text */
static uint8_t pulse_left;              /* samples to the next pulse */
static uint8_t noise_was;
static const uint8_t *hiss_first;
static uint16_t chance;

static const sp_say_segment_t *beside;  /* the segment that this one glides from or to, or 0 */
static uint8_t weight;                  /* 0: halfway to it, 255: not on the way */

/* Where this step is in the glides at both ends of its segment. */
static void glide_find(void)
{
    uint16_t whole = (uint16_t)seg->steps << 2, at = ((uint16_t)step << 2) + 2, half = whole >> 1, way;

    beside = 0;
    if (seg != sp_say_segment) {
        way = seg[-1].reach < half ? seg[-1].reach : half;
        if (at < way) {
            beside = seg - 1;
            weight = (uint8_t)((at << 8) / way);
            return;
        }
    }
    if (seg != last) {
        way = seg[1].reach < half ? seg[1].reach : half;
        at = whole - at;
        if (at < way) {
            beside = seg + 1;
            weight = (uint8_t)((at << 8) / way);
        }
    }
}

/* A frequency or a strength at this step, 8 times. */
static uint16_t glide(uint8_t n)
{
    uint8_t v = seg->level[n], o;
    uint16_t middle;

    if (!beside)
        return (uint16_t)v << 3;
    o = beside->level[n];
    middle = ((uint16_t)v + o) << 2;
    if (v >= o)
        return middle + ((uint16_t)(uint8_t)(v - o) * weight >> 6);
    return middle - ((uint16_t)(uint8_t)(o - v) * weight >> 6);
}

/* The sum of a byte of the segments over the steps from side before this one to side after
 * it. Outside of the text, the first and the last segment go on. */
#define FIELD(p, at)  (*((const uint8_t *)(p) + (at)))
#define AT_VOICE      7
#define AT_BREATH     8
#define AT_UP         12

static uint16_t around(uint8_t at, uint8_t side)
{
    const sp_say_segment_t *p = seg;
    uint8_t left = step < side ? step : side, right = seg->steps - 1 - step, n;
    uint16_t sum;

    if (right > side)
        right = side;
    sum = (uint16_t)(uint8_t)(left + right + 1) * FIELD(seg, at);
    for (left = side - left; left; left -= n) {
        n = left;
        if (p != sp_say_segment) {
            --p;
            if (n > p->steps)
                n = p->steps;
        }
        sum += (uint16_t)n * FIELD(p, at);
    }
    p = seg;
    for (right = side - right; right; right -= n) {
        n = right;
        if (p != last) {
            ++p;
            if (n > p->steps)
                n = p->steps;
        }
        sum += (uint16_t)n * FIELD(p, at);
    }
    return sum;
}

#define PITCH_FIRST   (118 << 4)        /* Hz, 16 times */
#define PITCH_FALL    (26 << 4)         /* over the text */
#define VOICE_LEAST   77                /* below it, breath can take the place of the voice */
#define BREATH_LEAST  26

static void pulse(void)
{
    static const uint8_t breath_loud[4] = { 51, 128, 179, 102 };
    uint16_t pitch, k;
    uint8_t voice, breath, n, strong[4];

    glide_find();
    for (n = 0; n != 3; ++n) {
        k = glide(n) >> 2;
        wave[n] = WAVES + sp_say_wave_of[k > WAVE_OF_LAST ? WAVE_OF_LAST : k];
        strong[n] = (uint8_t)(glide(n + 3) >> 3);
    }
    wave[3] = WAVES + WAVE_TOP;
    strong[3] = strong[2];
    voice = (uint8_t)(around(AT_VOICE, 2) / 5);
    breath = (uint8_t)(around(AT_BREATH, 2) / 5);
    turned = 0;
    if (breath >= BREATH_LEAST && voice < VOICE_LEAST) {
        /* short pulses with no rhythm */
        chance = chance * 75 + 74;
        pulse_left = 24 + ((uint8_t)(chance >> 8) & 31);
        turned = (uint8_t)(chance >> 14) & 1;
        for (n = 0; n != 4; ++n)
            loud[n] = (uint8_t)((uint16_t)(uint8_t)((uint16_t)breath * breath_loud[n] >> 8) * strong[n] >> 8);
    } else {
        /* it falls over the text, and goes up by an eighth for a raised sound */
        pitch = PITCH_FIRST - (uint16_t)((uint32_t)PITCH_FALL * steps_gone / sp_say_total);
        n = (uint8_t)around(AT_UP, 12);
        pitch += (uint16_t)((uint32_t)pitch * (uint16_t)(n * 157U) >> 15);
        pulse_left = (uint8_t)(SP_SAY_RATE * 16UL / pitch);
        for (n = 0; n != 4; ++n)
            loud[n] = (uint8_t)(((uint16_t)voice * strong[n] + 128) >> 8);
        loud[3] >>= 1;
    }
    wave_at = 0;
    level = 128 - (uint16_t)127 * loud[0] + (uint16_t)127 * loud[1] - (uint16_t)127 * loud[2] + (uint16_t)127 * loud[3];
}

/* ---- the text ---- */

static void segment_begin(void)
{
    step = 0;
    step_left = STEP;
    if (seg->noise != noise_was) {
        noise_was = seg->noise;
        hiss_first = SP_PTR((uint16_t)WAVES << 8) + (uint16_t)(uint8_t)(noise_was - 1) * NOISE;
        hiss = hiss_first;
    }
}

uint16_t sp_say_make(int8_t *buffer, uint16_t n) __z88dk_callee
{
    uint16_t made = 0;
    uint8_t old_low, old_high;

    if (sp_say_now == sp_say_segments)
        return 0;
    old_low = sp_mmu_slot_get(SP_SAY_MMU_SLOT);
    old_high = sp_mmu_slot_get(SP_SAY_MMU_SLOT + 1);
    if (!sp_say_now) {
        seg = sp_say_segment;
        last = seg + sp_say_segments - 1;
        steps_gone = 0;
        noise_was = 0;
        pulse_left = 0;
        chance = 1;
        segment_begin();
        sp_say_now = 1;
    }
    to = buffer;
    while (made != n) {
        many = step_left;
        if (many > n - made)
            many = (uint8_t)(n - made);
        if (!pulse_left)
            pulse();
        if (many > pulse_left)
            many = pulse_left;
        if (loud[0] | loud[1] | loud[2]) {
            sp_mmu_slot_map(SP_SAY_MMU_SLOT, sp_say_page);
            sp_mmu_slot_map(SP_SAY_MMU_SLOT + 1, sp_say_page + 1);
            waves_mix();
        } else
            memset(to, 0, many);
        if (noise_was && seg->loud) {
            if ((uint16_t)(hiss - hiss_first) + many > NOISE)
                hiss = hiss_first;
            hiss_loud = seg->loud;
            sp_mmu_slot_map(SP_SAY_MMU_SLOT, sp_say_page + 2);
            sp_mmu_slot_map(SP_SAY_MMU_SLOT + 1, sp_say_page + 3);
            noise_mix();
        }
        to += many;
        made += many;
        pulse_left -= many;
        step_left -= many;
        if (!step_left) {
            step_left = STEP;
            ++steps_gone;
            if (++step == seg->steps) {
                if (seg == last) {
                    sp_say_now = sp_say_segments = 0;
                    break;
                }
                ++seg;
                segment_begin();
            }
        }
    }
    sp_mmu_slot_map(SP_SAY_MMU_SLOT, old_low);
    sp_mmu_slot_map(SP_SAY_MMU_SLOT + 1, old_high);
    return made;
}
