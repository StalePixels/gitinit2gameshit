#define SP_L2_INTERNAL
#include <stdint.h>
#include <string.h>
#include "layer2/layer2.h"

/* One screen row at a time: row r of the block is the 16 bytes at
 * src + r*16, copied with 16 LDI to row y+r from column x. The source is
 * one run, so HL only counts up. After each row, DE moves on by the
 * screen's 256 bytes less the 16 that the LDI have added (ADD DE,A with
 * A = 240; it changes no flag). BC counts the bytes left in the 16K part
 * (port method) or 8K page (MMU method), so the P/V flag of the last LDI
 * of a row ends the loop. A block crosses into the next part or page at
 * most once: the rows past the edge are a second run of the loop. */
void sp_l2_256_blit16(uint8_t x, uint8_t y, const uint8_t *src) __naked __preserves_regs(iyl,iyh) __z88dk_callee
{
    (void)x;
    (void)y;
    (void)src;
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
    push    bc
    push    de
    push    hl
#ifndef SP_L2_IRQ_ON
    call    _z80_get_int_state      ; L = interrupt state
    di
#endif
#ifndef SP_L2_MMU_METHOD
    ld      bc,#__IO_LAYER_2_CONFIG
    in      a,(c)
    and     a,#0xCF
    ld      h,a                     ; H = port 0x123B value to put back
    pop     de                      ; E = x, D = y
    ex      (sp),hl                 ; HL = src; the port value and interrupt state on the stack
    and     a,#0x02                 ; keep the display bit
    or      a,#0x01                 ; map Layer 2 for writes at 0x0000-0x3FFF
    out     (c),a
    ld      a,d
    rlca
    rlca
    and     a,#0x03
    or      a,#0x10                 ; a write that sets the 16K bank offset: part y / 64
    out     (c),a
    inc     a
    ld      b,a                     ; B = the write for the next part
    ld      a,d
    and     a,#0x3F
    ld      d,a                     ; DE = the top left pixel of the block in the part
    sub     a,#0x31
    jr      nc,sp_l2_256_b16_two    ; rows 49-63: the block goes on into the next part
    ld      bc,#0x0100              ; all 16 rows in this part
    call    sp_l2_256_b16_rows
    jr      sp_l2_256_b16_end
sp_l2_256_b16_two:
    inc     a                       ; A = rows in the next part, 1-15
    swapnib                         ; A = their bytes, rows * 16
    ld      c,a
    push    bc                      ; B = the write for the next part, C = bytes in it
    neg                             ; A = bytes in this part
    ld      c,a
    ld      b,#0
    call    sp_l2_256_b16_rows
    ex      (sp),hl                 ; H = the write for the next part, L = bytes; src on the stack
    ld      bc,#__IO_LAYER_2_CONFIG
    out     (c),h
    ld      c,l
    ld      b,#0
    pop     hl                      ; HL = src
    ld      d,#0                    ; DE = row 0 of the next part, column x
    call    sp_l2_256_b16_rows
sp_l2_256_b16_end:
    pop     hl                      ; H = port value, L = interrupt state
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
    ld      bc,#__IO_NEXTREG_REG
    ld      a,#0x50 + SP_L2_MMU_SLOT
    out     (c),a
    inc     b
    in      a,(c)
    ld      h,a                     ; H = page in the slot, to put back
    dec     b
    ld      a,#0x12
    out     (c),a
    inc     b
    in      a,(c)
    and     a,#0x7F
    add     a,a
    ld      b,a                     ; B = first 8K page of Layer 2
    pop     de                      ; E = x, D = y
    ex      (sp),hl                 ; HL = src; the slot page and interrupt state on the stack
    ld      a,d
    rlca
    rlca
    rlca
    and     a,#0x07                 ; A = y / 32, the 8K page inside Layer 2
    add     a,b
    nextreg __REG_MMU0 + SP_L2_MMU_SLOT,a
    inc     a
    ld      b,a                     ; B = the next page
    ld      a,d
    and     a,#0x1F
    or      a,#SP_L2_MMU_SLOT << 5
    ld      d,a                     ; DE = the top left pixel of the block in the slot
    and     a,#0x1F
    sub     a,#0x11
    jr      nc,sp_l2_256_b16_two    ; rows 17-31: the block goes on into the next page
    ld      bc,#0x0100              ; all 16 rows in this page
    call    sp_l2_256_b16_rows
    jr      sp_l2_256_b16_end
sp_l2_256_b16_two:
    inc     a                       ; A = rows in the next page, 1-15
    swapnib                         ; A = their bytes, rows * 16
    ld      c,a
    push    bc                      ; B = the next page, C = bytes in it
    neg                             ; A = bytes in this page
    ld      c,a
    ld      b,#0
    call    sp_l2_256_b16_rows
    ex      (sp),hl                 ; H = the next page, L = bytes; src on the stack
    ld      a,h
    nextreg __REG_MMU0 + SP_L2_MMU_SLOT,a
    ld      c,l
    ld      b,#0
    pop     hl                      ; HL = src
    ld      a,d
    sub     a,#0x20
    ld      d,a                     ; DE = row 0 of the next page, column x
    call    sp_l2_256_b16_rows
sp_l2_256_b16_end:
    pop     hl                      ; H = slot page, L = interrupt state
    ld      a,h
    nextreg __REG_MMU0 + SP_L2_MMU_SLOT,a ; the slot page back
#ifdef SP_L2_IRQ_ON
    ret
#else
    jp      _z80_set_int_state_fastcall
#endif
#endif
    ; BC bytes of rows, 16 per row, from HL to DE.
sp_l2_256_b16_rows:
    ld      a,#240
sp_l2_256_b16_row:
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    add     de,a                    ; the next row: 240 + the 16 that the LDI added
    jp      pe,sp_l2_256_b16_row    ; P/V is set while BC is not 0
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

void sp_l2_256_blit16(uint8_t x, uint8_t y, const uint8_t *src) __z88dk_callee
{
    SP_L2_STATE;
    uint8_t r, pg, py;

    SP_L2_BEGIN(IL2C_ENABLE_LOWER_16K);
    for (r = 0; r < 16; ++r) {
        py = y + r;
        pg = py >> 5;                                // 8K page inside Layer 2
        SP_L2_PAGE(pg);
        memcpy(SP_L2_PTR(pg, ((uint16_t)(py & 31) << 8) | x), src, 16);
        src += 16;
    }
    SP_L2_END();
}
 */
