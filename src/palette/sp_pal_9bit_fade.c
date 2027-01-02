#include <stdint.h>
#include <arch/zxn.h>
#include "palette/palette.h"

/* What each level 0-7 of a component becomes, for the three places it can have
 * in the 1st byte. Blue is not shifted: its lowest bit is in the 2nd byte. */
static uint8_t red[8], green[8], blue[8];

/* 1 when an entry with the transparent colour stays as it is. */
static uint8_t keep;

/* B = the entries left, C = the transparent colour, HL = the source. In an
 * entry, D = the 1st byte, then the new blue level, and E = the new red and
 * green. The 2nd byte keeps its bits 7:1. */
static void fade(const uint8_t *src, uint8_t count, uint8_t transparent) __naked __preserves_regs(iyl,iyh) __z88dk_callee
{
    (void)src;
    (void)count;
    (void)transparent;
__asm
    pop     de                      ; return address
    pop     hl                      ; HL = src
    pop     bc                      ; C = count, B = transparent
    push    de
    ld      a,b
    ld      b,c
    ld      c,a
sp_pal_9bit_fade_entry:
    ld      a,(hl)
    cp      a,c
    jr      z,sp_pal_9bit_fade_keep
sp_pal_9bit_fade_colour:
    push    hl
    ld      d,a
    rlca
    rlca
    rlca
    and     a,#0x07
    ld      hl,#_red
    add     hl,a
    ld      e,(hl)                  ; E = RRR00000
    ld      a,d
    rrca
    rrca
    and     a,#0x07
    ld      hl,#_green
    add     hl,a
    ld      a,(hl)
    or      a,e
    ld      e,a                     ; E = RRRGGG00
    pop     hl
    inc     hl                      ; the 2nd byte
    push    hl
    ld      a,(hl)
    rra                             ; carry = the lowest blue bit
    ld      a,d
    rla
    and     a,#0x07
    ld      hl,#_blue
    add     hl,a
    ld      d,(hl)
    ld      a,d
    srl     a
    or      a,e
    nextreg __REG_PALETTE_VALUE_16,a
    pop     hl
    ld      a,(hl)
    inc     hl
    and     a,#0xFE
    srl     d                       ; carry = the lowest blue bit
    jr      nc,sp_pal_9bit_fade_even
    inc     a
sp_pal_9bit_fade_even:
    nextreg __REG_PALETTE_VALUE_16,a
    djnz    sp_pal_9bit_fade_entry
    ret
sp_pal_9bit_fade_keep:
    ld      d,a
    ld      a,(_keep)
    or      a,a
    ld      a,d
    jr      z,sp_pal_9bit_fade_colour
    nextreg __REG_PALETTE_VALUE_16,a
    inc     hl
    ld      a,(hl)
    inc     hl
    nextreg __REG_PALETTE_VALUE_16,a
    djnz    sp_pal_9bit_fade_entry
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

static void fade(const uint8_t *src, uint8_t count, uint8_t transparent)
{
    uint8_t first, second, b;

    do {
        first = *src++;
        second = *src++;
        if (first != transparent || !keep) {
            b = blue[((first & 3) << 1) | (second & 1)];
            first = red[first >> 5] | green[(first >> 2) & 7] | (b >> 1);
            second = (second & 0xFE) | (b & 1);
        }
        ZXN_NEXTREGA(REG_PALETTE_VALUE_16, first);
        ZXN_NEXTREGA(REG_PALETTE_VALUE_16, second);
    } while (--count);
}
 */

uint8_t sp_pal_9bit_fade(uint8_t palette, uint8_t first, const uint8_t *src, uint8_t count, uint8_t level)
{
    uint8_t control, i, sum, now;

    /* count 0 is 256: the last entry must not pass 255. */
    if ((uint8_t)(first + count - 1) < first)
        return SP_PAL_EINVAL;

    /* sum is i * level + 4: the 4 rounds the division by 8. */
    for (i = 0, sum = 4; i < 8; ++i, sum += level) {
        now = sum >> 3;
        red[i] = now << 5;
        green[i] = now << 2;
        blue[i] = now;
    }

    /* Sprites have a transparent index of their own, and no transparent colour. */
    keep = (palette & 0x30) != RPC_SELECT_SPRITES_PALETTE_0;

    control = ZXN_READ_REG(REG_PALETTE_CONTROL);
    ZXN_NEXTREGA(REG_PALETTE_CONTROL, (control & 0x0F) | (palette & 0x70));
    ZXN_NEXTREGA(REG_PALETTE_INDEX, first);
    fade(src, count, ZXN_READ_REG(REG_GLOBAL_TRANSPARENCY_COLOR));
    ZXN_NEXTREGA(REG_PALETTE_CONTROL, control);
    return SP_PAL_OK;
}
