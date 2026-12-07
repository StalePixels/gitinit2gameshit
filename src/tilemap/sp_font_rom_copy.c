#include "tilemap/tilemap.h"

/* Copies the 96 characters of the ROM 3 font (0x3D00, codes 32-127, 8 bytes
 * each) into 1-bit text-mode tile definitions 32-127 at defs + 32 * 8.
 * In a dot command DivMMC is over the ROM, so the copy unmaps it through
 * port 0xE3 and selects ROM 3 through NextReg 0x8E, then puts both back.
 * 0x0000-0x3FFF shows the ROM while it copies, so this code must never be
 * linked there; a bank at 0xC000 is the normal place. */
void sp_font_rom_copy(void *defs) __naked __preserves_regs(iyl,iyh) __z88dk_fastcall
{
    (void)defs;
__asm
    ld bc,#32 * 8
    add hl,bc
    push hl                     ; destination: tile 32

    ld a,#0x8E
    call sp_font_rom_copy_read_reg
    ld e,a
    in a,(0xE3)
    ld d,a
    pop hl
    push de                     ; saved NextReg 0x8E and port 0xE3

    ld a,e
    and a,#0xF0
    or a,#0x03                  ; ROM 3, normal paging, bit 3 = 0: MMU6/7 unchanged
    nextreg 0x8E,a
    ld a,d
    and a,#0x7F                 ; DivMMC conmem off
    out (0xE3),a

    ex de,hl
    ld hl,#0x3D00
    ld bc,#96 * 8
    ldir

    pop de
    ld a,d
    out (0xE3),a
    ld a,e
    and a,#0xF7
    nextreg 0x8E,a
    ret

sp_font_rom_copy_read_reg:
    ld bc,#0x243B
    out (c),a
    inc b
    in a,(c)
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

#include <string.h>
#include <arch/zxn.h>
#include <z80.h>

void sp_font_rom_copy(void *defs) __z88dk_fastcall
{
    uint8_t paging = ZXN_READ_REG(0x8E);
    uint8_t divmmc = z80_inp(0xE3);

    ZXN_WRITE_REG(0x8E, (paging & 0xF0) | 0x03);   // ROM 3, normal paging, MMU6/7 unchanged
    z80_outp(0xE3, divmmc & 0x7F);                 // DivMMC conmem off
    memcpy((uint8_t *)defs + 32 * 8, (const void *)0x3D00, 96 * 8);
    z80_outp(0xE3, divmmc);
    ZXN_WRITE_REG(0x8E, paging & 0xF7);
}
 */
