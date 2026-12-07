#include <stdint.h>
#include "layer2/layer2.h"

/* Each 256-byte block as sp_l2_320_block16_to_cols: dst[c*16 + r] =
 * src[r*16 + c]. The blocks follow each other in src and in dst. A column
 * is 16 reads 16 bytes apart (BC = 16); after it HL is 256 past the column
 * top, so DEC H and INC HL give the top of the next column. After 16
 * columns HL is 16 past the block, and 240 more is the next block. IXL
 * counts the columns and IXH the blocks. */
void sp_l2_320_blocks16_to_cols(uint8_t *dst, const uint8_t *src, uint8_t count) __naked __preserves_regs(iyl,iyh) __z88dk_callee
{
    (void)dst;
    (void)src;
    (void)count;
__asm
    pop     bc                      ; BC = return address
    pop     de                      ; DE = dst
    pop     hl                      ; HL = src
    dec     sp
    pop     af                      ; A = count, the one byte left
    push    bc                      ; callee: the arguments are gone
    push    ix
    ld      ixh,a
sp_l2_bs2c_block:
    ld      bc,#16
    ld      ixl,#16
sp_l2_bs2c_col:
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
    jr      nz,sp_l2_bs2c_col
    ld      c,#240
    add     hl,bc                   ; HL = the next block
    dec     ixh
    jr      nz,sp_l2_bs2c_block
    pop     ix
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

void sp_l2_320_blocks16_to_cols(uint8_t *dst, const uint8_t *src, uint8_t count) __z88dk_callee
{
    uint8_t c, r;

    do {                    // a count of 0 converts 256 blocks
        for (c = 0; c < 16; ++c)
            for (r = 0; r < 16; ++r)
                *dst++ = src[r * 16 + c];
        src += 256;
    } while (--count);
}
 */
