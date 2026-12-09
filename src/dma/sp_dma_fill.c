#include <stdint.h>
#include <arch/zxn.h>
#include <z80.h>
#include <intrinsic.h>
#include "dma/dma.h"

/* The DMA reads the fill value from here, so it must not be on the stack. */
static uint8_t sp_dma_fill_value;

/* The zxnDMA program is sent in three parts from a fixed table, with the
 * length and the destination sent between them with OUT. */
uint8_t sp_dma_fill(void *dst, uint16_t len, uint8_t value) __naked __preserves_regs(iyl,iyh) __z88dk_callee
{
    (void)dst;
    (void)len;
    (void)value;
__asm
    pop hl
    pop de                      ; de = dst
    pop bc                      ; bc = len
    dec sp
    ex (sp),hl                  ; h = value; the return address goes back
    ld a,b
    or a,c
    jr z,sp_dma_fill_einval
    ld a,h
    ld (_sp_dma_fill_value),a
    ld hl,#0
    push hl
    pop hl                      ; a zero word below the stack
    scf
    ld a,i
    jp pe,sp_dma_fill_ints      ; enabled: carry set
    dec sp
    dec sp
    pop hl                      ; the word below the stack
    ld a,h
    or a,l
    jr z,sp_dma_fill_ints       ; no interrupt came: disabled, carry clear
    scf                         ; an interrupt came during ld a,i: enabled
sp_dma_fill_ints:
    di
    push af                     ; carry = interrupts were enabled
    push de                     ; dst
    ld d,b
    ld e,c                      ; de = len
    ld hl,#sp_dma_fill_prog
    ld bc,#0x0400 | __IO_DMA     ; 4 bytes to port 0x6B
    otir                        ; disable, WR0, port A address
    out (c),e
    out (c),d                   ; length
    ld b,#5
    otir                        ; WR1, WR2, WR4
    pop de
    out (c),e
    out (c),d                   ; port B address
    ld b,#3
    otir                        ; WR5, load, enable
sp_dma_fill_wait:
    ld a,#0xBF                  ; SP_DMA_READ_STATUS
    out (c),a
    in a,(c)
    and a,#0x20                 ; SP_DMA_STATUS_NOT_END
    jr nz,sp_dma_fill_wait
    ld l,a                      ; SP_DMA_OK
    pop af
    ret nc                      ; interrupts were disabled
    ei
    ret

sp_dma_fill_einval:
    ld l,#1                     ; SP_DMA_EINVAL
    ret

sp_dma_fill_prog:
    defb 0x83                   ; disable DMA
    defb 0x7D                   ; WR0: A start, length, A to B
    defw _sp_dma_fill_value     ; port A address
    defb 0x64, 0x02             ; WR1: port A memory, fixed; cycle length 2
    defb 0x50, 0x02             ; WR2: port B memory, counts up; cycle length 2
    defb 0xAD                   ; WR4: continuous, B start follows
    defb 0x82                   ; WR5: stop at end of block
    defb 0xCF                   ; load
    defb 0x87                   ; enable DMA
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

uint8_t sp_dma_fill(void *dst, uint16_t len, uint8_t value) __z88dk_callee
{
    uint8_t prog[16];
    uint8_t ints;

    if (len == 0)
        return SP_DMA_EINVAL;

    sp_dma_fill_value = value;

    prog[0]  = D_DISABLE_DMA;
    prog[1]  = D_WR0 | D_WR0_X34_A_START | D_WR0_X56_LEN | D_WR0_TRANSFER_A_TO_B;
    prog[2]  = (uint8_t)(uint16_t)&sp_dma_fill_value;
    prog[3]  = (uint8_t)((uint16_t)&sp_dma_fill_value >> 8);
    prog[4]  = (uint8_t)len;
    prog[5]  = (uint8_t)(len >> 8);
    prog[6]  = D_WR1_A_IS_MEM_FIX | D_WR1_X6_A_TIMING;   // port A: memory, fixed
    prog[7]  = D_WR1X6_A_CLEN_2;
    prog[8]  = D_WR2_B_IS_MEM_INC | D_WR2_X6_B_TIMING;   // port B: memory, counts up
    prog[9]  = D_WR2X6_B_CLEN_2;
    prog[10] = D_WR4 | D_WR4_CONT | D_WR4_X23_B_START;
    prog[11] = (uint8_t)(uint16_t)dst;
    prog[12] = (uint8_t)((uint16_t)dst >> 8);
    prog[13] = D_WR5 | D_WR5_STOP;
    prog[14] = D_LOAD;
    prog[15] = D_ENABLE_DMA;

    ints = z80_get_int_state();
    intrinsic_di();
    z80_otir(prog, __IO_DMA, sizeof(prog));
    // Wait for the end of the block: status bit 5 is 0 once it is reached.
    do {
        z80_outp(__IO_DMA, SP_DMA_READ_STATUS);
    } while (z80_inp(__IO_DMA) & SP_DMA_STATUS_NOT_END);
    z80_set_int_state(ints);
    return SP_DMA_OK;
}
 */
