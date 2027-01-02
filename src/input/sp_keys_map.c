#include <stdint.h>
#include "input/input.h"

/* SP_KEY_NONE needs no test: it is bit 7 of half row 7, and bits 7:5 of a
   half row are always 0. */
uint8_t sp_keys_map(const uint8_t *rows, const uint8_t *keys) __naked __preserves_regs(iyl,iyh) __z88dk_callee
{
    (void)rows;
    (void)keys;
__asm
    pop bc                      ; bc = return address
    pop hl                      ; hl = rows
    pop de                      ; de = keys
    push bc                     ; callee: the arguments are gone
    ld a,#7
    add de,a                    ; from the key of bit 7 down
    ld c,#1                     ; the result; this 1 leaves it after 8 keys
sp_keys_map_key:
    ld a,(de)
    dec de
    push de
    push hl
    ld e,a
    and a,#7
    ld b,a                      ; b = the bit in the half row
    ld a,e
    rrca
    rrca
    rrca
    and a,#7
    add hl,a
    ld e,(hl)                   ; e = the half row
    ld d,#0
    bsrl de,b
    rr e                        ; carry = the key
    rl c
    pop hl
    pop de
    jr nc,sp_keys_map_key
    ld l,c
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

uint8_t sp_keys_map(const uint8_t *rows, const uint8_t *keys) __z88dk_callee
{
    uint8_t n = 8, down = 0;

    do {
        --n;
        down = down << 1 | (rows[keys[n] >> 3 & 7] >> (keys[n] & 7) & 1);
    } while (n);
    return down;
}
 */
