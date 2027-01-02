#include <stdint.h>
#include <arch/zxn.h>
#include "sprite/sprite.h"

/* The number of slots that the last send used. */
static uint8_t sp_spr_list_sent;

/* Port 0x57 decodes only the low byte of the address, so B is free for OUTI
 * and DJNZ to count with. One turn of the group loop sends four sprites. The
 * first turn starts part of the way in when the count is no multiple of four.
 * Four bytes with byte 3 bit 6 clear move the port to the next slot. */
void sp_spr_list_send(const sp_spr_list_t *l) __naked __preserves_regs(iyl,iyh) __z88dk_fastcall
{
    (void)l;
__asm
    ld e,(hl)                   ; e = count
    inc hl
    ld a,(_sp_spr_list_sent)
    sub a,e
    jr nc,sp_spr_list_send_less
    xor a,a
sp_spr_list_send_less:
    ld d,a                      ; d = slots to hide
    xor a,a
    ld bc,#__IO_SPRITE_SLOT
    out (c),a                   ; slot 0
    ld c,#__IO_SPRITE_ATTRIBUTE
    ld a,e
    ld (_sp_spr_list_sent),a
    or a,a
    jr z,sp_spr_list_send_hide

    push de                     ; d = slots to hide
    neg
    and a,#3                    ; sprites that the first turn leaves out
    ld e,a
    ld d,#10                    ; bytes of code for a sprite
    mul d,e
    add de,sp_spr_list_send_group
    ld a,(_sp_spr_list_sent)
    add a,#3
    rrca
    rrca
    and a,#0x3F                 ; a = turns
    push de
    ret                         ; to the place in the group
sp_spr_list_send_group:
    outi
    outi
    outi
    outi
    outi
    outi
    outi
    outi
    outi
    outi
    outi
    outi
    outi
    outi
    outi
    outi
    outi
    outi
    outi
    outi
    dec a
    jp nz,sp_spr_list_send_group
    pop de

sp_spr_list_send_hide:
    ld a,d
    or a,a
    ret z
    ld b,a
    ld e,#0
sp_spr_list_send_hide_next:
    out (c),e
    out (c),e
    out (c),e
    out (c),e
    djnz sp_spr_list_send_hide_next
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

void sp_spr_list_send(const sp_spr_list_t *l) __z88dk_fastcall
{
    const uint8_t *from = l->bytes;
    uint8_t n;

    IO_SPRITE_SLOT = 0;
    for (n = 0; n != l->count; ++n) {
        IO_SPRITE_ATTRIBUTE = *from++;
        IO_SPRITE_ATTRIBUTE = *from++;
        IO_SPRITE_ATTRIBUTE = *from++;
        IO_SPRITE_ATTRIBUTE = *from++;
        IO_SPRITE_ATTRIBUTE = *from++;
    }
    for (; n < sp_spr_list_sent; ++n) {
        IO_SPRITE_ATTRIBUTE = 0;
        IO_SPRITE_ATTRIBUTE = 0;
        IO_SPRITE_ATTRIBUTE = 0;
        IO_SPRITE_ATTRIBUTE = 0;
    }
    sp_spr_list_sent = l->count;
}
 */
