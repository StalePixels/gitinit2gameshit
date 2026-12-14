#define SP_L2_INTERNAL
#include <stdint.h>
#include "layer2/layer2.h"

/* The block turned by 180 degrees: the 256 source bytes are read from the
 * last to the first, so screen column c, row r shows source byte
 * 255 - (c*16 + r), which is source column 15 - c, row 15 - r.
 * The column copy is Z80N LDDX: it writes (DE) from (HL) only when the byte
 * is not A, then takes 1 from HL and adds 1 to DE. Inside a column B holds the
 * high byte of the screen address, IXH the top row, IXL the columns left
 * and IYL the next 16K part (port method) or 8K page (MMU method). C is set
 * to 16 for each column, so the 16 LDDX that count BC down leave B alone. */
void sp_l2_320_blit16_cols_masked_180(uint16_t x, uint8_t y, const uint8_t *src, uint8_t transparent) __naked __preserves_regs(iyl,iyh) __z88dk_callee
{
    (void)x;
    (void)y;
    (void)src;
    (void)transparent;
__asm
#ifndef SP_L2_IRQ_ON
    EXTERN  _z80_get_int_state
    EXTERN  _z80_set_int_state_fastcall
#endif
#ifndef SP_L2_MMU_METHOD
    ; Callee: the arguments come off the stack and the return address goes
    ; back where the last of them was.
    pop     bc                      ; BC = return address
    pop     de                      ; DE = x
    pop     hl                      ; L = y, H = low byte of src
    pop     af                      ; A = transparent, F = high byte of src
    push    bc
    push    ix
    push    iy
    push    af
    pop     iy                      ; IYH = transparent, IYL = high byte of src
    ld      a,l
    ld      ixh,a                   ; IXH = y
    ld      a,h
    ld      ixl,a                   ; IXL = low byte of src, until the loop
#ifndef SP_L2_IRQ_ON
    call    _z80_get_int_state      ; L = interrupt state
    di
#endif
    ld      bc,#__IO_LAYER_2_CONFIG
    in      a,(c)
    and     a,#0xCF
    ld      h,a                     ; H = port 0x123B value to put back
    push    hl
    and     a,#0x02                 ; keep the display bit
    or      a,#0x01                 ; map Layer 2 for writes at 0x0000-0x3FFF
    out     (c),a
    ld      a,e
    and     a,#0x3F
    ld      l,a                     ; L = column inside the 16K part
    ld      a,d
    add     a,a
    add     a,a
    ld      h,a
    ld      a,e
    rlca
    rlca
    and     a,#0x03
    or      a,h                     ; A = x / 64, the 16K part
    or      a,#0x10                 ; a write that sets the 16K bank offset
    out     (c),a
    inc     a
    ld      c,a                     ; C = the write for the next part
    ld      b,l                     ; B = column inside the 16K part
    ld      a,ixl
    ld      l,a
    ld      a,iyl
    ld      h,a                     ; HL = src
    ld      de,#255
    add     hl,de                   ; HL = src + 255, read backwards
    ld      a,c
    ld      iyl,a                   ; IYL = the next part or page
    ld      ixl,#16                 ; IXL = columns
    ld      a,iyh                   ; A = transparent
sp_l2_cbm180_col:
    ld      d,b
    ld      e,ixh
    ld      c,#16
    lddx
    lddx
    lddx
    lddx
    lddx
    lddx
    lddx
    lddx
    lddx
    lddx
    lddx
    lddx
    lddx
    lddx
    lddx
    lddx
    inc     b
    bit     6,b
    jr      z,sp_l2_cbm180_next
    ld      e,a                     ; past column 63: the next 16K part
    ld      a,iyl
    ld      bc,#__IO_LAYER_2_CONFIG
    out     (c),a
    ld      b,#0
    ld      a,e
sp_l2_cbm180_next:
    dec     ixl
    jr      nz,sp_l2_cbm180_col
    pop     hl
    pop     iy
    pop     ix
    ld      bc,#__IO_LAYER_2_CONFIG
    ld      a,#0x10
    out     (c),a                   ; 16K bank offset back to 0
    out     (c),h                   ; port 0x123B back
#ifdef SP_L2_IRQ_ON
    ret
#else
    jp      _z80_set_int_state_fastcall
#endif
#else
    ; Callee: the arguments come off the stack and the return address goes
    ; back where the last of them was.
    pop     bc                      ; BC = return address
    pop     de                      ; DE = x
    pop     hl                      ; L = y, H = low byte of src
    pop     af                      ; A = transparent, F = high byte of src
    push    bc
    push    ix
    push    iy
    push    af
    pop     iy                      ; IYH = transparent, IYL = high byte of src
    ld      a,l
    ld      ixh,a                   ; IXH = y
    ld      a,h
    ld      ixl,a                   ; IXL = low byte of src, until the loop
#ifndef SP_L2_IRQ_ON
    call    _z80_get_int_state      ; L = interrupt state
    di
#endif
    ld      bc,#__IO_NEXTREG_REG
    ld      a,#0x50 + SP_L2_MMU_SLOT
    out     (c),a
    inc     b
    in      a,(c)
    ld      h,a                     ; H = page in the slot, to put back
    push    hl
    dec     b
    ld      a,#0x12
    out     (c),a
    inc     b
    in      a,(c)
    and     a,#0x7F
    add     a,a
    ld      c,a                     ; C = first 8K page of Layer 2
    ld      a,d
    add     a,a
    add     a,a
    add     a,a
    ld      b,a
    ld      a,e
    rlca
    rlca
    rlca
    and     a,#0x07
    or      a,b                     ; A = x / 32, the 8K page inside Layer 2
    add     a,c
    nextreg __REG_MMU0 + SP_L2_MMU_SLOT,a
    inc     a
    ld      c,a                     ; C = the next page
    ld      a,e
    and     a,#0x1F
    or      a,#SP_L2_MMU_SLOT << 5
    ld      b,a                     ; B = high byte of the column in the slot
    ld      a,ixl
    ld      l,a
    ld      a,iyl
    ld      h,a                     ; HL = src
    ld      de,#255
    add     hl,de                   ; HL = src + 255, read backwards
    ld      a,c
    ld      iyl,a                   ; IYL = the next part or page
    ld      ixl,#16                 ; IXL = columns
    ld      a,iyh                   ; A = transparent
sp_l2_cbm180_col:
    ld      d,b
    ld      e,ixh
    ld      c,#16
    lddx
    lddx
    lddx
    lddx
    lddx
    lddx
    lddx
    lddx
    lddx
    lddx
    lddx
    lddx
    lddx
    lddx
    lddx
    lddx
    inc     b
    ld      e,a
    ld      a,b
    and     a,#0x1F
    ld      a,e
    jr      nz,sp_l2_cbm180_next
    ld      a,iyl                   ; past column 31 of the page: the next page
    nextreg __REG_MMU0 + SP_L2_MMU_SLOT,a
    ld      a,b
    sub     a,#0x20
    ld      b,a
    ld      a,e
sp_l2_cbm180_next:
    dec     ixl
    jr      nz,sp_l2_cbm180_col
    pop     hl
    pop     iy
    pop     ix
    ld      a,h
    nextreg __REG_MMU0 + SP_L2_MMU_SLOT,a ; the slot page back
#ifdef SP_L2_IRQ_ON
    ret
#else
    jp      _z80_set_int_state_fastcall
#endif
#endif
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

void sp_l2_320_blit16_cols_masked_180(uint16_t x, uint8_t y, const uint8_t *src, uint8_t transparent) __z88dk_callee
{
    SP_L2_STATE;
    uint8_t c, r, pg;
    uint16_t px;
    uint8_t *p;

    src += 255;                                      // read from the last byte back

    SP_L2_BEGIN(IL2C_ENABLE_LOWER_16K);
    for (c = 0; c < 16; ++c) {
        px = x + c;
        pg = (uint8_t)(px / 32);                     // 8K page inside Layer 2
        SP_L2_PAGE(pg);
        p = SP_L2_PTR(pg, ((px % 32) << 8) | y);     // the column's top pixel
        for (r = 0; r < 16; ++r) {
            if (*src != transparent)
                *p = *src;
            --src;
            ++p;
        }
    }
    SP_L2_END();
}
 */
