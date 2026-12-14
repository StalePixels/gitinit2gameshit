#define SP_L2_INTERNAL
#include <stdint.h>
#include <arch/zxn.h>
#include <z80.h>
#include <intrinsic.h>
#include "layer2/layer2.h"
#include "dma/dma.h"

/* The zxnDMA copies the block one screen column at a time. In 320x256 mode
 * a screen column is 256 bytes in a row in Layer 2 memory, so the 16 pixels
 * of a block's column are 16 bytes in a row, and the source holds the block
 * in column order: each column is one transfer of 16 bytes. A fixed program
 * is sent once: length 16, both ports memory counting up with a cycle
 * length of 2, no prescaler, stop at the end of the block, and the low byte
 * of the screen address (y), which every column shares. Then each column
 * sends only what changes: the source address (WR0), the high byte of the
 * screen address (WR4), load and enable. The constants load and enable stay
 * in B and E, so a column is seven OUT. The port is decoded on its low byte
 * only, so B can hold a constant. In continuous mode the DMA holds the CPU
 * from the enable until the column is copied, so the next column is sent
 * only after it. At the end the function reads the status byte until the
 * end of the block, as the dma folder does, before it puts the mapping back.
 * A block crosses into the next 16K part (port method) or 8K page (MMU
 * method) at most once: the columns past the edge are a second run of the
 * loop. IXL counts the columns of a run. */
void sp_l2_320_blit16_dma(uint16_t x, uint8_t y, const uint8_t *src) __naked __preserves_regs(iyl,iyh) __z88dk_callee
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
    ; back where the last of them was. The arguments are 5 bytes: the last
    ; pop takes the byte before the high byte of src as well.
    pop     bc                      ; BC = return address
    pop     de                      ; DE = x
    pop     hl                      ; L = y, H = low byte of src
    dec     sp
    pop     af                      ; A = high byte of src
    push    bc
    push    ix
    push    af
    push    hl
    push    de
#ifndef SP_L2_IRQ_ON
    call    _z80_get_int_state      ; L = interrupt state
    di
#endif
    push    hl
    ld      hl,#sp_l2_320_b16d_prog
    ld      bc,#0x0A00 | __IO_DMA   ; 10 bytes to port 0x6B
    otir                            ; the fixed program
    pop     hl
    pop     de                      ; DE = x
    pop     ix                      ; IXL = y, IXH = low byte of src
    ld      a,#0xA5                 ; WR4: continuous, port B address low byte follows
    out     (c),a
    ld      a,ixl
    out     (c),a                   ; port B address low byte = y
#ifndef SP_L2_MMU_METHOD
    ld      bc,#__IO_LAYER_2_CONFIG
    in      a,(c)
    and     a,#0xCF
    ld      h,a                     ; H = port 0x123B value to put back
    ex      (sp),hl                 ; H = high byte of src; the port value and interrupt state on the stack
    and     a,#0x02                 ; keep the display bit
    or      a,#0x01                 ; map Layer 2 for writes at 0x0000-0x3FFF
    out     (c),a
    ld      a,d
    add     a,a
    add     a,a
    ld      l,a
    ld      a,e
    rlca
    rlca
    and     a,#0x03
    or      a,l                     ; A = x / 64, the 16K part
    or      a,#0x10                 ; a write that sets the 16K bank offset
    out     (c),a
    inc     a
    push    af                      ; A = the write for the next part
    ld      a,ixh
    ld      l,a                     ; HL = src
    ld      c,#0x6B
    ld      a,e
    and     a,#0x3F
    ld      d,a                     ; D = the column of the left edge of the block in the part
    sub     a,#0x31
    jr      nc,sp_l2_320_b16d_two   ; columns 49-63: the block goes on into the next part
    ld      ixl,#16                 ; all 16 columns in this part
    call    sp_l2_320_b16d_cols
    jr      sp_l2_320_b16d_end
sp_l2_320_b16d_two:
    inc     a                       ; A = columns in the next part, 1-15
    ld      ixh,a
    neg
    add     a,#16
    ld      ixl,a                   ; columns in this part
    call    sp_l2_320_b16d_cols
    pop     af                      ; A = the write for the next part
    push    af
    ld      bc,#__IO_LAYER_2_CONFIG
    out     (c),a
    ld      c,#0x6B
    ld      d,#0                    ; column 0 of the next part
    ld      a,ixh
    ld      ixl,a
    call    sp_l2_320_b16d_cols
sp_l2_320_b16d_end:
    call    sp_l2_320_b16d_wait
    pop     af
    pop     hl                      ; H = port value, L = interrupt state
    ld      bc,#__IO_LAYER_2_CONFIG
    ld      a,#0x10
    out     (c),a                   ; 16K bank offset back to 0
    out     (c),h                   ; port 0x123B back
    pop     ix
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
    ex      (sp),hl                 ; H = high byte of src; the slot page and interrupt state on the stack
    dec     b
    ld      a,#0x12
    out     (c),a
    inc     b
    in      a,(c)
    and     a,#0x7F
    add     a,a
    ld      b,a                     ; B = first 8K page of Layer 2
    ld      a,d
    add     a,a
    add     a,a
    add     a,a
    ld      l,a
    ld      a,e
    rlca
    rlca
    rlca
    and     a,#0x07
    or      a,l                     ; A = x / 32, the 8K page inside Layer 2
    add     a,b
    nextreg __REG_MMU0 + SP_L2_MMU_SLOT,a
    inc     a
    push    af                      ; A = the next page
    ld      a,ixh
    ld      l,a                     ; HL = src
    ld      c,#0x6B
    ld      a,e
    and     a,#0x1F
    or      a,#SP_L2_MMU_SLOT << 5
    ld      d,a                     ; D = high byte of the left column of the block in the slot
    and     a,#0x1F
    sub     a,#0x11
    jr      nc,sp_l2_320_b16d_two   ; columns 17-31: the block goes on into the next page
    ld      ixl,#16                 ; all 16 columns in this page
    call    sp_l2_320_b16d_cols
    jr      sp_l2_320_b16d_end
sp_l2_320_b16d_two:
    inc     a                       ; A = columns in the next page, 1-15
    ld      ixh,a
    neg
    add     a,#16
    ld      ixl,a                   ; columns in this page
    call    sp_l2_320_b16d_cols
    pop     af                      ; A = the next page
    push    af
    nextreg __REG_MMU0 + SP_L2_MMU_SLOT,a
    ld      a,d
    sub     a,#0x20
    ld      d,a                     ; column 0 of the next page
    ld      a,ixh
    ld      ixl,a
    call    sp_l2_320_b16d_cols
sp_l2_320_b16d_end:
    call    sp_l2_320_b16d_wait
    pop     af
    pop     hl                      ; H = slot page, L = interrupt state
    ld      a,h
    nextreg __REG_MMU0 + SP_L2_MMU_SLOT,a ; the slot page back
    pop     ix
#ifdef SP_L2_IRQ_ON
    ret
#else
    jp      _z80_set_int_state_fastcall
#endif
#endif
    ; IXL columns, from HL to column D of the screen, row y. C = 0x6B.
sp_l2_320_b16d_cols:
    ld      b,#0xCF                 ; load
    ld      e,#0x87                 ; enable
sp_l2_320_b16d_col:
    ld      a,#0x1D                 ; WR0: A to B, port A address follows
    out     (c),a
    out     (c),l
    out     (c),h
    ld      a,#0xA9                 ; WR4: continuous, port B address high byte follows
    out     (c),a
    out     (c),d
    out     (c),b                   ; load
    out     (c),e                   ; enable: the DMA copies the column
    ld      a,#16
    add     hl,a                    ; the next source column
    inc     d                       ; the next screen column
    dec     ixl
    jp      nz,sp_l2_320_b16d_col
    ret
    ; Wait for the end of the block: status bit 5 is 0 once it is reached.
sp_l2_320_b16d_wait:
    ld      a,#0xBF                 ; SP_DMA_READ_STATUS
    out     (c),a
    in      a,(c)
    and     a,#0x20                 ; SP_DMA_STATUS_NOT_END
    jr      nz,sp_l2_320_b16d_wait
    ret
sp_l2_320_b16d_prog:
    defb    0x83                    ; disable DMA
    defb    0x65, 0x10, 0x00        ; WR0: A to B, length 16
    defb    0x54, 0x02              ; WR1: port A memory, counts up; cycle length 2
    defb    0x50, 0x22, 0x00        ; WR2: port B memory, counts up; cycle length 2, prescaler 0
    defb    0x82                    ; WR5: stop at end of block
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

void sp_l2_320_blit16_dma(uint16_t x, uint8_t y, const uint8_t *src) __z88dk_callee
{
    uint8_t prog[] = {
        D_DISABLE_DMA,
        D_WR0 | D_WR0_X56_LEN | D_WR0_TRANSFER_A_TO_B, 16, 0,  // length 16
        D_WR1_A_IS_MEM_INC | D_WR1_X6_A_TIMING, D_WR1X6_A_CLEN_2,
        D_WR2_B_IS_MEM_INC | D_WR2_X6_B_TIMING, D_WR2X6_B_CLEN_2 | D_WR2X6_X5_PRESCALAR, 0,
        D_WR5 | D_WR5_STOP,
    };
    SP_L2_STATE;
    uint8_t c, pg;
    uint16_t px;
    uint8_t *dst;

    SP_L2_BEGIN(IL2C_ENABLE_LOWER_16K);
    z80_otir(prog, __IO_DMA, sizeof(prog));
    z80_outp(__IO_DMA, D_WR4 | D_WR4_CONT | D_WR4_X2_B_START_L);
    z80_outp(__IO_DMA, y);
    for (c = 0; c < 16; ++c) {
        px = x + c;
        pg = (uint8_t)(px / 32);                     // 8K page inside Layer 2
        SP_L2_PAGE(pg);
        dst = SP_L2_PTR(pg, ((px % 32) << 8) | y);   // the column's top pixel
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
