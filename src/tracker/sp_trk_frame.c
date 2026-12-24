#include <stdint.h>
#include "mem/mem.h"
#include "tracker/tracker.h"

static uint8_t skip;

static uint8_t stack[128];      /* on_stack has this size too */
static uint8_t *old_sp;

/* Calls fn on a stack of its own. An interrupt runs on the stack of the code
 * it stops, and in a file call that is the small stack of NextZXOS. */
static void on_stack(void (*fn)(void)) __naked __z88dk_fastcall __preserves_regs(iyl,iyh)
{
    (void)fn;
__asm
    ld (_old_sp),sp
    ld sp,_stack + 128
    call on_stack_call
    ld sp,(_old_sp)
    ret
on_stack_call:
    jp (hl)
__endasm;
}

/* The same routine in C, for reading. C has no way to change the stack.

static void on_stack(void (*fn)(void)) __z88dk_fastcall
{
    (void)stack;
    (void)old_sp;
    fn();
}
 */

static void tick(void)
{
    sp_far16(sp_trk_tick, sp_trk_page);
}

void sp_trk_frame(void)
{
    if (sp_trk_hold)
        return;
    if (sp_trk_60hz && ++skip == 6) {
        skip = 0;
        return;
    }
    on_stack(tick);
}
