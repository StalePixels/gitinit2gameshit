#include <stdint.h>
#include <stddef.h>
#include "iso3d/sp_iso_inner.h"

int16_t sp_iso_of[3];
int16_t sp_iso_at_x, sp_iso_at_y;

/* Offsets in sp_iso_view_t, for the assembly. The array has a size of -1,
 * which stops the compiler, when one does not match the struct. */
#define V_XX     0
#define V_XY     1
#define V_YX     2
#define V_YY     3
#define V_YZ     4
#define V_SHIFT  5
#define V_DX     6
#define V_DY     7
#define V_DZ     8
typedef char sp_iso_sum_offsets_t[offsetof(sp_iso_t, view) == 0 && offsetof(sp_iso_view_t, xy) == V_XY
    && offsetof(sp_iso_view_t, yx) == V_YX && offsetof(sp_iso_view_t, yy) == V_YY && offsetof(sp_iso_view_t, yz) == V_YZ
    && offsetof(sp_iso_view_t, shift) == V_SHIFT && offsetof(sp_iso_view_t, dx) == V_DX
    && offsetof(sp_iso_view_t, dy) == V_DY && offsetof(sp_iso_view_t, dz) == V_DZ ? 1 : -1];

void sp_iso_sum(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld hl,#0
    ld de,(_sp_iso_of)
    ld a,(_sp_iso+V_XX)
    call sp_iso_sum_add
    ld de,(_sp_iso_of+2)
    ld a,(_sp_iso+V_XY)
    call sp_iso_sum_add
    call sp_iso_sum_shift
    ld (_sp_iso_at_x),hl
    ld hl,#0
    ld de,(_sp_iso_of)
    ld a,(_sp_iso+V_YX)
    call sp_iso_sum_add
    ld de,(_sp_iso_of+2)
    ld a,(_sp_iso+V_YY)
    call sp_iso_sum_add
    ld de,(_sp_iso_of+4)
    ld a,(_sp_iso+V_YZ)
    neg
    call sp_iso_sum_add
    call sp_iso_sum_shift
    ld (_sp_iso_at_y),hl
    ret

sp_iso_sum_shift:
    ld a,(_sp_iso+V_SHIFT)
    or a,a
    ret z
    ld b,a
sp_iso_sum_shift_1:
    sra h
    rr l
    djnz sp_iso_sum_shift_1
    ret

    ; hl = hl + de * a. a is -128 to 127. Changes af, bc, de.
    ; de * a is e * a + 256 * d * a, with a as 0 to 255. For an a below 0
    ; that is 256 * de too much.
sp_iso_sum_add:
    or a,a
    ret z
    dec a
    jr z,sp_iso_sum_one
    inc a
    ld b,d
    ld c,e
    ld d,a
    mul d,e
    add hl,de
    ld d,a
    ld e,b
    mul d,e
    or a,a
    jp p,sp_iso_sum_plus
    ld a,e
    sub a,c
    ld e,a
sp_iso_sum_plus:
    ld a,h
    add a,e
    ld h,a
    ret
sp_iso_sum_one:
    add hl,de
    ret
__endasm;
}

/* The same routine in C, with the same result, for reading. It is not compiled for
 * the Next.

void sp_iso_sum(void)
{
    const sp_iso_view_t *v = &sp_iso.view;

    sp_iso_at_x = (int16_t)(sp_iso_of[0] * v->xx + sp_iso_of[1] * v->xy) >> v->shift;
    sp_iso_at_y = (int16_t)(sp_iso_of[0] * v->yx + sp_iso_of[1] * v->yy - sp_iso_of[2] * v->yz) >> v->shift;
}
 */

int16_t sp_iso_sum_depth(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld hl,#0
    ld de,(_sp_iso_of)
    ld a,(_sp_iso+V_DX)
    call sp_iso_sum_add
    ld de,(_sp_iso_of+2)
    ld a,(_sp_iso+V_DY)
    call sp_iso_sum_add
    ld de,(_sp_iso_of+4)
    ld a,(_sp_iso+V_DZ)
    jp sp_iso_sum_add
__endasm;
}

/* The same routine in C, with the same result, for reading. It is not compiled for
 * the Next.

int16_t sp_iso_sum_depth(void)
{
    const sp_iso_view_t *v = &sp_iso.view;

    return (int16_t)(sp_iso_of[0] * v->dx + sp_iso_of[1] * v->dy + sp_iso_of[2] * v->dz);
}
 */
