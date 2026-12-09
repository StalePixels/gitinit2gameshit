#include <stdint.h>
#include "input/input.h"
#include "zxn/zxn.h"

/* Port 0xFBDF X counts up moving right; port 0xFFDF Y counts up moving up.
 * Both wrap at 8 bits, so the signed 8-bit difference is the movement.
 * width - 1 and height - 1 are kept on the stack, at IY. */
uint8_t sp_mouse_read(sp_mouse_t *m, int16_t width, int16_t height) __naked __preserves_regs(iyl,iyh) __z88dk_callee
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
    jr nz,sp_mouse_read_primed
    ld (hl),#1                  ; the first read only records the ports
    pop de
    ld l,a                      ; 0: x and y unchanged
    jp sp_mouse_read_exit

sp_mouse_read_primed:
    ld a,c
    add a,#78                   ; SP_MOUSE_DX_MIN..SP_MOUSE_DX_MAX to 0..157
    cp a,#158
    jr c,sp_mouse_read_dx_ok
    ld c,#0                     ; a jump: x does not move
sp_mouse_read_dx_ok:
    ld a,b
    add a,#79                   ; SP_MOUSE_DY_MIN..SP_MOUSE_DY_MAX to 0..158
    cp a,#159
    jr c,sp_mouse_read_dy_ok
    ld b,#0                     ; a jump: y does not move
sp_mouse_read_dy_ok:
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
    jr z,sp_mouse_read_x_pos
    ld hl,#0
sp_mouse_read_x_pos:
    bit 7,(iy+1)
    jr nz,sp_mouse_read_x_max          ; width - 1 is below 0
    ld a,(iy+0)
    sub a,l
    ld a,(iy+1)
    sbc a,h
    jr nc,sp_mouse_read_x_ok           ; x <= width - 1
sp_mouse_read_x_max:
    ld l,(iy+0)
    ld h,(iy+1)
sp_mouse_read_x_ok:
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
    jr z,sp_mouse_read_y_pos
    ld hl,#0
sp_mouse_read_y_pos:
    bit 7,(iy+3)
    jr nz,sp_mouse_read_y_max          ; height - 1 is below 0
    ld a,(iy+2)
    sub a,l
    ld a,(iy+3)
    sbc a,h
    jr nc,sp_mouse_read_y_ok           ; y <= height - 1
sp_mouse_read_y_max:
    ld l,(iy+2)
    ld h,(iy+3)
sp_mouse_read_y_ok:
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
    ld l,#0
    ld a,c
    or a,a
    jr z,sp_mouse_read_exit
    inc l                       ; 1: x or y changed

sp_mouse_read_exit:
    pop de
    pop de
    pop iy
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

#include <z80.h>

uint8_t sp_mouse_read(sp_mouse_t *m, int16_t width, int16_t height) __z88dk_callee
{
    uint8_t rx = z80_inp(SP_IO_MOUSE_X);
    uint8_t ry = z80_inp(SP_IO_MOUSE_Y);
    int16_t dx;
    int16_t dy;
    int16_t x;
    int16_t y;

    if (!m->primed) {
        m->raw_x = rx;
        m->raw_y = ry;
        m->primed = 1;
        return 0;
    }

    dx = (int8_t)(uint8_t)(rx - m->raw_x);
    dy = (int8_t)(uint8_t)(ry - m->raw_y);
    m->raw_x = rx;
    m->raw_y = ry;

    // Each axis is checked on its own; a jump drops only that axis.
    if (dx < SP_MOUSE_DX_MIN || dx > SP_MOUSE_DX_MAX) dx = 0;
    if (dy < SP_MOUSE_DY_MIN || dy > SP_MOUSE_DY_MAX) dy = 0;

    x = m->x + dx;
    y = m->y - dy;          // the port counts up when the mouse moves up
    if (x < 0) x = 0;
    if (x > width - 1) x = width - 1;
    if (y < 0) y = 0;
    if (y > height - 1) y = height - 1;

    if (x == m->x && y == m->y) return 0;
    m->x = x;
    m->y = y;
    return 1;
}
 */
