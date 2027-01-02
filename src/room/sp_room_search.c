#include <stdint.h>
#include "room/sp_room_inner.h"
#include "dma/dma.h"

static uint8_t *search_read;        /* the cells at distance search_far */
static uint8_t *search_end;
static uint8_t *search_one;         /* where the cells at one more go */
static uint8_t *search_two;         /* and at two more */
static uint8_t search_far;

/* Every cell in the queue gives its neighbours a distance when theirs is
 * larger: 1 more up and down, where a cell is 4 pixels, and 2 more to the
 * sides, where it is 8, and across a corner. A corner needs both cells beside
 * it. A cell that is blocked has 0, so nothing is larger there. */
static void search_spread(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    push ix
    ld a,(_search_far)
    inc a
    ld e,a                      ; e = one more
    inc a
    ld d,a                      ; d = two more
    exx
    ld hl,(_search_one)
    ld de,(_search_two)
    exx
    ld ix,(_search_read)
search_cell:
    ld bc,(_search_end)
    ld a,ixl
    cp a,c
    jr nz,search_take
    ld a,ixh
    cp a,b
    jr z,search_done
search_take:
    ld l,(ix+0)
    ld h,(ix+1)
    inc ix
    inc ix
    ld a,(hl)
    inc a
    cp a,e
    jr nz,search_cell           ; it has got a smaller one since
    ld b,#0                     ; bit 0: open to the left. bit 1: to the right
    dec hl
    ld a,(hl)
    or a,a
    jr z,search_left_shut
    set 0,b
    call search_two_more
search_left_shut:
    inc hl
    inc hl
    ld a,(hl)
    or a,a
    jr z,search_right_shut
    set 1,b
    call search_two_more
search_right_shut:
    ld a,l
    sub a,#65
    ld l,a
    jr nc,search_up
    dec h
search_up:                      ; hl = the cell above
    ld a,(hl)
    or a,a
    jr z,search_up_shut
    call search_row
search_up_shut:
    ld a,#128
    add hl,a                    ; hl = the cell below
    ld a,(hl)
    or a,a
    jr z,search_cell
    call search_row
    jr search_cell

search_done:
    exx
    ld (_search_one),hl
    ld (_search_two),de
    exx
    pop ix
    ret

search_row:                     ; an open cell above or below, and its sides
    ld a,e
    cp a,(hl)
    jr nc,search_row_sides
    ld (hl),e
    push hl
    exx
    pop bc
    ld (hl),c
    inc hl
    ld (hl),b
    inc hl
    exx
search_row_sides:
    bit 0,b
    jr z,search_row_right
    dec hl
    call search_two_more
    inc hl
search_row_right:
    bit 1,b
    ret z
    inc hl
    call search_two_more
    dec hl
    ret

search_two_more:                ; hl = a cell. d when that is less
    ld a,d
    cp a,(hl)
    ret nc
    ld (hl),d
    push hl
    exx
    pop bc
    ld a,c
    ld (de),a
    inc de
    ld a,b
    ld (de),a
    inc de
    exx
    ret
__endasm;
}

/* The same routine in C, for reading. It is not compiled for the Next.

static void more(uint8_t *cell, uint8_t n, uint8_t ***queue)
{
    if (*cell > n) {
        *cell = n;
        *(*queue)++ = cell;
    }
}

static void search_spread(void)
{
    uint8_t **read = (uint8_t **)search_read, **one = (uint8_t **)search_one, **two = (uint8_t **)search_two;
    uint8_t *cell, *other;
    uint8_t n = search_far, left, right, i;

    while (read != (uint8_t **)search_end) {
        cell = *read++;
        if (*cell != n)
            continue;
        left = *(cell - 1);
        right = *(cell + 1);
        more(cell - 1, n + 2, &two);
        more(cell + 1, n + 2, &two);
        for (i = 0; i != 2; ++i) {
            other = i ? cell + 64 : cell - 64;
            if (!*other)
                continue;
            more(other, n + 1, &one);
            if (left)
                more(other - 1, n + 2, &two);
            if (right)
                more(other + 1, n + 2, &two);
        }
    }
    search_one = (uint8_t *)one;
    search_two = (uint8_t *)two;
}
 */

void sp_room_search(uint8_t *from, uint8_t *to)
{
    static uint8_t *start, *start_one, *start_two;
    uint8_t *t;

    sp_dma_copy(SP_PTR(SP_ROOM_WALK_ALL), SP_PTR(SP_ROOM_FAR_ALL), SP_ROOM_MAP_BYTES);
    start = SP_PTR(SP_ROOM_QUEUES);
    search_one = start_one = start + SP_ROOM_QUEUE;
    search_two = start_two = start_one + SP_ROOM_QUEUE;
    *from = 1;
    *(uint8_t **)start = from;
    search_end = start + 2;
    /* A distance fits in a byte: 253 and two more. */
    for (search_far = 1; search_far != 253; ++search_far) {
        search_read = start;
        search_spread();
        if (*to == search_far || (search_one == start_one && search_two == start_two))
            break;
        t = start;
        start = start_one;              /* the three take turns */
        start_one = start_two;
        start_two = t;
        search_end = search_one;
        search_one = search_two;
        search_two = t;
    }
}
