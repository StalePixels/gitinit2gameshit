#include <stdint.h>
#include <arch/zxn.h>
#include "sound/sound.h"

/* Disable, then, for a sample that is playing, read the byte counter
 * (read mask 0x06: counter low and high; zxnddma.gde, "Reading back").
 * The counter gives the samples sent. With samples left, the address and
 * the length move on past them and the state becomes SP_SND_PAUSED;
 * otherwise the sample has ended. Then reset (0xC3), which turns physical
 * mode off. */
void sp_snd_pause(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld c,#__IO_DMA
    ld a,#0x83                  ; disable
    out (c),a
    ld a,(_sp_snd_state)
    dec a                       ; SP_SND_PLAYING
    jr nz,sp_snd_pause_reset
    ld a,#0xBB                  ; read mask follows
    out (c),a
    ld a,#0x06                  ; byte counter low and high
    out (c),a
    ld a,#0xA7                  ; start the read sequence
    out (c),a
    in e,(c)
    in d,(c)                    ; de = samples sent
    ld hl,(_sp_snd_left)
    or a,a
    sbc hl,de                   ; hl = samples left
    jr z,sp_snd_pause_ended
    jr c,sp_snd_pause_ended
    ld (_sp_snd_left),hl
    ld hl,(_sp_snd_addr)
    add hl,de
    ld (_sp_snd_addr),hl
    jr nc,sp_snd_pause_paused
    ld hl,#_sp_snd_addr+2
    inc (hl)                    ; carry into bits 23:16
sp_snd_pause_paused:
    ld a,#2                     ; SP_SND_PAUSED
    jr sp_snd_pause_state
sp_snd_pause_ended:
    xor a,a                     ; SP_SND_IDLE
sp_snd_pause_state:
    ld (_sp_snd_state),a
sp_snd_pause_reset:
    ld a,#0xC3                  ; reset
    out (c),a
    ret
__endasm;
}

/* The same in C, for reference: not compiled.

#include <z80.h>

void sp_snd_pause(void)
{
    uint16_t sent;

    z80_outp(__IO_DMA, 0x83);
    if (sp_snd_state == SP_SND_PLAYING) {
        z80_outp(__IO_DMA, 0xBB);
        z80_outp(__IO_DMA, 0x06);
        z80_outp(__IO_DMA, 0xA7);
        sent = z80_inp(__IO_DMA);
        sent |= (uint16_t)z80_inp(__IO_DMA) << 8;
        if (sent >= sp_snd_left) {
            sp_snd_state = SP_SND_IDLE;
        } else {
            sp_snd_addr += sent;
            sp_snd_left -= sent;
            sp_snd_state = SP_SND_PAUSED;
        }
    }
    z80_outp(__IO_DMA, 0xC3);
}
*/
