#include <stdint.h>
#include <arch/zxn.h>
#include "copper/copper.h"

/* NextReg 0x61 is copper memory address bits 7:0 and NextReg 0x62 bits 2:0
 * are bits 10:8; 0x62 bits 7:6 are the run mode, read back and written
 * unchanged. Writing the mode the copper already has does not restart it.
 * Each instruction goes in with NextReg 0x63: its first byte is held, and
 * both bytes go into copper memory together at the second write. */
void sp_copper_load(uint16_t index, const uint16_t *list, uint16_t count) __naked __preserves_regs(iyl,iyh) __z88dk_callee
{
    (void)index;
    (void)list;
    (void)count;
__asm
    pop hl
    pop de                      ; de = index
    pop bc                      ; bc = list
    ex (sp),hl                  ; hl = count; the return address goes back
    push hl                     ; count
    ex de,hl                    ; hl = index
    add hl,hl                   ; hl = byte address; h = address bits 10:8
    ld a,l
    nextreg REG_COPPER_CONTROL_L,a
    push bc                     ; list
    ld bc,#__IO_NEXTREG_REG
    ld a,#REG_COPPER_CONTROL_H
    out (c),a
    inc b
    in a,(c)                    ; NextReg 0x62
    and a,#0xC0                 ; the run mode
    or a,h
    nextreg REG_COPPER_CONTROL_H,a
    pop hl                      ; list
    pop bc                      ; count
    ld a,b
    or a,c
    ret z
    ld e,b                      ; e = passes of the outer loop
    ld b,c                      ; b = instructions in the first pass, 0 for 256
    ld a,c
    or a,a
    jr z,sp_copper_load_loop
    inc e                       ; a first pass shorter than 256
sp_copper_load_loop:
    ld a,(hl)
    inc hl
    nextreg REG_COPPER_DATA_16,a ; high byte of the instruction, held
    ld a,(hl)
    inc hl
    nextreg REG_COPPER_DATA_16,a ; low byte: both bytes are written
    djnz sp_copper_load_loop
    dec e
    jr nz,sp_copper_load_loop
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

void sp_copper_load(uint16_t index, const uint16_t *list, uint16_t count) __z88dk_callee
{
    const uint8_t *p = (const uint8_t *)list;
    uint16_t addr = index * 2;

    ZXN_NEXTREGA(REG_COPPER_CONTROL_L, (uint8_t)addr);
    ZXN_NEXTREGA(REG_COPPER_CONTROL_H, (ZXN_READ_REG(REG_COPPER_CONTROL_H) & 0xC0) | (uint8_t)(addr >> 8));
    while (count--) {
        ZXN_NEXTREGA(REG_COPPER_DATA_16, *p++);   // high byte of the instruction, held
        ZXN_NEXTREGA(REG_COPPER_DATA_16, *p++);   // low byte: both bytes are written
    }
}
 */
