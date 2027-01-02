#include <stdint.h>
#include "room/sp_room_inner.h"

static const uint8_t *cover_offset;     /* the offset of the next column, in MMU2 and MMU3 */
static uint8_t cover_row;               /* of the screen, for row 0 of the shape. It wraps */
static uint8_t cover_first;             /* rows of the shape to draw: from this one */
static uint8_t cover_end;               /* up to before this one */
static uint8_t cover_column;            /* in MMU0 and MMU1 */
static uint8_t cover_columns;

/* cover_columns columns from MMU1 to MMU0. A column is runs: the length and
 * the first row. Length 0 ends it. The zxnDMA copies runs from 9 pixels. */
static void columns_cover(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    push ix
    push iy
    ld a,(_cover_columns)
    ld ixl,a
    ld a,(_cover_column)
    ld ixh,a
    ld a,(_cover_first)
    ld iyl,a
    ld a,(_cover_end)
    ld iyh,a
    ld c,#0x6B                  ; the zxnDMA
    ld hl,#cover_program
    ld b,#10
    otir
cover_one:
    ld hl,(_cover_offset)
    ld e,(hl)
    inc hl
    ld d,(hl)
    inc hl
    ld (_cover_offset),hl
    ld hl,#SP_ROOM_DATA
    add hl,de                   ; hl = the first run
    ld a,(hl)
    or a,a
    jr z,cover_column_end
cover_run:
    ld b,a                      ; b = length
    inc hl
    ld e,(hl)                   ; e = first row
    inc hl
    push hl
    ld a,e
    cp a,iyl
    jr c,cover_cut_top
cover_top_done:
    ld a,e
    add a,b
    cp a,iyh
    jr z,cover_cut_done
    jr nc,cover_cut_end
cover_cut_done:
    ld a,(_cover_row)
    add a,e
    ld e,a
    ld l,a
    ld d,ixh                    ; de = the place on the screen
    ld h,d
    set 5,h                     ; hl = the same in the clean picture
    ld a,b
    cp a,#9
    jr c,cover_short
    ld c,#0x6B
    ld a,#0x3D                  ; WR0: A to B, A and the low byte of the length follow
    out (c),a
    out (c),l
    out (c),h
    out (c),b
    ld a,#0xAD                  ; WR4: continuous, B follows
    out (c),a
    out (c),e
    out (c),d
    ld a,#0xCF                  ; load
    out (c),a
    ld a,#0x87                  ; enable: the CPU waits for the copy
    out (c),a
cover_run_done:
    pop hl
    ld a,(hl)
    or a,a
    jp nz,cover_run
cover_column_end:
    inc ixh
    dec ixl
    jp nz,cover_one
    ld c,#0x6B
cover_wait:
    ld a,#0xBF                  ; read status
    out (c),a
    in a,(c)
    and a,#0x20                 ; 0: the end of the block
    jr nz,cover_wait
    pop iy
    pop ix
    ret

cover_short:
    ld c,b
    ld b,#0
    ldir
    jp cover_run_done

cover_cut_top:                  ; a = e, the run begins above
    ld d,a
    ld a,iyl
    sub a,d                     ; a = rows to leave out
    cp a,b
    jr nc,cover_run_done        ; all of them
    ld d,a
    ld a,b
    sub a,d
    ld b,a
    ld e,iyl
    jp cover_top_done

cover_cut_end:                  ; a = row after the run
    sub a,iyh                   ; a = rows to leave out
    ld d,a
    ld a,b
    sub a,d
    jr c,cover_run_done
    jr z,cover_run_done
    ld b,a
    jp cover_cut_done

cover_program:
    defb 0x83                   ; disable
    defb 0x65, 0x00, 0x00       ; WR0: A to B, length
    defb 0x54, 0x02             ; WR1: A is memory and counts up, cycle length 2
    defb 0x50, 0x22, 0x00       ; WR2: B is memory and counts up, cycle length 2
    defb 0x82                   ; WR5: stop at the end
__endasm;
}

/* The same routine in C, for reading. It is not compiled for the Next.

static void columns_cover(void)
{
    const uint8_t *run;
    uint8_t *to;
    uint8_t n, row, end;

    do {
        run = SP_PTR(SP_ROOM_DATA + *(const uint16_t *)cover_offset);
        cover_offset += 2;
        for (; (n = *run) != 0; run += 2) {
            for (row = run[1], end = row + n; row != end; ++row) {
                if (row < cover_first || row >= cover_end)
                    continue;
                to = SP_PTR(SP_ROOM_TO + ((uint16_t)cover_column << 8 | (uint8_t)(cover_row + row)));
                *to = *(to + (SP_ROOM_FROM - SP_ROOM_TO));
            }
        }
        ++cover_column;
    } while (--cover_columns);
}
 */

void sp_room_cover(const sp_room_shape_t *s, const sp_room_box_t *b)
{
    static sp_room_box_t box;
    static uint16_t left;
    static uint8_t page;
    uint8_t n;

    box.x0 = s->x;
    box.x1 = s->x + s->w - 1;
    box.y0 = s->y;
    box.y1 = s->y + s->h - 1;
    if (!sp_room_cut(&box, b))
        return;
    if (!s->mask_at) {
        sp_room_copy(&box);
        return;
    }
    cover_offset = SP_ROOM_AT(const uint8_t, s->mask_at) + ((uint16_t)(box.x0 - s->x) << 1);
    cover_row = s->y;
    cover_first = box.y0 - s->y;
    cover_end = (uint8_t)(box.y1 - s->y) + 1;
    left = (uint16_t)(box.x1 - box.x0) + 1;
    page = (uint8_t)((uint16_t)box.x0 >> 5);
    cover_column = (uint8_t)box.x0 & 31;
    while (left) {
        n = 32 - cover_column;
        if (n > left)
            n = (uint8_t)left;
        ZXN_WRITE_MMU0(sp_room_page + page);
        ZXN_WRITE_MMU1(sp_room.clean + page);
        cover_columns = n;
        columns_cover();
        left -= n;
        cover_column = 0;
        ++page;
    }
}
