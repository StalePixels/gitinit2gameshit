#define SP_L2_INTERNAL
#include <stdint.h>
#include <arch/zxn.h>
#include <z80.h>
#include <intrinsic.h>
#include "layer2/layer2.h"
#include "dma/dma.h"

/* sp_l2_256_blit16_dma with the row loop unrolled: the same DMA program,
 * the same seven OUT for each row, and no loop counter or jump between
 * rows. The 16 rows are one sequence of code that ends with RET. A run of
 * n rows enters the sequence at row 16 - n, at the address
 * sp_l2_256_b16dl_rows + (16 - n) * the size of one row (MUL). A block
 * that stays in one 16K part (port method) or 8K page (MMU method) calls
 * the sequence once from row 0. A block that crosses into the next part or
 * page, at any row, calls it twice: once for the rows before the edge,
 * then, after the part or page is changed, once for the rows past it. */
void sp_l2_256_blit16_dma_lg(uint8_t x, uint8_t y, const uint8_t *src) __naked __preserves_regs(iyl,iyh) __z88dk_callee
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
    push    hl
    ld      hl,#sp_l2_256_b16dl_prog
    ld      bc,#0x0A00 | __IO_DMA   ; 10 bytes to port 0x6B
    otir                            ; the fixed program
    pop     hl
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
    ld      c,#0x6B
    ld      a,#0xA5                 ; WR4: continuous, port B address low byte follows
    out     (c),a
    out     (c),e                   ; port B address low byte = x
    ld      a,d
    and     a,#0x3F
    ld      d,a                     ; D = the row of the block top in the part
    sub     a,#0x31
    jr      nc,sp_l2_256_b16dl_two  ; rows 49-63: the block goes on into the next part
    call    sp_l2_256_b16dl_all     ; all 16 rows in this part
sp_l2_256_b16dl_end:
    ld      a,#0xBF                 ; SP_DMA_READ_STATUS
    out     (c),a
    in      a,(c)
    and     a,#0x20                 ; SP_DMA_STATUS_NOT_END: 0 at the end of the block
    jr      nz,sp_l2_256_b16dl_end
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
sp_l2_256_b16dl_two:
    inc     a                       ; A = rows in the next part, 1-15: the first row of this run
    push    bc                      ; B = the write for the next part
    push    af
    call    sp_l2_256_b16dl_from    ; the rows in this part
    pop     af
    neg
    add     a,#16
    ld      e,a                     ; E = rows in this part: the first row of the next run
    pop     af                      ; A = the write for the next part
    ld      bc,#__IO_LAYER_2_CONFIG
    out     (c),a
    ld      c,#0x6B
    ld      d,#0                    ; row 0 of the next part
    ld      a,e
    call    sp_l2_256_b16dl_from    ; the rows in the next part
    jr      sp_l2_256_b16dl_end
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
    ld      c,#0x6B
    ld      a,#0xA5                 ; WR4: continuous, port B address low byte follows
    out     (c),a
    out     (c),e                   ; port B address low byte = x
    ld      a,d
    and     a,#0x1F
    or      a,#SP_L2_MMU_SLOT << 5
    ld      d,a                     ; D = high byte of the block top in the slot
    and     a,#0x1F
    sub     a,#0x11
    jr      nc,sp_l2_256_b16dl_two  ; rows 17-31: the block goes on into the next page
    call    sp_l2_256_b16dl_all     ; all 16 rows in this page
sp_l2_256_b16dl_end:
    ld      a,#0xBF                 ; SP_DMA_READ_STATUS
    out     (c),a
    in      a,(c)
    and     a,#0x20                 ; SP_DMA_STATUS_NOT_END: 0 at the end of the block
    jr      nz,sp_l2_256_b16dl_end
    pop     hl                      ; H = slot page, L = interrupt state
    ld      a,h
    nextreg __REG_MMU0 + SP_L2_MMU_SLOT,a ; the slot page back
#ifdef SP_L2_IRQ_ON
    ret
#else
    jp      _z80_set_int_state_fastcall
#endif
sp_l2_256_b16dl_two:
    inc     a                       ; A = rows in the next page, 1-15: the first row of this run
    push    bc                      ; B = the next page
    push    af
    call    sp_l2_256_b16dl_from    ; the rows in this page
    pop     af
    neg
    add     a,#16
    ld      e,a                     ; E = rows in this page: the first row of the next run
    pop     af                      ; A = the next page
    nextreg __REG_MMU0 + SP_L2_MMU_SLOT,a
    ld      a,d
    sub     a,#0x20
    ld      d,a                     ; row 0 of the next page
    ld      a,e
    call    sp_l2_256_b16dl_from    ; the rows in the next page
    jr      sp_l2_256_b16dl_end
#endif
    ; The rows from row A (0-15) to row 15 of the sequence, from HL to row D
    ; of the screen, column x. C = 0x6B. The address of that row goes on the
    ; stack, and RET jumps to it; the RET at the end of the rows returns to
    ; the caller.
sp_l2_256_b16dl_from:
    ld      e,a
    ld      a,d                     ; A = D, kept over the MUL
    ld      d,#sp_l2_256_b16dl_row1 - sp_l2_256_b16dl_row0
    mul     d,e                     ; DE = A * the size of one row
    push    hl
    ld      hl,#sp_l2_256_b16dl_rows
    add     hl,de
    ex      (sp),hl                 ; HL = src; the address of the first row on the stack
    ld      d,a
    ld      b,#0xCF                 ; load
    ld      e,#0x87                 ; enable
    ret
    ; All 16 rows.
sp_l2_256_b16dl_all:
    ld      b,#0xCF                 ; load
    ld      e,#0x87                 ; enable
sp_l2_256_b16dl_rows:
sp_l2_256_b16dl_row0:
    ld      a,#0x1D                 ; WR0: A to B, port A address follows
    out     (c),a
    out     (c),l
    out     (c),h
    ld      a,#0xA9                 ; WR4: continuous, port B address high byte follows
    out     (c),a
    out     (c),d
    out     (c),b                   ; load
    out     (c),e                   ; enable: the DMA copies the row
    ld      a,#16
    add     hl,a                    ; the next source row
    inc     d                       ; the next screen row
sp_l2_256_b16dl_row1:
    ld      a,#0x1D                 ; WR0: A to B, port A address follows
    out     (c),a
    out     (c),l
    out     (c),h
    ld      a,#0xA9                 ; WR4: continuous, port B address high byte follows
    out     (c),a
    out     (c),d
    out     (c),b                   ; load
    out     (c),e                   ; enable: the DMA copies the row
    ld      a,#16
    add     hl,a                    ; the next source row
    inc     d                       ; the next screen row
    ld      a,#0x1D                 ; WR0: A to B, port A address follows
    out     (c),a
    out     (c),l
    out     (c),h
    ld      a,#0xA9                 ; WR4: continuous, port B address high byte follows
    out     (c),a
    out     (c),d
    out     (c),b                   ; load
    out     (c),e                   ; enable: the DMA copies the row
    ld      a,#16
    add     hl,a                    ; the next source row
    inc     d                       ; the next screen row
    ld      a,#0x1D                 ; WR0: A to B, port A address follows
    out     (c),a
    out     (c),l
    out     (c),h
    ld      a,#0xA9                 ; WR4: continuous, port B address high byte follows
    out     (c),a
    out     (c),d
    out     (c),b                   ; load
    out     (c),e                   ; enable: the DMA copies the row
    ld      a,#16
    add     hl,a                    ; the next source row
    inc     d                       ; the next screen row
    ld      a,#0x1D                 ; WR0: A to B, port A address follows
    out     (c),a
    out     (c),l
    out     (c),h
    ld      a,#0xA9                 ; WR4: continuous, port B address high byte follows
    out     (c),a
    out     (c),d
    out     (c),b                   ; load
    out     (c),e                   ; enable: the DMA copies the row
    ld      a,#16
    add     hl,a                    ; the next source row
    inc     d                       ; the next screen row
    ld      a,#0x1D                 ; WR0: A to B, port A address follows
    out     (c),a
    out     (c),l
    out     (c),h
    ld      a,#0xA9                 ; WR4: continuous, port B address high byte follows
    out     (c),a
    out     (c),d
    out     (c),b                   ; load
    out     (c),e                   ; enable: the DMA copies the row
    ld      a,#16
    add     hl,a                    ; the next source row
    inc     d                       ; the next screen row
    ld      a,#0x1D                 ; WR0: A to B, port A address follows
    out     (c),a
    out     (c),l
    out     (c),h
    ld      a,#0xA9                 ; WR4: continuous, port B address high byte follows
    out     (c),a
    out     (c),d
    out     (c),b                   ; load
    out     (c),e                   ; enable: the DMA copies the row
    ld      a,#16
    add     hl,a                    ; the next source row
    inc     d                       ; the next screen row
    ld      a,#0x1D                 ; WR0: A to B, port A address follows
    out     (c),a
    out     (c),l
    out     (c),h
    ld      a,#0xA9                 ; WR4: continuous, port B address high byte follows
    out     (c),a
    out     (c),d
    out     (c),b                   ; load
    out     (c),e                   ; enable: the DMA copies the row
    ld      a,#16
    add     hl,a                    ; the next source row
    inc     d                       ; the next screen row
    ld      a,#0x1D                 ; WR0: A to B, port A address follows
    out     (c),a
    out     (c),l
    out     (c),h
    ld      a,#0xA9                 ; WR4: continuous, port B address high byte follows
    out     (c),a
    out     (c),d
    out     (c),b                   ; load
    out     (c),e                   ; enable: the DMA copies the row
    ld      a,#16
    add     hl,a                    ; the next source row
    inc     d                       ; the next screen row
    ld      a,#0x1D                 ; WR0: A to B, port A address follows
    out     (c),a
    out     (c),l
    out     (c),h
    ld      a,#0xA9                 ; WR4: continuous, port B address high byte follows
    out     (c),a
    out     (c),d
    out     (c),b                   ; load
    out     (c),e                   ; enable: the DMA copies the row
    ld      a,#16
    add     hl,a                    ; the next source row
    inc     d                       ; the next screen row
    ld      a,#0x1D                 ; WR0: A to B, port A address follows
    out     (c),a
    out     (c),l
    out     (c),h
    ld      a,#0xA9                 ; WR4: continuous, port B address high byte follows
    out     (c),a
    out     (c),d
    out     (c),b                   ; load
    out     (c),e                   ; enable: the DMA copies the row
    ld      a,#16
    add     hl,a                    ; the next source row
    inc     d                       ; the next screen row
    ld      a,#0x1D                 ; WR0: A to B, port A address follows
    out     (c),a
    out     (c),l
    out     (c),h
    ld      a,#0xA9                 ; WR4: continuous, port B address high byte follows
    out     (c),a
    out     (c),d
    out     (c),b                   ; load
    out     (c),e                   ; enable: the DMA copies the row
    ld      a,#16
    add     hl,a                    ; the next source row
    inc     d                       ; the next screen row
    ld      a,#0x1D                 ; WR0: A to B, port A address follows
    out     (c),a
    out     (c),l
    out     (c),h
    ld      a,#0xA9                 ; WR4: continuous, port B address high byte follows
    out     (c),a
    out     (c),d
    out     (c),b                   ; load
    out     (c),e                   ; enable: the DMA copies the row
    ld      a,#16
    add     hl,a                    ; the next source row
    inc     d                       ; the next screen row
    ld      a,#0x1D                 ; WR0: A to B, port A address follows
    out     (c),a
    out     (c),l
    out     (c),h
    ld      a,#0xA9                 ; WR4: continuous, port B address high byte follows
    out     (c),a
    out     (c),d
    out     (c),b                   ; load
    out     (c),e                   ; enable: the DMA copies the row
    ld      a,#16
    add     hl,a                    ; the next source row
    inc     d                       ; the next screen row
    ld      a,#0x1D                 ; WR0: A to B, port A address follows
    out     (c),a
    out     (c),l
    out     (c),h
    ld      a,#0xA9                 ; WR4: continuous, port B address high byte follows
    out     (c),a
    out     (c),d
    out     (c),b                   ; load
    out     (c),e                   ; enable: the DMA copies the row
    ld      a,#16
    add     hl,a                    ; the next source row
    inc     d                       ; the next screen row
    ld      a,#0x1D                 ; WR0: A to B, port A address follows
    out     (c),a
    out     (c),l
    out     (c),h
    ld      a,#0xA9                 ; WR4: continuous, port B address high byte follows
    out     (c),a
    out     (c),d
    out     (c),b                   ; load
    out     (c),e                   ; enable: the DMA copies the row
    ld      a,#16
    add     hl,a                    ; the next source row
    inc     d                       ; the next screen row
    ret
sp_l2_256_b16dl_prog:
    defb    0x83                    ; disable DMA
    defb    0x65, 0x10, 0x00        ; WR0: A to B, length 16
    defb    0x54, 0x02              ; WR1: port A memory, counts up; cycle length 2
    defb    0x50, 0x22, 0x00        ; WR2: port B memory, counts up; cycle length 2, prescaler 0
    defb    0x82                    ; WR5: stop at end of block
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled. C has no jump into a
 * written-out sequence of rows, so the loop stands for the 16 rows.

void sp_l2_256_blit16_dma_lg(uint8_t x, uint8_t y, const uint8_t *src) __z88dk_callee
{
    uint8_t prog[] = {
        D_DISABLE_DMA,
        D_WR0 | D_WR0_X56_LEN | D_WR0_TRANSFER_A_TO_B, 16, 0,  // length 16
        D_WR1_A_IS_MEM_INC | D_WR1_X6_A_TIMING, D_WR1X6_A_CLEN_2,
        D_WR2_B_IS_MEM_INC | D_WR2_X6_B_TIMING, D_WR2X6_B_CLEN_2 | D_WR2X6_X5_PRESCALAR, 0,
        D_WR5 | D_WR5_STOP,
    };
    SP_L2_STATE;
    uint8_t r, pg, py;
    uint8_t *dst;

    SP_L2_BEGIN(IL2C_ENABLE_LOWER_16K);
    z80_otir(prog, __IO_DMA, sizeof(prog));
    z80_outp(__IO_DMA, D_WR4 | D_WR4_CONT | D_WR4_X2_B_START_L);
    z80_outp(__IO_DMA, x);
    for (r = 0; r < 16; ++r) {
        py = y + r;
        pg = py >> 5;                                // 8K page inside Layer 2
        SP_L2_PAGE(pg);
        dst = SP_L2_PTR(pg, ((uint16_t)(py & 31) << 8) | x);
        z80_outp(__IO_DMA, D_WR0 | D_WR0_X34_A_START | D_WR0_TRANSFER_A_TO_B);
        z80_outp(__IO_DMA, (uint8_t)(uint16_t)src);
        z80_outp(__IO_DMA, (uint8_t)((uint16_t)src >> 8));
        z80_outp(__IO_DMA, D_WR4 | D_WR4_CONT | D_WR4_X3_B_START_H);
        z80_outp(__IO_DMA, (uint8_t)((uint16_t)dst >> 8));
        z80_outp(__IO_DMA, D_LOAD);
        z80_outp(__IO_DMA, D_ENABLE_DMA);
        src += 16;
    }
    // Wait for the end of the block: status bit 5 is 0 once it is reached.
    do {
        z80_outp(__IO_DMA, SP_DMA_READ_STATUS);
    } while (z80_inp(__IO_DMA) & SP_DMA_STATUS_NOT_END);
    SP_L2_END();
}
 */
