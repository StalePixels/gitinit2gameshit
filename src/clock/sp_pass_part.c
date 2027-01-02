#include <stdint.h>
#include "clock/clock.h"

/* A division of at * 256 by length, one bit of the result at a time. */
uint8_t sp_pass_part(const sp_pass_t *p) __naked __preserves_regs(iyl,iyh) __z88dk_fastcall
{
    (void)p;
__asm
    ld e,(hl)
    inc hl
    ld d,(hl)                   ; de = length
    inc hl
    ld a,(hl)
    inc hl
    ld h,(hl)
    ld l,a                      ; hl = at
    or a,a
    sbc hl,de
    jr nc,sp_pass_part_end      ; at is not below length
    add hl,de
    ld bc,#0x0800               ; b = 8 bits, c = the result
sp_pass_part_bit:
    add hl,hl
    jr c,sp_pass_part_one       ; 65536 or more: above any length
    sbc hl,de                   ; carry is clear
    jr nc,sp_pass_part_set
    add hl,de
    sla c
    djnz sp_pass_part_bit
    ld l,c
    ret
sp_pass_part_one:
    or a,a
    sbc hl,de
sp_pass_part_set:
    sla c
    inc c
    djnz sp_pass_part_bit
    ld l,c
    ret
sp_pass_part_end:
    ld l,#255
    ret
__endasm;
}

/* The same routine in C, with the same argument and result, for reading and
 * for copying into a program. It is not compiled.

uint8_t sp_pass_part(const sp_pass_t *p) __z88dk_fastcall
{
    if (p->at >= p->length)
        return 255;
    return (uint8_t)(((uint32_t)p->at << 8) / p->length);
}
 */
