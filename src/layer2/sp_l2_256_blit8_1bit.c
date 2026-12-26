#define SP_L2_INTERNAL
#include <stdint.h>
#include "layer2/layer2.h"

/* HL = the screen, DE = the source, C = the colour, B = the rows left. Each
 * source byte is one row: ADD A,A moves its bits into carry, leftmost first.
 * After a row, L goes back 8 and H on by one. When the row bits of H come to
 * 0, the block goes on in the next 16K part (port method) or 8K page (MMU
 * method); A holds its number outside the loop. */
void sp_l2_256_blit8_1bit(uint8_t x, uint8_t y, const uint8_t *src, uint8_t colour) __naked __preserves_regs(iyl,iyh) __z88dk_callee
{
    (void)x;
    (void)y;
    (void)src;
    (void)colour;
__asm
#ifndef SP_L2_IRQ_ON
    EXTERN  _z80_get_int_state
    EXTERN  _z80_set_int_state_fastcall
#endif
    ; Callee: the arguments come off the stack and the return address goes
    ; back where the last of them was.
    pop     bc                      ; BC = return address
    pop     hl                      ; L = x, H = y
    pop     de                      ; DE = src
    dec     sp
    pop     af                      ; A = colour
    push    bc
    ld      c,a
    push    hl
    push    de
    push    bc
#ifndef SP_L2_IRQ_ON
    call    _z80_get_int_state      ; L = interrupt state
    di
#endif
#ifndef SP_L2_MMU_METHOD
    ld      bc,#__IO_LAYER_2_CONFIG
    in      a,(c)
    and     a,#0xCF
    ld      h,a                     ; H = port 0x123B value to put back
    and     a,#0x02                 ; keep the display bit
    or      a,#0x01                 ; map Layer 2 for writes at 0x0000-0x3FFF
    out     (c),a
    pop     bc                      ; C = colour
    pop     de                      ; DE = src
    ex      (sp),hl                 ; L = x, H = y; what to put back on the stack
    ld      a,h
    rlca
    rlca
    and     a,#0x03
    or      a,#0x10                 ; a write that sets the 16K bank offset: part y / 64
    push    bc
    ld      bc,#__IO_LAYER_2_CONFIG
    out     (c),a
    pop     bc
    ex      af,af                  ; the part, for the crossing
    ld      a,h
    and     a,#0x3F
    ld      h,a                     ; HL = the top left pixel of the block in the part
#else
    ld      bc,#__IO_NEXTREG_REG
    ld      a,#0x50 + SP_L2_MMU_SLOT
    out     (c),a
    inc     b
    in      h,(c)                   ; H = page in the slot, to put back
    dec     b
    ld      a,#0x12
    out     (c),a
    inc     b
    in      a,(c)
    and     a,#0x7F
    add     a,a
    pop     bc                      ; C = colour
    pop     de                      ; DE = src
    ex      (sp),hl                 ; L = x, H = y; what to put back on the stack
    ld      b,a                     ; B = first 8K page of Layer 2
    ld      a,h
    rlca
    rlca
    rlca
    and     a,#0x07                 ; A = y / 32, the 8K page inside Layer 2
    add     a,b
    nextreg __REG_MMU0 + SP_L2_MMU_SLOT,a
    ex      af,af                  ; the page, for the crossing
    ld      a,h
    and     a,#0x1F
    or      a,#SP_L2_MMU_SLOT << 5
    ld      h,a                     ; HL = the top left pixel of the block in the slot
#endif
    ld      b,#8
sp_l2_256_b1_row:
    ld      a,(de)
    inc     de
    add     a,a
    jr      nc,sp_l2_256_b1_1
    ld      (hl),c
sp_l2_256_b1_1:
    inc     l
    add     a,a
    jr      nc,sp_l2_256_b1_2
    ld      (hl),c
sp_l2_256_b1_2:
    inc     l
    add     a,a
    jr      nc,sp_l2_256_b1_3
    ld      (hl),c
sp_l2_256_b1_3:
    inc     l
    add     a,a
    jr      nc,sp_l2_256_b1_4
    ld      (hl),c
sp_l2_256_b1_4:
    inc     l
    add     a,a
    jr      nc,sp_l2_256_b1_5
    ld      (hl),c
sp_l2_256_b1_5:
    inc     l
    add     a,a
    jr      nc,sp_l2_256_b1_6
    ld      (hl),c
sp_l2_256_b1_6:
    inc     l
    add     a,a
    jr      nc,sp_l2_256_b1_7
    ld      (hl),c
sp_l2_256_b1_7:
    inc     l
    add     a,a
    jr      nc,sp_l2_256_b1_8
    ld      (hl),c
sp_l2_256_b1_8:
    ld      a,l
    sub     a,#7
    ld      l,a                     ; back to column x
    inc     h                       ; the next row
    ld      a,h
#ifndef SP_L2_MMU_METHOD
    and     a,#0x3F
#else
    and     a,#0x1F
#endif
    jr      z,sp_l2_256_b1_part
    djnz    sp_l2_256_b1_row
sp_l2_256_b1_end:
    pop     hl                      ; H = port value or slot page, L = interrupt state
#ifndef SP_L2_MMU_METHOD
    ld      bc,#__IO_LAYER_2_CONFIG
    ld      a,#0x10
    out     (c),a                   ; 16K bank offset back to 0
    out     (c),h                   ; port 0x123B back
#else
    ld      a,h
    nextreg __REG_MMU0 + SP_L2_MMU_SLOT,a ; the slot page back
#endif
#ifdef SP_L2_IRQ_ON
    ret
#else
    jp      _z80_set_int_state_fastcall
#endif
sp_l2_256_b1_part:
    dec     b
    jr      z,sp_l2_256_b1_end      ; the block ends with the part
    ex      af,af
    inc     a
#ifndef SP_L2_MMU_METHOD
    push    bc
    ld      bc,#__IO_LAYER_2_CONFIG
    out     (c),a
    pop     bc
    ld      h,#0
#else
    nextreg __REG_MMU0 + SP_L2_MMU_SLOT,a
    ld      h,#SP_L2_MMU_SLOT << 5
#endif
    jr      sp_l2_256_b1_row
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

void sp_l2_256_blit8_1bit(uint8_t x, uint8_t y, const uint8_t *src, uint8_t colour) __z88dk_callee
{
    SP_L2_STATE;
    uint8_t r, c, bits, pg;
    uint8_t *p;

    SP_L2_BEGIN(IL2C_ENABLE_LOWER_16K);
    for (r = 0; r < 8; ++r, ++y) {
        pg = y >> 5;                                 // 8K page inside Layer 2
        SP_L2_PAGE(pg);
        p = SP_L2_PTR(pg, ((uint16_t)(y & 31) << 8) | x);
        bits = *src++;
        for (c = 0; c < 8; ++c, ++p, bits <<= 1)
            if (bits & 0x80)
                *p = colour;
    }
    SP_L2_END();
}
 */
