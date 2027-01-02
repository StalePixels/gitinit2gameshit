#include <stdint.h>
#include "sprite/sprite.h"

/* The five bytes are those of sp_spr_attr5_set. A 4-bit pattern n is byte 3
 * bits 5:0 = n / 2 and byte 4 bit 6 = n odd. */
int8_t sp_spr_list_add(sp_spr_list_t *l, uint16_t x, uint16_t y, uint8_t pattern, uint8_t flags, uint8_t ext) __naked __preserves_regs(iyl,iyh) __z88dk_callee
{
    (void)l;
    (void)x;
    (void)y;
    (void)pattern;
    (void)flags;
    (void)ext;
__asm
    pop hl                      ; hl = return address
    pop de                      ; de = l
    pop bc                      ; bc = x
    exx
    pop de                      ; de = y
    pop bc                      ; c = pattern, b = flags
    dec sp
    pop af                      ; a = ext, one byte on the stack
    ld l,a                      ; l = ext
    exx
    push hl                     ; callee: the arguments are gone

    ld a,b
    cp a,#2
    jr nc,sp_spr_list_add_bad   ; x over 511
    ld a,(de)
    cp a,#SP_SPR_LIST_MAX
    jr nc,sp_spr_list_add_bad   ; full
    exx
    ld a,d
    cp a,#2
    jr nc,sp_spr_list_add_bad   ; y over 511

    ld a,l
    and a,#SP_SPR_UNIFIED | SP_SPR_XSCALE_8X | SP_SPR_YSCALE_8X
    or a,d
    ld h,a                      ; h = byte 4 without the pattern bits
    bit 7,l                     ; SP_SPR_4BPP
    jr z,sp_spr_list_add_8bpp
    bit 7,c
    jr nz,sp_spr_list_add_bad   ; 4-bit pattern over 127
    set 7,h
    srl c
    jr nc,sp_spr_list_add_pattern
    set 6,h
    jr sp_spr_list_add_pattern
sp_spr_list_add_8bpp:
    ld a,c
    cp a,#64
    jr nc,sp_spr_list_add_bad   ; 8-bit pattern over 63
sp_spr_list_add_pattern:
    set 6,c                     ; byte 4 follows
    srl b                       ; SP_SPR_VISIBLE goes to carry
    jr nc,sp_spr_list_add_hidden
    set 7,c
sp_spr_list_add_hidden:
    sla b                       ; b = flags with bit 0 clear
    exx

    ld a,(de)
    ld h,d
    ld l,e
    inc a
    ld (hl),a                   ; l->count
    dec a
    ld e,a
    ld d,#5
    mul d,e
    add hl,de
    inc hl                      ; hl = the five bytes
    ld (hl),c                   ; x bits 7:0
    inc hl
    exx
    ld a,e
    exx
    ld (hl),a                   ; y bits 7:0
    inc hl
    exx
    ld a,b
    exx
    or a,b
    ld (hl),a                   ; flags and x bit 8
    inc hl
    exx
    ld a,c
    exx
    ld (hl),a                   ; byte 3
    inc hl
    exx
    ld a,h
    exx
    ld (hl),a                   ; byte 4
    ld l,#0
    ret

sp_spr_list_add_bad:
    ld l,#-1
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

int8_t sp_spr_list_add(sp_spr_list_t *l, uint16_t x, uint16_t y, uint8_t pattern, uint8_t flags, uint8_t ext) __z88dk_callee
{
    uint8_t *to;
    uint8_t a3, a4;

    if (x > 511 || l->count >= SP_SPR_LIST_MAX || y > 511)
        return -1;
    a4 = (ext & (SP_SPR_UNIFIED | SP_SPR_XSCALE_8X | SP_SPR_YSCALE_8X)) | (uint8_t)(y >> 8);
    a3 = pattern;
    if (ext & SP_SPR_4BPP) {
        if (pattern > 127)
            return -1;
        a3 = pattern >> 1;
        a4 |= 0x80 | ((pattern & 1) << 6);
    } else if (pattern > 63)
        return -1;
    a3 |= 0x40;
    if (flags & SP_SPR_VISIBLE)
        a3 |= 0x80;
    to = l->bytes + (uint16_t)l->count * 5;
    ++l->count;
    *to++ = (uint8_t)x;
    *to++ = (uint8_t)y;
    *to++ = (flags & 0xFE) | (uint8_t)(x >> 8);
    *to++ = a3;
    *to = a4;
    return 0;
}
 */
