#include <stdint.h>
#include "input/input.h"
#include "zxn/zxn.h"

/* sp_mouse_read and sp_mouse_buttons_update in one routine. Port 0xFBDF X
 * counts up moving right; port 0xFFDF Y counts up moving up. Both wrap at
 * 8 bits, so the signed 8-bit difference is the movement. Port 0xFADF bits
 * 2:0 are the buttons, 0 = down. width - 1 and height - 1 are kept on the
 * stack, at IY. */
uint8_t sp_mouse_update(sp_mouse_t *m, int16_t width, int16_t height) __naked __preserves_regs(iyl,iyh) __z88dk_callee
{
    (void)m;
    (void)width;
    (void)height;
__asm
    pop hl
    pop bc                      ; bc = m
    pop de                      ; de = width
    ex (sp),hl                  ; hl = height; the return address goes back
    push iy
    dec hl
    push hl                     ; height - 1
    dec de
    push de                     ; width - 1
    ld iy,#0
    add iy,sp                   ; (iy+0) = width - 1, (iy+2) = height - 1
    ld a,#SP_IO_MOUSE_X >> 8
    in a,(#SP_IO_MOUSE_X & 0xFF) ; X count
    ld e,a
    ld a,#SP_IO_MOUSE_Y >> 8
    in a,(#SP_IO_MOUSE_Y & 0xFF) ; Y count
    ld d,a
    push bc                     ; m
    ld h,b
    ld l,c
    ld bc,#4
    add hl,bc                   ; hl = &m->raw_x
    ld a,e
    sub a,(hl)
    ld c,a                      ; c = X movement in counts
    ld (hl),e
    inc hl
    ld a,d
    sub a,(hl)
    ld b,a                      ; b = Y movement in counts
    ld (hl),d
    inc hl
    ld a,(hl)
    or a,a
    jr nz,sp_mouse_update_primed
    ld (hl),#1                  ; the first read only records the ports
    pop de
    ld c,a                      ; c = 0: x and y unchanged
    inc hl                      ; hl = &m->held
    jp sp_mouse_update_buttons

sp_mouse_update_primed:
    ld a,c
    add a,#78                   ; SP_MOUSE_DX_MIN..SP_MOUSE_DX_MAX to 0..157
    cp a,#158
    jr c,sp_mouse_update_dx_ok
    ld c,#0                     ; a jump: x does not move
sp_mouse_update_dx_ok:
    ld a,b
    add a,#79                   ; SP_MOUSE_DY_MIN..SP_MOUSE_DY_MAX to 0..158
    cp a,#159
    jr c,sp_mouse_update_dy_ok
    ld b,#0                     ; a jump: y does not move
sp_mouse_update_dy_ok:
    pop hl                      ; hl = m
    ld e,(hl)
    inc hl
    ld d,(hl)                   ; de = x
    push hl
    ld a,c
    ld l,a
    rla
    sbc a,a
    ld h,a                      ; hl = X movement, sign extended
    add hl,de
    bit 7,h
    jr z,sp_mouse_update_x_pos
    ld hl,#0
sp_mouse_update_x_pos:
    bit 7,(iy+1)
    jr nz,sp_mouse_update_x_max          ; width - 1 is below 0
    ld a,(iy+0)
    sub a,l
    ld a,(iy+1)
    sbc a,h
    jr nc,sp_mouse_update_x_ok           ; x <= width - 1
sp_mouse_update_x_max:
    ld l,(iy+0)
    ld h,(iy+1)
sp_mouse_update_x_ok:
    ld a,l
    xor a,e
    ld c,a
    ld a,h
    xor a,d
    or a,c
    ld c,a                      ; c = 0 when x is unchanged
    ex de,hl
    pop hl
    ld (hl),d
    dec hl
    ld (hl),e                   ; m->x
    inc hl
    inc hl
    ld e,(hl)
    inc hl
    ld d,(hl)                   ; de = y
    push hl
    ld a,b
    neg                         ; the port counts up when the mouse moves up
    ld l,a
    rla
    sbc a,a
    ld h,a                      ; hl = -(Y movement), sign extended
    add hl,de
    bit 7,h
    jr z,sp_mouse_update_y_pos
    ld hl,#0
sp_mouse_update_y_pos:
    bit 7,(iy+3)
    jr nz,sp_mouse_update_y_max          ; height - 1 is below 0
    ld a,(iy+2)
    sub a,l
    ld a,(iy+3)
    sbc a,h
    jr nc,sp_mouse_update_y_ok           ; y <= height - 1
sp_mouse_update_y_max:
    ld l,(iy+2)
    ld h,(iy+3)
sp_mouse_update_y_ok:
    ld a,l
    xor a,e
    or a,c
    ld c,a
    ld a,h
    xor a,d
    or a,c
    ld c,a                      ; c = 0 when x and y are unchanged
    ex de,hl
    pop hl
    ld (hl),d
    dec hl
    ld (hl),e                   ; m->y
    ld de,#5
    add hl,de                   ; hl = &m->held

sp_mouse_update_buttons:
    ld a,#SP_IO_MOUSE_BUTTONS >> 8
    in a,(#SP_IO_MOUSE_BUTTONS & 0xFF) ; buttons, 0 = down
    cpl
    and a,#SP_MOUSE_RIGHT | SP_MOUSE_LEFT | SP_MOUSE_MIDDLE
    ld e,(hl)                   ; e = held before
    ld (hl),a                   ; m->held
    ld d,a
    cpl
    and a,e
    inc hl
    inc hl
    ld (hl),a                   ; m->released
    dec hl
    ld a,e
    cpl
    and a,d
    ld (hl),a                   ; m->pressed
    ld l,#0
    ld a,c
    or a,a
    jr z,sp_mouse_update_exit
    inc l                       ; 1: x or y changed

sp_mouse_update_exit:
    pop de
    pop de
    pop iy
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

uint8_t sp_mouse_update(sp_mouse_t *m, int16_t width, int16_t height) __z88dk_callee
{
    uint8_t moved = sp_mouse_read(m, width, height);

    sp_mouse_buttons_update(m);
    return moved;
}
 */
