#define SP_L2_INTERNAL
#include <stdint.h>
#include "layer2/layer2.h"

/* Which nibbles column() moves: the source nibble, then the screen nibble. */
#define COL_HI_HI  0
#define COL_HI_LO  1
#define COL_LO_HI  2
#define COL_LO_LO  3

/* One screen column of pixels: 16 source nibbles, each 8 bytes after the
 * one before, to one nibble of 16 screen bytes in a row. The source nibble
 * is compared with t where it is in the source byte: t is transparent in
 * bits 7:4 for a source nibble in bits 7:4, in bits 3:0 for the other.
 * The nibble is then moved to the screen nibble, and ((v ^ m) AND k) ^ m
 * puts it into the screen byte m: v in the bits of k, m's own bits in the
 * others. HL holds p, DE s, B the rows left and C t. */
static void column(uint8_t *p, const uint8_t *s, uint8_t t, uint8_t which) __naked __preserves_regs(iyl,iyh) __z88dk_callee
{
    (void)p;
    (void)s;
    (void)t;
    (void)which;
__asm
    pop     bc                      ; BC = return address
    pop     hl                      ; HL = p
    pop     de                      ; DE = s
    pop     af                      ; A = which, F = t
    push    bc                      ; callee: the arguments are gone
    push    af
    pop     bc                      ; C = t
    ld      b,#16
    or      a,a
    jr      z,sp_l2_640_col_hh
    dec     a
    jr      z,sp_l2_640_col_hl
    dec     a
    jr      z,sp_l2_640_col_lh
sp_l2_640_col_ll:
    ld      a,(de)
    and     a,#0x0F
    cp      a,c
    jr      z,sp_l2_640_col_ll_skip
    xor     a,(hl)
    and     a,#0x0F
    xor     a,(hl)
    ld      (hl),a
sp_l2_640_col_ll_skip:
    ld      a,#8
    add     de,a
    inc     hl
    djnz    sp_l2_640_col_ll
    ret
sp_l2_640_col_hh:
    ld      a,(de)
    and     a,#0xF0
    cp      a,c
    jr      z,sp_l2_640_col_hh_skip
    xor     a,(hl)
    and     a,#0xF0
    xor     a,(hl)
    ld      (hl),a
sp_l2_640_col_hh_skip:
    ld      a,#8
    add     de,a
    inc     hl
    djnz    sp_l2_640_col_hh
    ret
sp_l2_640_col_hl:
    ld      a,(de)
    and     a,#0xF0
    cp      a,c
    jr      z,sp_l2_640_col_hl_skip
    swap    a
    xor     a,(hl)
    and     a,#0x0F
    xor     a,(hl)
    ld      (hl),a
sp_l2_640_col_hl_skip:
    ld      a,#8
    add     de,a
    inc     hl
    djnz    sp_l2_640_col_hl
    ret
sp_l2_640_col_lh:
    ld      a,(de)
    and     a,#0x0F
    cp      a,c
    jr      z,sp_l2_640_col_lh_skip
    swap    a
    xor     a,(hl)
    and     a,#0xF0
    xor     a,(hl)
    ld      (hl),a
sp_l2_640_col_lh_skip:
    ld      a,#8
    add     de,a
    inc     hl
    djnz    sp_l2_640_col_lh
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

static void column(uint8_t *p, const uint8_t *s, uint8_t t, uint8_t which) __z88dk_callee
{
    uint8_t r, v;

    for (r = 0; r < 16; ++r) {
        // the source nibble, where it is in the source byte
        v = (which & 2) ? (*s & 0x0F) : (*s & 0xF0);
        if (v != t) {
            if (which & 1) {                 // to the screen's bits 3:0
                if (!(which & 2))
                    v >>= 4;
                *p = (*p & 0xF0) | v;
            } else {                         // to the screen's bits 7:4
                if (which & 2)
                    v <<= 4;
                *p = (*p & 0x0F) | v;
            }
        }
        s += 8;
        ++p;
    }
}
 */

void sp_l2_640_blit16_masked(uint16_t x, uint8_t y, const uint8_t *src, uint8_t transparent)
{
    SP_L2_STATE;
    uint8_t c, pg, col, t_hi, which;
    uint16_t px;

    transparent &= 0x0F;
    t_hi = transparent << 4;

    /* Each screen byte holds two pixels and is read back, so reads are mapped too. */
    SP_L2_BEGIN(SP_L2_PORT_READ_ENABLE | IL2C_ENABLE_LOWER_16K);
    for (c = 0; c < 16; ++c) {
        px = x + c;
        pg = (uint8_t)(px >> 6);
        SP_L2_PAGE(pg);
        col = (uint8_t)((uint8_t)px >> 1) & 31;   /* byte column inside the 8K page */
        /* Even c is the source's bits 7:4, even px the screen's bits 7:4. */
        which = (uint8_t)((c & 1) << 1) | ((uint8_t)px & 1);
        column(SP_L2_PTR(pg, ((uint16_t)col << 8) | y), src + (c >> 1),
               (c & 1) ? transparent : t_hi, which);
    }
    SP_L2_END();
}
