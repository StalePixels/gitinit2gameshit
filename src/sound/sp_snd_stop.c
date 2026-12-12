#include <stdint.h>
#include <arch/zxn.h>
#include "sound/sound.h"

/* Disable, then reset (0xC3), which turns physical mode off. */
void sp_snd_stop(void) __naked __preserves_regs(b,d,e,h,l,iyl,iyh)
{
__asm
    ld c,#__IO_DMA
    ld a,#0x83                  ; disable
    out (c),a
    ld a,#0xC3                  ; reset
    out (c),a
    xor a,a                     ; SP_SND_IDLE
    ld (_sp_snd_state),a
    ret
__endasm;
}

/* The same in C, for reference: not compiled.

#include <z80.h>

void sp_snd_stop(void)
{
    z80_outp(__IO_DMA, 0x83);
    z80_outp(__IO_DMA, 0xC3);
    sp_snd_state = SP_SND_IDLE;
}
*/
