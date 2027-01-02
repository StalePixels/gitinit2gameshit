#include <stdint.h>
#include "room/sp_room_inner.h"

static uint8_t *copy_at;        /* the first pixel, in MMU0. In MMU1 it is at 0x2000 more */
static uint16_t copy_rows;
static uint8_t copy_columns;

/* copy_columns columns of copy_rows pixels from MMU1 to MMU0. The zxnDMA gets
 * the length and the row once, and for each column only the addresses. In
 * continuous mode it holds the CPU until the column is copied. */
static void columns_copy(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld c,#0x6B                  ; the zxnDMA
    ld a,#0x83                  ; disable
    out (c),a
    ld a,#0x65                  ; WR0: A to B, length follows
    out (c),a
    ld hl,(_copy_rows)
    out (c),l
    out (c),h
    ld hl,#copy_program
    ld b,#6
    otir                        ; WR1, WR2, WR5
    ld hl,(_copy_at)
    ld a,#0xA5                  ; WR4: continuous, low byte of B follows
    out (c),a
    out (c),l
    ld d,h                      ; d = high byte in MMU0
    set 5,h                     ; h = the same in MMU1
    ld a,(_copy_columns)
    ld b,a
    ld e,#0xCF                  ; load
copy_column:
    ld a,#0x1D                  ; WR0: A to B, A follows
    out (c),a
    out (c),l
    out (c),h
    ld a,#0xA9                  ; WR4: continuous, high byte of B follows
    out (c),a
    out (c),d
    out (c),e
    ld a,#0x87                  ; enable
    out (c),a
    inc d
    inc h
    djnz copy_column
copy_wait:
    ld a,#0xBF                  ; read status
    out (c),a
    in a,(c)
    and a,#0x20                 ; 0: the end of the block
    jr nz,copy_wait
    ret
copy_program:
    defb 0x54, 0x02             ; WR1: A is memory and counts up, cycle length 2
    defb 0x50, 0x22, 0x00       ; WR2: B is memory and counts up, cycle length 2
    defb 0x82                   ; WR5: stop at the end
__endasm;
}

/* The same routine in C, for reading. It is not compiled for the Next.

static void columns_copy(void)
{
    uint8_t *to = copy_at;

    do {
        memcpy(to, to + (SP_ROOM_FROM - SP_ROOM_TO), copy_rows);
        to += 256;
    } while (--copy_columns);
}
 */

void sp_room_copy(const sp_room_box_t *b) __z88dk_fastcall
{
    static uint16_t left;
    static uint8_t page, column, y;
    uint8_t n;

    left = (uint16_t)(b->x1 - b->x0) + 1;
    y = b->y0;
    copy_rows = b->y1;
    copy_rows -= y;
    ++copy_rows;
    page = (uint8_t)((uint16_t)b->x0 >> 5);
    column = (uint8_t)b->x0 & 31;
    while (left) {
        n = 32 - column;
        if (n > left)
            n = (uint8_t)left;
        ZXN_WRITE_MMU0(sp_room_page + page);
        ZXN_WRITE_MMU1(sp_room.clean + page);
        copy_at = SP_PTR(SP_ROOM_TO + ((uint16_t)column << 8 | y));
        copy_columns = n;
        columns_copy();
        left -= n;
        column = 0;
        ++page;
    }
}
