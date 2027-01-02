#include <stdint.h>
#include "room/sp_room_inner.h"

static uint8_t *paint_base;     /* the picture, in MMU2 and MMU3: offsets of its columns, then the columns */
static uint8_t *paint_offset;   /* the offset of the next column */
static int16_t paint_next;      /* to the one after it: 2, or -2 when turned round */
static uint8_t paint_row;       /* of the screen, for row 0 of the picture. It wraps */
static uint8_t paint_first;     /* rows of the picture to draw: from this one */
static uint8_t paint_end;       /* up to before this one */
static uint8_t paint_column;    /* in MMU0 */
static uint8_t paint_columns;

/* The same columns when every row of the picture shows: no run is cut. It is
 * the usual case, and a run costs less here. */
static void columns_paint_all(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    push ix
    push iy
    ld a,(_paint_columns)
    ld ixl,a
    ld a,(_paint_column)
    ld d,a                      ; d = the column
    ld a,(_paint_row)
    ld iyl,a
    ld c,#0x6B                  ; the zxnDMA
    ld hl,#paint_program
    ld b,#10
    otir
    exx
    ld hl,(_paint_offset)
    ld bc,(_paint_next)
    dec bc                      ; from the high byte of one to the low byte of the next
    exx
all_one:
    exx
    ld e,(hl)
    inc hl
    ld d,(hl)
    add hl,bc
    push de
    exx
    pop hl
    ld bc,(_paint_base)
    add hl,bc                   ; hl = the first run
    ld c,#0x6B
    ld a,(hl)
    or a,a
    jr z,all_column_end
all_run:
    ld b,a                      ; b = length
    inc hl
    ld a,iyl
    add a,(hl)
    ld e,a                      ; de = the place on the screen
    inc hl                      ; hl = pixels
    ld a,b
    cp a,#9
    jr c,all_short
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
    ld a,b
    add hl,a                    ; hl = the next run
    ld a,(hl)
    or a,a
    jp nz,all_run
all_column_end:
    inc d
    dec ixl
    jp nz,all_one
    exx
    ld (_paint_offset),hl       ; for the columns in the next page
    exx
    jp paint_wait

all_short:
    ld a,d
    ld c,b
    ld b,#0
    ldir
    ld d,a                      ; the last pixel can be in row 255
    ld c,#0x6B
    ld a,(hl)
    or a,a
    jp nz,all_run
    jp all_column_end
__endasm;
}

/* paint_columns columns. A column is runs: the length, the first row, the
 * pixels. Length 0 ends it. The zxnDMA copies runs from 9 pixels. */
static void columns_paint(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    push ix
    push iy
    ld a,(_paint_columns)
    ld ixl,a
    ld a,(_paint_column)
    ld ixh,a
    ld a,(_paint_first)
    ld iyl,a
    ld a,(_paint_end)
    ld iyh,a
    ld c,#0x6B                  ; the zxnDMA
    ld hl,#paint_program
    ld b,#10
    otir
paint_one:
    ld hl,(_paint_offset)
    ld e,(hl)
    inc hl
    ld d,(hl)
    dec hl
    ld bc,(_paint_next)
    add hl,bc
    ld (_paint_offset),hl
    ld hl,(_paint_base)
    add hl,de                   ; hl = the first run
    ld a,(hl)
    or a,a
    jr z,paint_column_end
paint_run:
    ld b,a                      ; b = length
    inc hl
    ld e,(hl)                   ; e = first row
    inc hl                      ; hl = pixels
    push hl
    push bc
    ld a,e
    cp a,iyl
    jr c,paint_cut_top
paint_top_done:
    ld a,e
    add a,b
    cp a,iyh
    jr z,paint_cut_done
    jr nc,paint_cut_end
paint_cut_done:
    ld a,(_paint_row)
    add a,e
    ld e,a
    ld d,ixh                    ; de = the place on the screen
    ld a,b
    cp a,#9
    jr c,paint_short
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
paint_run_done:
    pop bc
    pop hl
    ld a,b
    add hl,a                    ; hl = the next run
    ld a,(hl)
    or a,a
    jp nz,paint_run
paint_column_end:
    inc ixh
    dec ixl
    jp nz,paint_one
    ld c,#0x6B
paint_wait:
    ld a,#0xBF                  ; read status
    out (c),a
    in a,(c)
    and a,#0x20                 ; 0: the end of the block
    jr nz,paint_wait
    pop iy
    pop ix
    ret

paint_short:
    ld c,b
    ld b,#0
    ldir
    jp paint_run_done

paint_cut_top:                  ; a = e, the run begins above
    ld d,a
    ld a,iyl
    sub a,d                     ; a = rows to leave out
    cp a,b
    jr nc,paint_run_done        ; all of them
    ld d,a
    ld a,b
    sub a,d
    ld b,a
    ld a,d
    add hl,a
    ld e,iyl
    jp paint_top_done

paint_cut_end:                  ; a = row after the run
    sub a,iyh                   ; a = rows to leave out
    ld d,a
    ld a,b
    sub a,d
    jr c,paint_run_done
    jr z,paint_run_done
    ld b,a
    jp paint_cut_done

paint_program:
    defb 0x83                   ; disable
    defb 0x65, 0x00, 0x00       ; WR0: A to B, length
    defb 0x54, 0x02             ; WR1: A is memory and counts up, cycle length 2
    defb 0x50, 0x22, 0x00       ; WR2: B is memory and counts up, cycle length 2
    defb 0x82                   ; WR5: stop at the end
__endasm;
}

/* Both routines in C, for reading. They are not compiled for the Next.

static void columns_paint(void)
{
    const uint8_t *run;
    uint8_t n, row, end;

    do {
        run = paint_base + *(const uint16_t *)paint_offset;
        paint_offset += paint_next;
        for (; (n = *run) != 0; run += n + 2) {
            for (row = run[1], end = row + n; row != end; ++row)
                if (row >= paint_first && row < paint_end)
                    *SP_PTR(SP_ROOM_TO + ((uint16_t)paint_column << 8 | (uint8_t)(paint_row + row)))
                        = run[2 + (uint8_t)(row - run[1])];
        }
        ++paint_column;
    } while (--paint_columns);
}
 */

void sp_room_paint(const sp_room_drawn_t *d) __z88dk_fastcall
{
    static uint16_t left;
    static uint8_t page, skip, all;
    uint8_t n;

    SP_ROOM_MAP(d->page);
    paint_base = SP_PTR(SP_ROOM_DATA + d->ofs);
    skip = (uint8_t)(d->box.x0 - d->x);
    if (d->mirror) {
        paint_offset = paint_base + ((uint16_t)(uint8_t)(d->w - 1 - skip) << 1);
        paint_next = -2;
    } else {
        paint_offset = paint_base + ((uint16_t)skip << 1);
        paint_next = 2;
    }
    paint_row = (uint8_t)d->y;
    paint_first = d->box.y0 - paint_row;
    paint_end = (uint8_t)(d->box.y1 - paint_row) + 1;
    all = !paint_first && paint_end == d->h;
    left = (uint16_t)(d->box.x1 - d->box.x0) + 1;
    page = (uint8_t)((uint16_t)d->box.x0 >> 5);
    paint_column = (uint8_t)d->box.x0 & 31;
    while (left) {
        n = 32 - paint_column;
        if (n > left)
            n = (uint8_t)left;
        ZXN_WRITE_MMU0(sp_room_page + page);
        paint_columns = n;
        if (all)
            columns_paint_all();
        else
            columns_paint();
        left -= n;
        paint_column = 0;
        ++page;
    }
}
