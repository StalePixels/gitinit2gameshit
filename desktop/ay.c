/* The three AY chips (TurboSound). A chip runs at 1.75 MHz; the model moves
 * on in steps of eight clocks, which is the fastest that any of its counters
 * can change the output, and takes the mean over each audio sample.
 */
#include <math.h>
#include <string.h>

#include "machine.h"

#define STEPS_PER_SECOND  (1750000 / 8)

typedef struct {
    uint8_t reg[16];
    uint8_t selected;
    uint8_t left, right;            /* the enable bits of the chip select */
    uint16_t tone[3], envelope, noise;
    uint8_t high[3];
    uint32_t random;
    int step;                       /* envelope step, 0 to 31 */
    bool rising, holding;
} chip_t;

static chip_t chips[3] = {
    { .left = 1, .right = 1, .random = 1 },
    { .left = 1, .right = 1, .random = 1 },
    { .left = 1, .right = 1, .random = 1 }
};
static uint8_t current;
static float volume[32];            /* 1.5 dB a step; step 0 is silent */

void sp_host_ay_select(uint8_t value)
{
    static const uint8_t chip[4] = { 0, 2, 1, 0 };

    if ((value & 0x9C) == 0x9C) {   /* 1LR111cc: 11 is AY 0, 10 is AY 1, 01 is AY 2 */
        if (sp_host_nr[0x08] & 0x02) {
            current = chip[value & 3];
            chips[current].left = (value >> 6) & 1;
            chips[current].right = (value >> 5) & 1;
        }
        return;
    }
    chips[current].selected = value & 0x1F;
}

static void envelope_start(chip_t *c)
{
    c->envelope = 0;
    c->step = 0;
    c->rising = c->reg[13] & 4;
    c->holding = false;
}

void sp_host_ay_write(uint8_t value)
{
    static const uint8_t used[16] = {
        0xFF, 0x0F, 0xFF, 0x0F, 0xFF, 0x0F, 0x1F, 0xFF, 0x1F, 0x1F, 0x1F, 0xFF, 0xFF, 0x0F, 0xFF, 0xFF
    };
    chip_t *c = &chips[current];

    if (c->selected > 15)
        return;
    c->reg[c->selected] = value & used[c->selected];
    if (c->selected == 13)
        envelope_start(c);
}

uint8_t sp_host_ay_read(void)
{
    chip_t *c = &chips[current];

    return c->selected > 15 ? 0xFF : c->reg[c->selected];
}

static void envelope_step(chip_t *c)
{
    uint8_t shape = c->reg[13];

    if (c->holding || ++c->step < 32)
        return;
    c->step = 0;
    if (!(shape & 8)) {                     /* shapes 0 to 7: once, then silence */
        c->rising = false;
        c->holding = true;
    } else {
        if (shape & 2)                      /* alternate */
            c->rising = !c->rising;
        if (shape & 1) {                    /* hold the level that the ramp ended on */
            c->holding = true;
            c->step = 31;
            if (shape & 2)
                c->step = 0;
            return;
        }
    }
    if (c->holding)
        c->step = 31;
}

static void chip_step(chip_t *c, float *a)
{
    bool fine = (sp_host_nr[0x06] & 3) != 1;    /* the YM envelope has 32 levels, the AY 16 */
    int ch, period, level;

    period = c->reg[6] ? c->reg[6] * 2 : 2;
    if (++c->noise >= period) {
        c->noise = 0;
        c->random = (c->random >> 1) | (((c->random ^ (c->random >> 3)) & 1) << 16);
    }
    period = c->reg[11] | (c->reg[12] << 8);
    if (++c->envelope >= (period ? period : 1)) {
        c->envelope = 0;
        envelope_step(c);
    }
    for (ch = 0; ch < 3; ++ch) {
        period = c->reg[ch * 2] | (c->reg[ch * 2 + 1] << 8);
        if (++c->tone[ch] >= (period ? period : 1)) {
            c->tone[ch] = 0;
            c->high[ch] ^= 1;
        }
        if (!(c->high[ch] | ((c->reg[7] >> ch) & 1)) || !((c->random & 1) | ((c->reg[7] >> (3 + ch)) & 1)))
            continue;
        level = c->reg[8 + ch];
        if (level & 0x10) {
            level = c->rising ? c->step : 31 - c->step;
            if (!fine)
                level |= 1;
            if (level == 1 && !fine)
                level = 0;
        } else {
            level = (level & 15) ? (level & 15) * 2 + 1 : 0;
        }
        a[ch] += volume[level];
    }
}

void sp_host_ay_render(float *stereo, int samples)
{
    static uint32_t phase;
    static float level_left, level_right;   /* follows the mean, which is taken off the output */
    float a[3], left, right;
    chip_t *c;
    int i, n, steps;

    if (volume[31] == 0)
        for (i = 1; i < 32; ++i)
            volume[i] = powf(10.0f, -1.5f * (31 - i) / 20.0f);
    while (samples--) {
        for (steps = 0; phase < STEPS_PER_SECOND; phase += SP_HOST_RATE)
            ++steps;
        phase -= STEPS_PER_SECOND;
        left = right = 0;
        for (n = 0; n < 3; ++n) {
            c = &chips[n];
            if (n != current && !(sp_host_nr[0x08] & 0x02))
                continue;
            memset(a, 0, sizeof a);
            for (i = 0; i < steps; ++i)
                chip_step(c, a);
            if (sp_host_nr[0x09] & (0x20 << n)) {               /* mono */
                left += c->left * (a[0] + a[1] + a[2]) / steps;
                right += c->right * (a[0] + a[1] + a[2]) / steps;
            } else if (sp_host_nr[0x08] & 0x20) {               /* ACB */
                left += c->left * (a[0] + a[2]) / steps;
                right += c->right * (a[1] + a[2]) / steps;
            } else {                                            /* ABC */
                left += c->left * (a[0] + a[1]) / steps;
                right += c->right * (a[1] + a[2]) / steps;
            }
        }
        level_left += (left - level_left) * 0.002f;
        level_right += (right - level_right) * 0.002f;
        *stereo++ = (left - level_left) * 0.12f;
        *stereo++ = (right - level_right) * 0.12f;
    }
}
