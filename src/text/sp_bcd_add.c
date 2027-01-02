#include "text/text.h"

/* DE = to, HL = add, B = the bytes left. The carry of DAA goes into the ADC of
 * the next byte: nothing between them changes it. */
void sp_bcd_add(uint8_t *to, const uint8_t *add, uint8_t bytes) __naked __preserves_regs(iyl,iyh) __z88dk_callee
{
    (void)to;
    (void)add;
    (void)bytes;
__asm
    pop     hl                      ; return address
    pop     de                      ; DE = to
    pop     bc                      ; BC = add
    dec     sp
    pop     af                      ; A = bytes
    push    hl
    ld      h,b
    ld      l,c
    ld      b,a
    or      a,a                     ; no carry into the first byte
sp_bcd_add_byte:
    ld      a,(de)
    adc     a,(hl)
    daa
    ld      (de),a
    inc     hl
    inc     de
    djnz    sp_bcd_add_byte
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

void sp_bcd_add(uint8_t *to, const uint8_t *add, uint8_t bytes) __z88dk_callee
{
    uint8_t carry = 0, low, high;

    do {
        low = (*to & 0x0F) + (*add & 0x0F) + carry;
        high = (*to >> 4) + (*add++ >> 4);
        if (low > 9) {
            low -= 10;
            ++high;
        }
        carry = 0;
        if (high > 9) {
            high -= 10;
            carry = 1;
        }
        *to++ = (high << 4) | low;
    } while (--bytes);
}
 */
