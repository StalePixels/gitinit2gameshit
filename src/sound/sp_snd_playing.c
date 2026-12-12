#include <stdint.h>
#include <arch/zxn.h>
#include "sound/sound.h"

/* Paused: 1. Playing: the zxnDMA status byte (0xBF) has bit 5 set until
 * the end of the block; at the end the state becomes SP_SND_IDLE. */
uint8_t sp_snd_playing(void) __naked __preserves_regs(b,d,e,h,iyl,iyh)
{
__asm
    ld a,(_sp_snd_state)
    or a,a
    jr z,sp_snd_playing_no      ; SP_SND_IDLE
    dec a
    jr nz,sp_snd_playing_yes    ; SP_SND_PAUSED
    ld c,#__IO_DMA
    ld a,#0xBF                  ; read the status byte
    out (c),a
    in a,(c)
    and a,#0x20                 ; bit 5: 1 until the end of the block
    jr nz,sp_snd_playing_yes
    ld (_sp_snd_state),a        ; SP_SND_IDLE
sp_snd_playing_no:
    ld l,#0
    ret
sp_snd_playing_yes:
    ld l,#1
    ret
__endasm;
}

/* The same in C, for reference: not compiled.

#include <z80.h>

uint8_t sp_snd_playing(void)
{
    if (sp_snd_state == SP_SND_PAUSED)
        return 1;
    if (sp_snd_state == SP_SND_PLAYING) {
        z80_outp(__IO_DMA, 0xBF);
        if (z80_inp(__IO_DMA) & 0x20)
            return 1;
        sp_snd_state = SP_SND_IDLE;
    }
    return 0;
}
*/
