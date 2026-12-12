#include <stdint.h>
#include <arch/zxn.h>
#include "sound/sound.h"

/* The zxnDMA program (zxnddma.gde, "Timed copying, for sound", and its
 * Example 4): disable and reset, the source address bits 23:16 (0xD7),
 * physical mode on (0xDF bit 0), WR0 with the source address and the
 * length, port A memory counting up with a cycle length of 2, port B I/O
 * at a fixed address with a cycle length of 2 and the prescaler, WR4 burst
 * mode with the port, stop at the end of the block, load and enable.
 *
 * Arguments on the stack (callee): the 32-bit address, then the length. */
void sp_snd_play(uint32_t addr, uint16_t len) __naked __preserves_regs(iyl,iyh) __z88dk_callee
{
    (void)addr;
    (void)len;
__asm
    pop hl
    pop de                      ; de = addr bits 15:0
    pop bc                      ; c = addr bits 23:16
    ex (sp),hl                  ; hl = len; the return address goes back
    ld a,h
    or a,l
    ret z                       ; len 0: nothing to do
    ld (_sp_snd_addr),de
    ld (_sp_snd_addr+2),bc
    ld (_sp_snd_left),hl
    ld a,#1                     ; SP_SND_PLAYING
    ld (_sp_snd_state),a
    ld b,c                      ; b = addr bits 23:16
    ld c,#__IO_DMA
    ld a,#0x83                  ; disable
    out (c),a
    ld a,#0xC3                  ; reset
    out (c),a
    ld a,#0xD7                  ; port A address bits 23:16
    out (c),a
    out (c),b
    ld a,#0xDF                  ; mode flags: physical addresses
    out (c),a
    ld a,#0x01
    out (c),a
    ld a,#0x7D                  ; WR0: A to B, port A address, length
    out (c),a
    out (c),e
    out (c),d
    out (c),l
    out (c),h
    ld a,#0x54                  ; WR1: port A memory, counts up, timing follows
    out (c),a
    ld a,#0x02                  ; cycle length 2
    out (c),a
    ld a,#0x68                  ; WR2: port B I/O, fixed, timing follows
    out (c),a
    ld a,#0x22                  ; cycle length 2, prescaler follows
    out (c),a
    ld a,(_sp_snd_prescaler)
    out (c),a
    ld a,#0xCD                  ; WR4: burst, port B address follows
    out (c),a
    ld hl,(_sp_snd_port)
    out (c),l
    out (c),h
    ld a,#0x82                  ; WR5: stop at the end of the block
    out (c),a
    ld a,#0xCF                  ; load
    out (c),a
    ld a,#0x87                  ; enable
    out (c),a
    ret
__endasm;
}

/* The same in C, for reference: not compiled.

#include <z80.h>

void sp_snd_play(uint32_t addr, uint16_t len) __z88dk_callee
{
    if (len == 0)
        return;
    sp_snd_addr = addr;
    sp_snd_left = len;
    sp_snd_state = SP_SND_PLAYING;
    z80_outp(__IO_DMA, 0x83);
    z80_outp(__IO_DMA, 0xC3);
    z80_outp(__IO_DMA, 0xD7); z80_outp(__IO_DMA, addr >> 16);
    z80_outp(__IO_DMA, 0xDF); z80_outp(__IO_DMA, 0x01);
    z80_outp(__IO_DMA, 0x7D);
    z80_outp(__IO_DMA, addr); z80_outp(__IO_DMA, addr >> 8);
    z80_outp(__IO_DMA, len); z80_outp(__IO_DMA, len >> 8);
    z80_outp(__IO_DMA, 0x54); z80_outp(__IO_DMA, 0x02);
    z80_outp(__IO_DMA, 0x68); z80_outp(__IO_DMA, 0x22); z80_outp(__IO_DMA, sp_snd_prescaler);
    z80_outp(__IO_DMA, 0xCD); z80_outp(__IO_DMA, sp_snd_port); z80_outp(__IO_DMA, sp_snd_port >> 8);
    z80_outp(__IO_DMA, 0x82);
    z80_outp(__IO_DMA, 0xCF);
    z80_outp(__IO_DMA, 0x87);
}
*/
