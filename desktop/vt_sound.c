/* The Vortex Tracker II player for PT3 tunes, in C: a translation of
 * PT3PROM.asm (release 7, ROM version) and vt_sound.asm from
 * https://github.com/stefanbylund/vt_sound. A project that lists those two
 * files gets this one in a desktop build. Each frame writes the same AY
 * registers as the assembly does.
 *
 * MIT License
 *
 * Copyright (c) 2004-2007 Sergey Bulba, 2016 Stefan Bylund
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */
#include <string.h>

#include "arch/zxn.h"
#include "intrinsic.h"
#include "vt_sound.h"
#include "mem/mem.h"

enum { NOISE = 6, MIXER, VOLUME_A, VOLUME_B, VOLUME_C, ENVELOPE, SHAPE = 13 };

/* Channel flags. */
#define ON     0x01
#define GLISS  0x04             /* a slide with no target note */

typedef struct {
    struct {                    /* cleared by each note and release */
        uint8_t orn_pos, sam_pos;
        uint8_t volume_slide, noise_slide, env_slide;
        uint8_t slide_count;
        uint16_t slide;         /* added to the tone */
        uint16_t tone_sum;
        uint8_t on_off;         /* frames to the next change of the vibrato */
        uint8_t on_frames;
    } now;
    uint8_t off_frames;
    const uint8_t *orn, *sam;
    uint8_t skip, skip_count;   /* lines to the next note */
    uint8_t note, slide_note;
    uint8_t envelope;           /* 0x10: the channel uses the envelope */
    uint8_t flags;
    uint8_t slide_delay;
    uint16_t slide_step, slide_size;
    uint8_t volume;             /* in bits 7:4 */
    const uint8_t *at;          /* in the pattern */
} channel_t;

static uint8_t isr_enabled = 1;
static const uint8_t *module;
static uint16_t position;               /* of the current place in the position list, from the module's start */
static uint16_t loop_position;
static uint8_t version, delay, delay_count;
static uint8_t noise_base, noise_add, env_add;
static uint16_t env_base, env_slide, env_slide_add;
static uint8_t env_delay, env_count;
static channel_t channels[3];
static uint8_t ay[14];
static uint16_t tones[96];
static uint8_t volumes[16][16];

/* Ornament 0 and sample 0 of a tune that sets neither, with the bytes that
 * follow them in the assembly: a tune can set a position past the end. The
 * first byte also ends the pattern that vt_init starts from. */
static const uint8_t empty[260] = {
    0x00, 0x01, 0x00, 0x90, 0x0D, 0xD8, 0x69, 0x70, 0x76, 0x7D, 0x85, 0x8D, 0x95, 0x9D,
    0xA8, 0xB1, 0xBB, 0x0C, 0xDA, 0x62, 0x68, 0x6D, 0x75, 0x7B, 0x83, 0x8A, 0x92, 0x9C,
    0xA4, 0xAF, 0xB8, 0x0E, 0x08, 0x6A, 0x72, 0x78, 0x7E, 0x86, 0x90, 0x96, 0xA0, 0xAA,
    0xB4, 0xBE, 0x0F, 0xC0, 0x78, 0x88, 0x80, 0x90, 0x98, 0xA0, 0xB0, 0xA8, 0xE0, 0xB0,
    0xE8
};

static uint16_t word(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

/* ------------------------------------------------------------ tables */

/* The first octave of the tone tables. */
static const uint16_t octaves[49] = {
    0x0EF8, 0x0E10, 0x0D60, 0x0C80, 0x0BD8, 0x0B28, 0x0A88, 0x09F0, 0x0960, 0x08E0, 0x0858, 0x07E0,
    0x0D3E, 0x0C80, 0x0BCC, 0x0B22, 0x0A82, 0x09EC, 0x095C, 0x08D6, 0x0858, 0x07E0, 0x076E, 0x0704,
    0x0CDA, 0x0C22, 0x0B73, 0x0ACF, 0x0A33, 0x09A1, 0x0917, 0x0894, 0x0819, 0x07A4, 0x0737, 0x06CF, 0x066D,
    0x0D10, 0x0C55, 0x0BA4, 0x0AFC, 0x0A5F, 0x09CA, 0x093D, 0x08B8, 0x083B, 0x07C5, 0x0755, 0x06EC
};

/* Notes that differ from the computed table: twice the note's number, with
 * bit 0 set for one less and clear for one more. */
static const uint8_t old_0[] = { 0x01, 0x05, 0x09, 0x0B, 0x0D, 0x0F, 0x13, 0x15, 0x19, 0x25, 0x3D, 0 };
static const uint8_t old_1[] = { 0x5D, 0 };
static const uint8_t old_2[] = { 0x31, 0x37, 0x4D, 0x53, 0x5F, 0x71, 0x82, 0x8C, 0x9C, 0x9E, 0xA0, 0xA6,
                                 0xA8, 0xAA, 0xAC, 0xAE, 0xAE, 0 };
static const uint8_t new_3[] = { 0x57, 0x1F, 0x23, 0x25, 0x29, 0x2D, 0x2F, 0x33, 0xBF, 0 };
static const uint8_t new_0[] = { 0x1D, 0x21, 0x23, 0x27, 0x2B, 0x2D, 0x31, 0x55, 0xBD, 0xBF, 0 };
static const uint8_t new_2[] = { 0x1B, 0x21, 0x25, 0x29, 0x2B, 0x3B, 0x4D, 0x5F, 0xBB, 0xBD, 0xBF, 0 };

static const struct {
    uint8_t octave;             /* in octaves[] */
    uint8_t cut;                /* 1: halve without rounding */
    const uint8_t *fix;
} tables[8] = {
    { 25, 0, new_0 }, { 25, 1, old_0 }, { 0, 1, old_1 }, { 0, 1, old_1 },
    { 37, 0, new_2 }, { 12, 0, old_2 }, { 24, 0, new_3 }, { 24, 0, new_3 + 1 }
};

static void make_tones(uint8_t number)
{
    const uint8_t *fix;
    uint16_t value;
    uint8_t note, octave, low;

    for (note = 0; note < 12; ++note) {
        value = octaves[tables[number].octave + note];
        tones[note] = value;
        for (octave = 1; octave < 8; ++octave) {
            low = tables[number].cut ? 0 : value & 1;
            value >>= 1;
            tones[octave * 12 + note] = value + low;
        }
    }
    if (tables[number].fix == old_1)
        tones[23] = (tones[23] & 0xFF00) | 0xFD;
    for (fix = tables[number].fix; *fix; ++fix) {       /* only the low byte changes */
        value = tones[*fix >> 1];
        low = (uint8_t)((*fix & 1) ? value - 1 : value + 1);
        tones[*fix >> 1] = (value & 0xFF00) | low;
    }
}

static void make_volumes(void)
{
    bool rounded = version >= 5;
    uint16_t add = rounded ? 0x11 : 0x10, step = rounded ? 0 : 0x10, sum;
    uint8_t row, i;

    for (row = 1; row < 16; ++row) {
        step += add;
        sum = 0;
        for (i = 0; i < 16; ++i) {
            volumes[row][i] = (uint8_t)((sum >> 8) + (rounded ? (sum >> 7) & 1 : 0));
            sum += step;
        }
        if ((step & 0xFF) == 0x77)
            ++step;
    }
}

/* ------------------------------------------------------------ output */

static void out(void)
{
    uint8_t i;

    for (i = 0; i < SHAPE; ++i) {
        sp_host_out(0xFFFD, i);
        sp_host_out(0xBFFD, ay[i]);
    }
    sp_host_out(0xFFFD, SHAPE);
    if (!(ay[SHAPE] & 0x80))            /* a write starts the envelope again, so only when it is set */
        sp_host_out(0xBFFD, ay[SHAPE]);
}

/* ------------------------------------------------------------ patterns */

static void set_ornament(channel_t *c, uint8_t number)
{
    c->now.orn_pos = 0;
    c->orn = module + word(module + 169 + number * 2);
}

static void set_sample(channel_t *c, uint8_t twice_number)
{
    c->sam = module + word(module + 105 + twice_number);
}

static void set_envelope(channel_t *c, uint8_t shape)
{
    c->envelope = 0x10;
    ay[SHAPE] = shape;
    env_base = (uint16_t)((c->at[0] << 8) | c->at[1]);
    c->at += 2;
    c->now.orn_pos = 0;
    env_count = 0;
    env_slide = 0;
}

static void set_step(channel_t *c, uint16_t step)
{
    c->slide_step = step;
    c->now.on_off = 0;
}

/* A special command. Its data comes after the note. */
static void command(channel_t *c, uint8_t number, uint8_t old_note, uint16_t old_slide)
{
    uint16_t step, left;
    uint8_t count;

    switch (number) {
    case 1:                             /* slide */
        c->flags |= GLISS;
        count = *c->at++;
        c->slide_delay = count;
        if (!count)
            count = version >= 7;
        c->now.slide_count = count;
        step = word(c->at);
        c->at += 2;
        set_step(c, step);
        break;
    case 2:                             /* slide to the note */
        c->flags &= (uint8_t)~GLISS;
        c->slide_delay = c->now.slide_count = *c->at;
        c->at += 3;                     /* and a size, which the player works out itself */
        c->slide_note = c->note;
        c->slide_size = tones[c->note] - tones[old_note];
        c->note = old_note;
        if (version >= 6)
            c->now.slide = old_slide;
        step = word(c->at);
        c->at += 2;
        left = c->slide_size - c->now.slide;
        if (step & 0xFF00)
            left = -left;
        if (left & 0x8000)              /* the complement of the high byte and the negative of the low one */
            step = (uint16_t)((~step & 0xFF00) | (-step & 0xFF));
        set_step(c, step);
        break;
    case 3:
        c->now.sam_pos = *c->at++;
        break;
    case 4:
        c->now.orn_pos = *c->at++;
        break;
    case 5:                             /* vibrato: the channel goes on and off */
        c->now.on_frames = c->now.on_off = *c->at++;
        c->off_frames = *c->at++;
        c->now.slide_count = 0;
        c->now.slide = 0;
        break;
    case 8:                             /* envelope slide */
        env_delay = env_count = *c->at++;
        env_slide_add = word(c->at);
        c->at += 2;
        break;
    case 9:
        delay = *c->at++;
        break;
    }
}

/* One line of a channel's pattern, to its note, release or pause. */
static void decode(channel_t *c)
{
    uint8_t commands[256], count = 0;
    uint8_t old_note = c->note, code;
    uint16_t old_slide = c->now.slide;

    for (;;) {
        code = *c->at++;
        if (code >= 0xF0) {                     /* ornament and sample, no envelope */
            c->envelope = 0;
            set_ornament(c, code & 15);
            set_sample(c, *c->at++ & 0xFE);
        } else if (code > 0xD0) {
            set_sample(c, (uint8_t)((code - 0xD0) * 2));
        } else if (code == 0xD0) {
            break;
        } else if (code > 0xC0) {
            c->volume = (uint8_t)(code << 4);
        } else if (code == 0xC0) {
            c->flags &= (uint8_t)~ON;
            memset(&c->now, 0, sizeof c->now);
            break;
        } else if (code > 0xB1) {
            set_envelope(c, code - 0xB1);
        } else if (code == 0xB1) {
            c->skip = *c->at++;
        } else if (code == 0xB0) {
            c->envelope = 0;
            c->now.orn_pos = 0;
        } else if (code >= 0x50) {
            c->note = code - 0x50;
            c->flags |= ON;
            memset(&c->now, 0, sizeof c->now);
            break;
        } else if (code >= 0x40) {
            set_ornament(c, code - 0x40);
        } else if (code >= 0x20) {
            noise_base = code - 0x20;
        } else if (code >= 0x10) {              /* envelope, or none, and sample */
            c->envelope = 0;
            c->now.orn_pos = 0;
            if (code > 0x10)
                set_envelope(c, code - 0x10);
            set_sample(c, *c->at++);
        } else {
            commands[count++] = code;
        }
    }
    c->skip_count = c->skip;
    while (count)                               /* the last one has its data first */
        command(c, commands[--count], old_note, old_slide);
}

/* ------------------------------------------------------------ a frame */

/* The channel's tone, noise and volume for this frame. Returns its volume register. */
static uint8_t channel_frame(channel_t *c, uint8_t *tone)
{
    const uint8_t *s;
    uint16_t value, sum, left;
    uint8_t note, b0, b1, volume = 0, mixer = 0, v;

    if (c->flags & ON) {
        note = c->note + c->orn[2 + c->now.orn_pos];
        v = c->now.orn_pos + 1;
        c->now.orn_pos = v < c->orn[1] ? v : c->orn[0];
        if (note & 0x80) note = 0;
        if (note > 95) note = 95;

        s = c->sam + 2 + (uint8_t)(c->now.sam_pos * 4);
        v = c->now.sam_pos + 1;
        c->now.sam_pos = v < c->sam[1] ? v : c->sam[0];
        b0 = s[0];
        b1 = s[1];
        sum = word(s + 2) + c->now.tone_sum;
        if (b1 & 0x40)
            c->now.tone_sum = sum;
        value = tones[note] + sum + c->now.slide;
        tone[0] = (uint8_t)value;
        tone[1] = (uint8_t)(value >> 8);

        if (c->now.slide_count && !--c->now.slide_count) {
            c->now.slide_count = c->slide_delay;
            c->now.slide += c->slide_step;
            if (!(c->flags & GLISS)) {
                left = c->now.slide - c->slide_size;
                if (c->slide_step & 0xFF00)
                    left = -left;
                if (!(left & 0x8000)) {         /* there */
                    c->note = c->slide_note;
                    c->now.slide_count = 0;
                    c->now.slide = 0;
                }
            }
        }

        v = c->now.volume_slide;
        if (b0 & 0x80) {
            if (b0 & 0x40) {
                if (v != 15) ++v;
            } else {
                if (v != (uint8_t)-15) --v;
            }
            c->now.volume_slide = v;
        }
        v += b1 & 15;
        if (v & 0x80) v = 0;
        if (v > 15) v = 15;
        volume = volumes[c->volume >> 4][v];
        if (!(b0 & 0x01))
            volume |= c->envelope;

        if (b1 & 0x80) {
            v = (uint8_t)(((int8_t)(uint8_t)(b0 << 2) >> 3) + c->now.env_slide);
            if (b1 & 0x20)
                c->now.env_slide = v;
            env_add += v;
        } else {
            v = (b0 >> 1) + c->now.noise_slide;
            noise_add = v;
            if (b1 & 0x20)
                c->now.noise_slide = v;
        }
        mixer = (b1 >> 1) & 0x48;
    }
    mixer |= ay[MIXER];
    ay[MIXER] = (uint8_t)((mixer >> 1) | (mixer << 7));

    if (c->now.on_off && !--c->now.on_off) {
        c->flags ^= ON;
        c->now.on_off = (c->flags & ON) ? c->now.on_frames : c->off_frames;
    }
    return volume;
}

/* The next pattern. After the last one, the one that the tune loops to. */
static void next_pattern(void)
{
    const uint8_t *p;
    uint8_t i;

    noise_base = 0;
    ++position;
    if (module[position] == 0xFF)
        position = loop_position;
    p = module + word(module + 103) + module[position] * 2;
    for (i = 0; i < 3; ++i)
        channels[i].at = module + word(p + i * 2);
}

void vt_play(void)
{
    uint8_t i;
    uint16_t envelope;

    if (!module)
        return;
    env_add = 0;
    ay[MIXER] = 0;
    ay[SHAPE] = 0xFF;
    if (!--delay_count) {
        for (i = 0; i < 3; ++i) {
            if (--channels[i].skip_count)
                continue;
            if (i == 0 && !*channels[0].at)
                next_pattern();
            decode(&channels[i]);
        }
        delay_count = delay;
    }
    for (i = 0; i < 3; ++i)
        ay[VOLUME_A + i] = channel_frame(&channels[i], ay + i * 2);
    ay[NOISE] = noise_base + noise_add;
    envelope = (uint16_t)(env_base + (int8_t)env_add + env_slide);
    ay[ENVELOPE] = (uint8_t)envelope;
    ay[ENVELOPE + 1] = (uint8_t)(envelope >> 8);
    if (env_count && !--env_count) {
        env_count = env_delay;
        env_slide += env_slide_add;
    }
    out();
}

void vt_init(const void *module_address)
{
    uint8_t i;

    intrinsic_di();
    module = (uintptr_t)module_address < 0x10000 ? SP_PTR((uintptr_t)module_address) : module_address;
    delay = module[100];
    position = 200;
    loop_position = 201 + module[102];
    memset(channels, 0, sizeof channels);
    memset(ay, 0, sizeof ay);
    delay_count = 1;
    noise_base = noise_add = env_count = 0;
    env_base = env_slide = 0;
    for (i = 0; i < 3; ++i) {
        channels[i].skip_count = 1;
        channels[i].volume = 0xF0;
        channels[i].at = channels[i].orn = channels[i].sam = empty;
    }
    version = module[13] - '0';
    if (version > 9)
        version = 6;
    make_tones((uint8_t)(module[99] * 2 + (version < 4)) & 7);
    make_volumes();
    out();
    intrinsic_ei();
}

void vt_mute(void)
{
    intrinsic_di();
    ay[MIXER] = 0x3F;
    ay[VOLUME_A] = ay[VOLUME_B] = ay[VOLUME_C] = 0;
    out();
    intrinsic_ei();
}

void vt_play_isr(void)
{
    if (isr_enabled)
        vt_play();
}

void vt_set_play_isr_enabled(bool enabled) { isr_enabled = enabled; }

/* In the assembly these two give addresses in the player's code, where its
 * variables are in the version that is not for ROM. So neither reaches the
 * player: a tune always loops. */
uint8_t *vt_get_setup(void)
{
    static uint8_t setup;

    return &setup;
}

uint16_t *vt_get_cur_pos(void)
{
    static uint16_t place;

    return &place;
}
