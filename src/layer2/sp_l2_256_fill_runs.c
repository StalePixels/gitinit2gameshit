#define SP_L2_INTERNAL
#include <stdint.h>
#include "layer2/layer2.h"

/* D = colour and E = background for the whole routine. A run to the left or
 * right has B = y and C = the start x. A run up or down has C = x, the start
 * y on the stack, and B = the pixels left to the edge of the screen, so B
 * also gives y when the run crosses into the next 16K part (port method) or
 * 8K page (MMU method). sp_l2_256_fr_at maps the part or page of a row. */
void sp_l2_256_fill_runs(uint8_t x, uint8_t y, uint8_t dir, uint8_t colour, uint8_t background) __naked __preserves_regs(iyl,iyh) __z88dk_callee
{
    (void)x;
    (void)y;
    (void)dir;
    (void)colour;
    (void)background;
__asm
#ifndef SP_L2_IRQ_ON
    EXTERN  _z80_get_int_state
    EXTERN  _z80_set_int_state_fastcall
#endif
#ifdef SP_L2_MMU_METHOD
    defc    sp_l2_256_fr_rows = 0x1F        ; bits of H that count rows in the window
#else
    defc    sp_l2_256_fr_rows = 0x3F
#endif
    ; Callee: the arguments come off the stack and the return address goes
    ; back where the last of them was.
    pop     bc                      ; BC = return address
    pop     hl                      ; L = x, H = y
    pop     de                      ; E = dir, D = colour
    dec     sp
    pop     af                      ; A = background
    push    bc
    ld      c,l
    ld      b,h                     ; C = x, B = y
    ld      h,e                     ; H = dir
    ld      e,a                     ; E = background
#ifndef SP_L2_IRQ_ON
    push    hl
    push    bc
    push    de
    call    _z80_get_int_state      ; L = interrupt state
    di
    ld      a,l
    pop     de
    pop     bc
    pop     hl
    ld      l,a
#endif
    ld      a,h                     ; A = dir
    push    bc
#ifndef SP_L2_MMU_METHOD
    ld      bc,#__IO_LAYER_2_CONFIG
    in      h,(c)
    res     4,h
    res     5,h                     ; H = port 0x123B value to put back
    ex      af,af
    ld      a,h
    and     a,#0x02                 ; keep the display bit
    or      a,#0x05                 ; map Layer 2 for reads and writes at 0x0000-0x3FFF
    out     (c),a
    ex      af,af
#else
    ld      bc,#__IO_NEXTREG_REG
    ld      h,#0x50 + SP_L2_MMU_SLOT
    out     (c),h
    inc     b
    in      h,(c)                   ; H = page in the slot, to put back
#endif
    pop     bc
    push    hl                      ; what to put back, and the interrupt state
    or      a,a
    jr      z,sp_l2_256_fr_left
    dec     a
    jr      z,sp_l2_256_fr_right
    push    bc                      ; the start y, for every run up or down
    dec     a
    jr      z,sp_l2_256_fr_up

    ; Runs down.
sp_l2_256_fr_down:
    ld      a,#192
    sub     a,b
    ld      h,b
    ld      b,a                     ; B = pixels from y to the bottom edge
    ld      a,h
    ld      l,c
    call    sp_l2_256_fr_at
sp_l2_256_fr_down_loop:
    ld      a,(hl)
    cp      a,e
    jr      nz,sp_l2_256_fr_down_next
    ld      (hl),d
    inc     h
    ld      a,h
    and     a,#sp_l2_256_fr_rows
    jr      z,sp_l2_256_fr_down_part
    djnz    sp_l2_256_fr_down_loop
    jr      sp_l2_256_fr_down_next
sp_l2_256_fr_down_part:
    ld      a,#193
    sub     a,b                     ; the row below
    call    sp_l2_256_fr_at
    djnz    sp_l2_256_fr_down_loop
sp_l2_256_fr_down_next:
    call    sp_l2_256_fr_column
    jr      z,sp_l2_256_fr_down
    jr      sp_l2_256_fr_end_column

    ; Runs up.
sp_l2_256_fr_up:
    ld      a,b
    inc     b                       ; B = pixels from y to the top edge
    ld      l,c
    call    sp_l2_256_fr_at
sp_l2_256_fr_up_loop:
    ld      a,(hl)
    cp      a,e
    jr      nz,sp_l2_256_fr_up_next
    ld      (hl),d
    ld      a,h
    and     a,#sp_l2_256_fr_rows
    jr      z,sp_l2_256_fr_up_part
    dec     h
    djnz    sp_l2_256_fr_up_loop
    jr      sp_l2_256_fr_up_next
sp_l2_256_fr_up_part:
    ld      a,b
    sub     a,#2                    ; the row above
    call    sp_l2_256_fr_at
    djnz    sp_l2_256_fr_up_loop
sp_l2_256_fr_up_next:
    call    sp_l2_256_fr_column
    jr      z,sp_l2_256_fr_up
sp_l2_256_fr_end_column:
    pop     bc
    jr      sp_l2_256_fr_end

    ; Runs to the right.
sp_l2_256_fr_right:
    call    sp_l2_256_fr_row
sp_l2_256_fr_right_run:
    ld      a,(hl)
    cp      a,e
    jr      nz,sp_l2_256_fr_right_next
    ld      (hl),d
    inc     l
    jr      nz,sp_l2_256_fr_right_run
sp_l2_256_fr_right_next:
    call    sp_l2_256_fr_row_above
    jr      z,sp_l2_256_fr_right_run
    jr      sp_l2_256_fr_end

    ; Runs to the left. The pixel at x 0 is apart from the loop, which ends
    ; when L gets there.
sp_l2_256_fr_left:
    call    sp_l2_256_fr_row
sp_l2_256_fr_left_run:
    ld      a,l
    or      a,a
    jr      z,sp_l2_256_fr_left_edge
sp_l2_256_fr_left_loop:
    ld      a,(hl)
    cp      a,e
    jr      nz,sp_l2_256_fr_left_next
    ld      (hl),d
    dec     l
    jr      nz,sp_l2_256_fr_left_loop
sp_l2_256_fr_left_edge:
    ld      a,(hl)
    cp      a,e
    jr      nz,sp_l2_256_fr_left_next
    ld      (hl),d
sp_l2_256_fr_left_next:
    call    sp_l2_256_fr_row_above
    jr      z,sp_l2_256_fr_left_run

sp_l2_256_fr_end:
    pop     hl                      ; H = port value or slot page, L = interrupt state
#ifndef SP_L2_MMU_METHOD
    ld      bc,#__IO_LAYER_2_CONFIG
    ld      a,#0x10
    out     (c),a                   ; 16K bank offset back to 0
    out     (c),h                   ; port 0x123B back
#else
    ld      a,h
    nextreg __REG_MMU0 + SP_L2_MMU_SLOT,a ; the slot page back
#endif
#ifdef SP_L2_IRQ_ON
    ret
#else
    jp      _z80_set_int_state_fastcall
#endif

    ; The next start pixel of runs up and down: C + 1, at the start y, which
    ; is on the stack above the return address. B = the start y. Z when the
    ; pixel is there and is the background.
sp_l2_256_fr_column:
    pop     hl
    pop     af                      ; A = the start y
    push    af
    push    hl
    ld      b,a
    inc     c
    jr      z,sp_l2_256_fr_none     ; past the right edge
    jr      sp_l2_256_fr_test

    ; The next start pixel of runs left and right: row B - 1 at column C.
    ; HL = its address. Z when the pixel is there and is the background.
sp_l2_256_fr_row_above:
    ld      a,b
    or      a,a
    jr      z,sp_l2_256_fr_none     ; past the top edge
    dec     b
sp_l2_256_fr_test:
    call    sp_l2_256_fr_row
    ld      a,(hl)
    cp      a,e
    ret
sp_l2_256_fr_none:
    inc     a                       ; NZ
    ret     nz
    inc     a
    ret

    ; HL = the address of the pixel at row B, column C, with its part or page
    ; mapped. sp_l2_256_fr_at: row A, column L. Both change only A, F and HL.
sp_l2_256_fr_row:
    ld      a,b
    ld      l,c
sp_l2_256_fr_at:
    push    bc
    ld      h,a
#ifndef SP_L2_MMU_METHOD
    rlca
    rlca
    and     a,#0x03
    or      a,#0x10                 ; a write that sets the 16K bank offset: part y / 64
    ld      bc,#__IO_LAYER_2_CONFIG
    out     (c),a
    ld      a,h
    and     a,#0x3F
#else
    ld      bc,#__IO_NEXTREG_REG
    ld      a,#0x12
    out     (c),a
    inc     b
    in      a,(c)
    and     a,#0x7F
    add     a,a
    ld      b,a                     ; B = first 8K page of Layer 2
    ld      a,h
    rlca
    rlca
    rlca
    and     a,#0x07                 ; A = y / 32, the 8K page inside Layer 2
    add     a,b
    nextreg __REG_MMU0 + SP_L2_MMU_SLOT,a
    ld      a,h
    and     a,#0x1F
    or      a,#SP_L2_MMU_SLOT << 5
#endif
    ld      h,a
    pop     bc
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

void sp_l2_256_fill_runs(uint8_t x, uint8_t y, uint8_t dir, uint8_t colour, uint8_t background) __z88dk_callee
{
    SP_L2_STATE;
    uint8_t pg, px, py;
    uint8_t *p;

    SP_L2_BEGIN(SP_L2_PORT_READ_ENABLE | IL2C_ENABLE_LOWER_16K);
    do {
        px = x;
        py = y;
        for (;;) {                                   // one run
            pg = py >> 5;
            SP_L2_PAGE(pg);
            p = SP_L2_PTR(pg, ((uint16_t)(py & 31) << 8) | px);
            if (*p != background)
                break;
            *p = colour;
            if (dir == SP_L2_RUN_LEFT  && px-- == 0) break;
            if (dir == SP_L2_RUN_RIGHT && ++px == 0) break;
            if (dir == SP_L2_RUN_UP    && py-- == 0) break;
            if (dir == SP_L2_RUN_DOWN  && ++py == 192) break;
        }
        if (dir <= SP_L2_RUN_RIGHT) {                // the next start pixel
            if (y-- == 0)
                break;
        } else if (++x == 0) {
            break;
        }
        pg = y >> 5;
        SP_L2_PAGE(pg);
    } while (*SP_L2_PTR(pg, ((uint16_t)(y & 31) << 8) | x) == background);
    SP_L2_END();
}
 */
