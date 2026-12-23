/* The Next's memory, NextRegs and ports, as a program on the framework sees
 * them, and the passing of time.
 *
 * Time moves when the program asks about it: when it reads the active line,
 * the keyboard or FRAMES, or halts. Each such call moves the display on by one
 * line (intrinsic_halt, to the next frame interrupt). At line 192 the frame is
 * shown, and the frame interrupt runs the program's handler. When the program
 * does not ask for longer than a frame, window.c moves the frame on and
 * interrupts it (sp_host_late_frame, then sp_host_interrupt in its thread).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "arch/zxn.h"
#include "input.h"
#include "intrinsic.h"
#include "z80.h"
#include "machine.h"

_Alignas(256) uint8_t sp_host_ram[SP_HOST_PAGES * 8192];
uint8_t sp_host_nr[256];
uint16_t sp_host_palette[8][256];
uint8_t sp_host_clip[4][4] = {
    { 0, 255, 0, 191 }, { 0, 255, 0, 191 }, { 0, 255, 0, 191 }, { 0, 159, 0, 255 }
};
uint8_t sp_host_attr[128][5];
uint8_t sp_host_patterns[16384];
uint8_t sp_host_border = 7;
volatile uint16_t sp_host_frame;

static uint8_t clip_index[4];
static uint8_t nr_selected;
static uint8_t palette_index, palette_first;
static bool palette_half;               /* the next 0x44 write is the second byte */
static uint8_t sprite_slot, sprite_byte, mirror_slot;
static uint16_t pattern_pos;
static volatile bool ints_on = true, int_pending, in_isr;
static volatile bool in_tick;           /* the interrupt waits until the tick is done */
static int line;

/* ------------------------------------------------------------ reset state */

static uint16_t from_rgb8(uint8_t v)
{
    return (uint16_t)((v << 1) | ((v & 3) ? 1 : 0));
}

/* Runs before main: the values that NextZXOS and the core leave. */
void sp_host_reset(void)
{
    static const uint8_t mmu[8] = { 0xFF, 0xFF, 10, 11, 4, 5, 0, 1 };
    static const uint8_t grb[8] = { 0, 1, 4, 5, 2, 3, 6, 7 };   /* Spectrum colour to RGB bits */
    int p, i, level;

    memcpy(sp_host_nr + 0x50, mmu, 8);
    sp_host_nr[0x01] = 0x33;    /* core 3.03.03 */
    sp_host_nr[0x0E] = 0x03;
    sp_host_nr[0x06] = 0x01;    /* AY */
    sp_host_nr[0x07] = 0x33;    /* 28 MHz */
    sp_host_nr[0x08] = 0x1A;    /* speaker, DACs and TurboSound on */
    sp_host_nr[0x12] = 8;
    sp_host_nr[0x13] = 11;
    sp_host_nr[0x14] = 0xE3;
    sp_host_nr[0x42] = 0x07;
    sp_host_nr[0x4A] = 0xE3;
    sp_host_nr[0x4B] = 0xE3;
    sp_host_nr[0x4C] = 0x0F;
    sp_host_nr[0x6E] = 0x2C;
    sp_host_nr[0x6F] = 0x0C;
    for (p = 0; p < 8; ++p)
        for (i = 0; i < 256; ++i)
            sp_host_palette[p][i] = from_rgb8((uint8_t)i);
    for (i = 0; i < 256; ++i) {         /* ULA: eight colours, then the same ones bright */
        level = (i & 8) ? 7 : 5;
        p = grb[i & 7];
        sp_host_palette[0][i] = (uint16_t)(((p & 4) ? level << 6 : 0) | ((p & 2) ? level << 3 : 0)
                                           | ((p & 1) ? level : 0));
        if ((i & 15) == 11)
            sp_host_palette[0][i] = 0x1CF;      /* bright magenta, kept off the transparent 0xE3 */
        sp_host_palette[4][i] = sp_host_palette[0][i];
    }
    memset(sp_host_ram + 10 * 8192 + 6144, 0x38, 768);
}

/* ------------------------------------------------------------ memory */

uint8_t *sp_host_ptr(uint16_t address)
{
    return sp_host_ram + sp_host_nr[0x50 + (address >> 13)] * 8192 + (address & 0x1FFF);
}

void sp_host_bank_data(uint8_t page, uint32_t at, const uint8_t *data, uint32_t size)
{
    memcpy(sp_host_ram + page * 8192 + at, data, size);
}

/* ------------------------------------------------------------ time */

static void interrupt(void)
{
    if (!int_pending || !ints_on || in_isr || in_tick)
        return;
    int_pending = false;
    if (sp_irq_handler) {
        in_isr = true;
        ints_on = false;
        sp_irq_handler();
        ints_on = true;
        in_isr = false;
    }
}

void sp_host_tick(int lines)
{
    bool hz60 = sp_host_nr[0x05] & 4;

    if (in_isr)
        return;                 /* the handler runs in no time */
    while (lines--) {
        in_tick = true;
        if (++line == 192) {
            ++sp_host_frame;
            sp_host_window_frame();
            int_pending = true;
        }
        if (line >= (hz60 ? 262 : 311))
            line = 0;
        in_tick = false;
        interrupt();
    }
}

void sp_host_late_frame(void)
{
    ++sp_host_frame;
    int_pending = true;
}

void sp_host_interrupt(void)
{
    interrupt();
}

void intrinsic_di(void) { ints_on = false; }
void intrinsic_ei(void) { ints_on = true; interrupt(); }
uint8_t z80_get_int_state(void) { return ints_on; }
void z80_set_int_state(uint8_t state) { if (state) intrinsic_ei(); else intrinsic_di(); }

void intrinsic_halt(void)
{
    uint16_t now = sp_host_frame;

    if (!ints_on)
        sp_host_stop();         /* as on a Next: nothing ends the halt */
    while (!in_isr && sp_host_frame == now)
        sp_host_tick(1);
}

uint8_t *sp_host_frames(void)
{
    static _Alignas(4) uint8_t bytes[4];

    sp_host_tick(1);
    bytes[0] = (uint8_t)sp_host_frame;
    bytes[1] = (uint8_t)(sp_host_frame >> 8);
    return bytes;
}

/* ------------------------------------------------------------ NextRegs */

static uint8_t palette_selected(void) { return (sp_host_nr[0x43] >> 4) & 7; }

static void palette_next(void)
{
    if (!(sp_host_nr[0x43] & 0x80))
        ++palette_index;
}

static void clip_write(uint8_t window, uint8_t value)
{
    sp_host_clip[window][clip_index[window]] = value;
    clip_index[window] = (clip_index[window] + 1) & 3;
}

/* Once for each register: what the program wrote has no effect here. */
static void no_effect(const char *what, uint16_t number)
{
    static uint8_t told[8192];

    if (told[number >> 3] & (1 << (number & 7)))
        return;
    told[number >> 3] |= (uint8_t)(1 << (number & 7));
    if (getenv("SP_DESKTOP_TRACE"))
        fprintf(stderr, "%s 0x%02X: not in the desktop model\n", what, number);
}

void sp_host_nr_write(uint8_t reg, uint8_t value)
{
    uint8_t i;

    switch (reg) {
    case 0x02:                          /* reset */
        if (value & 3)
            exit(0);
        return;
    case 0x18: clip_write(0, value); return;
    case 0x19: clip_write(1, value); return;
    case 0x1A: clip_write(2, value); return;
    case 0x1B: clip_write(3, value); return;
    case 0x1C:
        for (i = 0; i < 4; ++i)
            if (value & (1 << i))
                clip_index[i] = 0;
        return;
    case 0x34: mirror_slot = value & 0x7F; return;
    case 0x35: case 0x36: case 0x37: case 0x38: case 0x39:
        sp_host_attr[mirror_slot][reg - 0x35] = value;
        return;
    case 0x75: case 0x76: case 0x77: case 0x78: case 0x79:
        sp_host_attr[mirror_slot][reg - 0x75] = value;
        mirror_slot = (mirror_slot + 1) & 0x7F;
        return;
    case 0x40:
        palette_index = value;
        palette_half = false;
        return;
    case 0x41:
        sp_host_palette[palette_selected()][palette_index] = from_rgb8(value);
        palette_half = false;
        palette_next();
        return;
    case 0x43:
        palette_half = false;
        break;
    case 0x44:
        if (!palette_half) {
            palette_first = value;
            palette_half = true;
            return;
        }
        palette_half = false;
        sp_host_palette[palette_selected()][palette_index] =
            (uint16_t)((palette_first << 1) | (value & 1) | ((value & 0x80) ? SP_HOST_PRIORITY : 0));
        palette_next();
        return;
    case 0x69:
        break;
    /* Registers that video.c, ay.c or the memory model read. */
    case 0x05: case 0x06: case 0x08: case 0x09: case 0x12: case 0x13: case 0x14: case 0x15:
    case 0x16: case 0x17: case 0x26: case 0x27: case 0x2F: case 0x30: case 0x31: case 0x42:
    case 0x4A: case 0x4B: case 0x4C: case 0x50: case 0x51: case 0x52: case 0x53: case 0x54:
    case 0x55: case 0x56: case 0x57: case 0x68: case 0x6B: case 0x6C: case 0x6E: case 0x6F:
    case 0x70: case 0x71:
        break;
    default:
        no_effect("NextReg", reg);
    }
    sp_host_nr[reg] = value;
}

uint8_t sp_host_nr_read(uint8_t reg)
{
    uint16_t entry;

    switch (reg) {
    case 0x18: case 0x19: case 0x1A: case 0x1B:
        return sp_host_clip[reg - 0x18][clip_index[reg - 0x18]];
    case 0x1E:
        return (uint8_t)(line >> 8);
    case 0x1F:
        sp_host_tick(1);
        return (uint8_t)line;
    case 0x34:
        return mirror_slot;
    case 0x40:
        return palette_index;
    case 0x41:
        return (uint8_t)(sp_host_palette[palette_selected()][palette_index] >> 1);
    case 0x44:
        entry = sp_host_palette[palette_selected()][palette_index];
        return (uint8_t)((entry & 1) | ((entry & SP_HOST_PRIORITY) ? 0x80 : 0));
    }
    return sp_host_nr[reg];
}

/* ------------------------------------------------------------ ports */

void sp_host_out(uint16_t port, uint8_t value)
{
    switch (port) {
    case 0x243B: nr_selected = value; return;
    case 0x253B: sp_host_nr_write(nr_selected, value); return;
    case 0x123B:
        if (!(value & 0x10))            /* bit 1 shows Layer 2; the mapping bits have no use here */
            sp_host_nr[0x69] = (uint8_t)((sp_host_nr[0x69] & 0x7F) | ((value & 2) << 6));
        return;
    case 0x303B:
        sprite_slot = value & 0x7F;
        sprite_byte = 0;
        pattern_pos = (uint16_t)((value & 0x3F) * 256 + (value & 0x80));
        return;
    case 0xFFFD: sp_host_ay_select(value); return;
    case 0xBFFD: sp_host_ay_write(value); return;
    }
    switch (port & 0xFF) {
    case 0x57:
        sp_host_attr[sprite_slot][sprite_byte++] = value;
        if (sprite_byte == 5 || (sprite_byte == 4 && !(value & 0x40))) {
            sprite_byte = 0;
            sprite_slot = (sprite_slot + 1) & 0x7F;
        }
        return;
    case 0x5B:
        sp_host_patterns[pattern_pos] = value;
        pattern_pos = (pattern_pos + 1) & 0x3FFF;
        return;
    case 0xFE:
        sp_host_border = value & 7;
        return;
    }
    no_effect("port", port);
}

uint8_t sp_host_in(uint16_t port)
{
    uint8_t i, keys;

    switch (port) {
    case 0x243B: return nr_selected;
    case 0x253B: return sp_host_nr_read(nr_selected);
    case 0x123B: return (sp_host_nr[0x69] >> 6) & 2;
    case 0xFFFD: return sp_host_ay_read();
    case 0xFBDF: return sp_host_mouse_x;
    case 0xFFDF: return sp_host_mouse_y;
    case 0xFADF: return (uint8_t)~sp_host_mouse_buttons;
    }
    switch (port & 0xFF) {
    case 0x1F: return sp_host_joy[0];
    case 0x37: return sp_host_joy[1];
    case 0xFE:
        sp_host_tick(1);
        keys = 0;
        for (i = 0; i < 8; ++i)
            if (!((port >> (8 + i)) & 1))
                keys |= sp_host_key_rows[i];
        return (uint8_t)(0xE0 | (~keys & 0x1F));
    }
    no_effect("read of port", port);
    return 0xFF;
}

void *z80_otir(const void *src, uint8_t port, uint8_t n)
{
    const uint8_t *p = src;

    do {
        sp_host_out(port, *p++);
    } while (--n);
    return (void *)p;
}

void *z80_inir(void *dst, uint8_t port, uint8_t n)
{
    uint8_t *p = dst;

    do {
        *p++ = sp_host_in(port);
    } while (--n);
    return p;
}

/* ------------------------------------------------------------ keyboard */

int in_inkey(void)
{
    sp_host_tick(1);
    return sp_host_key;
}

int in_test_key(void)
{
    return (uint8_t)~sp_host_in(0x00FE) & 0x1F;
}

/* A scancode is the row's port high byte in bits 7:0 and the key's bit in
 * bits 12:8; bit 15 asks for CAPS SHIFT as well, bit 14 for SYMBOL SHIFT. */
int in_key_pressed(uint16_t scancode)
{
    if (scancode == IN_KEY_SCANCODE_DISABLE)
        return 0;
    if ((scancode & 0x8000) && (sp_host_in(0xFEFE) & 1))
        return 0;
    if ((scancode & 0x4000) && (sp_host_in(0x7FFE) & 2))
        return 0;
    return (uint8_t)~sp_host_in((uint16_t)((scancode << 8) | 0xFE)) & (scancode >> 8) & 0x1F;
}

void in_wait_key(void) { while (!in_test_key()) { } }
void in_wait_nokey(void) { while (in_test_key()) { } }
