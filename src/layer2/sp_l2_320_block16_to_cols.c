#include <stdint.h>
#include "layer2/layer2.h"

/* dst[c*16 + r] = src[r*16 + c]: source column c becomes 16 bytes in a row,
 * which is the order of one screen column in 320x256 mode. A column is 16
 * reads 16 bytes apart (BC = 16); after it HL is 256 past the column top,
 * so DEC H and INC HL give the top of the next column. IXL counts the
 * columns. */
void sp_l2_320_block16_to_cols(uint8_t *dst, const uint8_t *src) __naked __preserves_regs(iyl,iyh) __z88dk_callee
{
    (void)dst;
    (void)src;
__asm
    pop     bc                      ; BC = return address
    pop     de                      ; DE = dst
    pop     hl                      ; HL = src
    push    bc                      ; callee: the arguments are gone
    push    ix
    ld      bc,#16
    ld      ixl,#16
sp_l2_b2c_col:
    ld      a,(hl)
    ld      (de),a
    inc     de
    add     hl,bc
    ld      a,(hl)
    ld      (de),a
    inc     de
    add     hl,bc
    ld      a,(hl)
    ld      (de),a
    inc     de
    add     hl,bc
    ld      a,(hl)
    ld      (de),a
    inc     de
    add     hl,bc
    ld      a,(hl)
    ld      (de),a
    inc     de
    add     hl,bc
    ld      a,(hl)
    ld      (de),a
    inc     de
    add     hl,bc
    ld      a,(hl)
    ld      (de),a
    inc     de
    add     hl,bc
    ld      a,(hl)
    ld      (de),a
    inc     de
    add     hl,bc
    ld      a,(hl)
    ld      (de),a
    inc     de
    add     hl,bc
    ld      a,(hl)
    ld      (de),a
    inc     de
    add     hl,bc
    ld      a,(hl)
    ld      (de),a
    inc     de
    add     hl,bc
    ld      a,(hl)
    ld      (de),a
    inc     de
    add     hl,bc
    ld      a,(hl)
    ld      (de),a
    inc     de
    add     hl,bc
    ld      a,(hl)
    ld      (de),a
    inc     de
    add     hl,bc
    ld      a,(hl)
    ld      (de),a
    inc     de
    add     hl,bc
    ld      a,(hl)
    ld      (de),a
    inc     de
    add     hl,bc
    dec     h
    inc     hl
    dec     ixl
    jr      nz,sp_l2_b2c_col
    pop     ix
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

void sp_l2_320_block16_to_cols(uint8_t *dst, const uint8_t *src) __z88dk_callee
{
    uint8_t c, r;

    for (c = 0; c < 16; ++c)
        for (r = 0; r < 16; ++r)
            *dst++ = src[r * 16 + c];
}
 */
