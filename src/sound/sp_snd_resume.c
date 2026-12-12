#include <stdint.h>
#include <arch/zxn.h>
#include "sound/sound.h"

/* A paused sample starts again from where sp_snd_pause left it, through
 * sp_snd_play, which sets the state to SP_SND_PLAYING. */
void sp_snd_resume(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld a,(_sp_snd_state)
    cp a,#2                     ; SP_SND_PAUSED
    ret nz
    pop de                      ; the return address
    ld hl,(_sp_snd_left)
    push hl
    ld hl,(_sp_snd_addr+2)
    push hl
    ld hl,(_sp_snd_addr)
    push hl
    push de
    jp _sp_snd_play             ; callee: it takes its arguments off the stack
__endasm;
}

/* The same in C, for reference: not compiled.

void sp_snd_resume(void)
{
    if (sp_snd_state == SP_SND_PAUSED)
        sp_snd_play(sp_snd_addr, sp_snd_left);
}
*/
