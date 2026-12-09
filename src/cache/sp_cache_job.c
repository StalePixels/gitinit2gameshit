#include <stdint.h>
#include <arch/zxn.h>
#include "cache/cache.h"

/* The settings that stay from one transfer to the next go first: the mode
 * flags, row length, strides, transparent colour and fill value, both ports
 * as memory counting up with a cycle length of 2, stop at the end of the
 * block, and the rows of a transfer. Each transfer then sends only the source
 * address (0xD7 and a WR0 with the port A address), the destination address
 * (0xDB and a WR4 with the port B address), load and enable, and reads the
 * status until bit 5 is 0 (zxnddma.gde, "Important notes", note 1).
 *
 * During the transfers the main registers hold the destination (B:HL) and its
 * step (DE), with C = 0x6B; the alternate registers hold the source (B':HL')
 * and its step (DE'). IX counts the transfers; the rows of the last one wait
 * on the stack. In physical mode an address carries from bit 15 into bit 16,
 * so the steps carry into B and B'. */
void sp_cache_job(const sp_cache_job_t *job) __naked __preserves_regs(iyl,iyh) __z88dk_fastcall
{
    (void)job;
__asm
    push ix
    push hl
    pop ix                      ; ix = job

    ld c,#__IO_DMA
    ld a,#0xC3                  ; reset
    out (c),a
    ld a,#0xDF                  ; mode flags:
    out (c),a
    ld a,(ix+24)
    or a,#0x03                  ; physical addresses and 2D, with the job's flags
    out (c),a
    ld a,#0xE3                  ; row length
    out (c),a
    ld a,(ix+8)
    out (c),a
    ld a,(ix+9)
    out (c),a
    ld a,#0xEB                  ; port A stride
    out (c),a
    ld a,(ix+10)
    out (c),a
    ld a,(ix+11)
    out (c),a
    ld a,#0xEF                  ; port B stride
    out (c),a
    ld a,(ix+12)
    out (c),a
    ld a,(ix+13)
    out (c),a
    ld a,#0xF3                  ; transparent colour
    out (c),a
    ld a,(ix+25)
    out (c),a
    ld a,#0xF7                  ; fill value
    out (c),a
    ld a,(ix+25)
    out (c),a
    ld a,#0x54                  ; WR1: port A memory, counts up, timing follows
    out (c),a
    ld a,#0x02                  ; cycle length 2
    out (c),a
    ld a,#0x50                  ; WR2: port B memory, counts up, timing follows
    out (c),a
    ld a,#0x02                  ; cycle length 2
    out (c),a
    ld a,#0x82                  ; WR5: stop at the end of the block
    out (c),a
    ld a,#0xE7                  ; rows in each transfer
    out (c),a
    ld a,(ix+14)
    out (c),a
    ld a,(ix+15)
    out (c),a

    ld l,(ix+18)
    ld h,(ix+19)
    push hl                     ; the rows of the last transfer
    ld l,(ix+16)
    ld h,(ix+17)
    push hl                     ; the transfers of a full number of rows

    exx
    ld l,(ix+0)
    ld h,(ix+1)
    ld b,(ix+2)                 ; b':hl' = source
    ld e,(ix+20)
    ld d,(ix+21)                ; de' = source step
    exx
    ld l,(ix+4)
    ld h,(ix+5)
    ld b,(ix+6)                 ; b:hl = destination
    ld e,(ix+22)
    ld d,(ix+23)                ; de = destination step

    pop ix
    ld a,ixh
    or a,ixl
    jr z,sp_cache_job_tail

sp_cache_job_loop:
    call sp_cache_job_go
    exx
    add hl,de
    jr nc,sp_cache_job_a
    inc b
sp_cache_job_a:
    exx
    add hl,de
    jr nc,sp_cache_job_b
    inc b
sp_cache_job_b:
    dec ix
    ld a,ixh
    or a,ixl
    jr nz,sp_cache_job_loop

sp_cache_job_tail:
    pop ix
    ld a,ixh
    or a,ixl
    jr z,sp_cache_job_end
    ld a,#0xE7                  ; rows in the last transfer
    out (c),a
    ld a,ixl
    out (c),a
    ld a,ixh
    out (c),a
    call sp_cache_job_go

sp_cache_job_end:
    ld a,#0xC3                  ; reset: physical, 2D, transparent and fill off
    out (c),a
    pop ix
    ret

; One transfer from b':hl' to b:hl, to the end of its block.
sp_cache_job_go:
    exx
    ld a,#0xD7                  ; port A address bits 23:16
    out (#__IO_DMA),a
    ld a,b
    out (#__IO_DMA),a
    ld a,#0x1D                  ; WR0: A to B, port A address
    out (#__IO_DMA),a
    ld a,l
    out (#__IO_DMA),a
    ld a,h
    out (#__IO_DMA),a
    exx
    ld a,#0xDB                  ; port B address bits 23:16
    out (c),a
    out (c),b
    ld a,#0xAD                  ; WR4: continuous, port B address
    out (c),a
    out (c),l
    out (c),h
    ld a,#0xCF                  ; load
    out (c),a
    ld a,#0x87                  ; enable
    out (c),a
sp_cache_job_wait:
    ld a,#0xBF                  ; read the status byte
    out (c),a
    in a,(c)
    and a,#0x20                 ; bit 5: 1 until the end of the block
    jr nz,sp_cache_job_wait
    ret
__endasm;
}

/* The same in C, for reference: not compiled.

#include <z80.h>

static void sp_cache_job_go(uint32_t src, uint32_t dst)
{
    z80_outp(__IO_DMA, 0xD7); z80_outp(__IO_DMA, src >> 16);
    z80_outp(__IO_DMA, 0x1D); z80_outp(__IO_DMA, src); z80_outp(__IO_DMA, src >> 8);
    z80_outp(__IO_DMA, 0xDB); z80_outp(__IO_DMA, dst >> 16);
    z80_outp(__IO_DMA, 0xAD); z80_outp(__IO_DMA, dst); z80_outp(__IO_DMA, dst >> 8);
    z80_outp(__IO_DMA, 0xCF);
    z80_outp(__IO_DMA, 0x87);
    do z80_outp(__IO_DMA, 0xBF); while (z80_inp(__IO_DMA) & 0x20);
}

void sp_cache_job(const sp_cache_job_t *job)
{
    uint32_t src = job->src, dst = job->dst;
    uint16_t n;

    z80_outp(__IO_DMA, 0xC3);
    z80_outp(__IO_DMA, 0xDF); z80_outp(__IO_DMA, job->flags | 0x03);
    z80_outp(__IO_DMA, 0xE3); z80_outp(__IO_DMA, job->len); z80_outp(__IO_DMA, job->len >> 8);
    z80_outp(__IO_DMA, 0xEB); z80_outp(__IO_DMA, job->src_stride); z80_outp(__IO_DMA, job->src_stride >> 8);
    z80_outp(__IO_DMA, 0xEF); z80_outp(__IO_DMA, job->dst_stride); z80_outp(__IO_DMA, job->dst_stride >> 8);
    z80_outp(__IO_DMA, 0xF3); z80_outp(__IO_DMA, job->colour);
    z80_outp(__IO_DMA, 0xF7); z80_outp(__IO_DMA, job->colour);
    z80_outp(__IO_DMA, 0x54); z80_outp(__IO_DMA, 0x02);
    z80_outp(__IO_DMA, 0x50); z80_outp(__IO_DMA, 0x02);
    z80_outp(__IO_DMA, 0x82);
    z80_outp(__IO_DMA, 0xE7); z80_outp(__IO_DMA, job->rows); z80_outp(__IO_DMA, job->rows >> 8);
    for (n = job->count; n; --n) {
        sp_cache_job_go(src, dst);
        src += job->src_step;
        dst += job->dst_step;
    }
    if (job->last) {
        z80_outp(__IO_DMA, 0xE7); z80_outp(__IO_DMA, job->last); z80_outp(__IO_DMA, job->last >> 8);
        sp_cache_job_go(src, dst);
    }
    z80_outp(__IO_DMA, 0xC3);
}
*/
