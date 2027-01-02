#include <stdint.h>
#include "input/input.h"

void sp_controls_update(sp_controls_t *c, uint8_t now) __naked __preserves_regs(d,e,iyl,iyh) __z88dk_callee
{
    (void)c;
    (void)now;
__asm
    pop bc                      ; bc = return address
    pop hl                      ; hl = &c->held
    dec sp
    pop af                      ; a = now
    push bc                     ; callee: the arguments are gone
    ld c,(hl)                   ; c = held before
    ld (hl),a                   ; c->held
    ld b,a
    xor a,c                     ; the bits that changed
    ld c,a
    and a,b
    inc hl
    ld (hl),a                   ; c->pressed
    xor a,c
    inc hl
    ld (hl),a                   ; c->released
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

void sp_controls_update(sp_controls_t *c, uint8_t now) __z88dk_callee
{
    c->pressed = now & (uint8_t)~c->held;
    c->released = c->held & (uint8_t)~now;
    c->held = now;
}
 */
