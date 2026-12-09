#include <stdint.h>
#include "input/input.h"
#include "zxn/zxn.h"

/* Port 0xFADF bits 2:0 are middle, left, right, active low (0 = down).
   They are inverted so that 1 = down in held, pressed and released. */
uint8_t sp_mouse_buttons_update(sp_mouse_t *m) __naked __preserves_regs(d,e,iyl,iyh) __z88dk_fastcall
{
    (void)m;
__asm
    add hl,#7                   ; hl = &m->held
    ld a,#SP_IO_MOUSE_BUTTONS >> 8
    in a,(#SP_IO_MOUSE_BUTTONS & 0xFF) ; buttons, 0 = down
    cpl
    and a,#SP_MOUSE_RIGHT | SP_MOUSE_LEFT | SP_MOUSE_MIDDLE
    ld c,(hl)                   ; c = held before
    ld (hl),a                   ; m->held
    ld b,a
    cpl
    and a,c
    inc hl
    inc hl
    ld (hl),a                   ; m->released
    dec hl
    ld a,c
    cpl
    and a,b
    ld (hl),a                   ; m->pressed
    ld l,b
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

#include <z80.h>

uint8_t sp_mouse_buttons_update(sp_mouse_t *m) __z88dk_fastcall
{
    uint8_t now = (uint8_t)~z80_inp(SP_IO_MOUSE_BUTTONS) & (SP_MOUSE_RIGHT | SP_MOUSE_LEFT | SP_MOUSE_MIDDLE);

    m->pressed = now & (uint8_t)~m->held;
    m->released = m->held & (uint8_t)~now;
    m->held = now;
    return now;
}
 */
