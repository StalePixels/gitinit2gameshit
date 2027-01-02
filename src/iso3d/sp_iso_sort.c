#include <stdint.h>
#include "iso3d/sp_iso_inner.h"

/* WORKAROUND(z88dk #3217): the plain form is
 * uint8_t sp_iso_orders[2][SP_ISO_MOVERS];  z80asm warns of an integer range
 * where the high byte of the address of an array in a bank is taken. */
static uint8_t orders_room[2][SP_ISO_MOVERS];
uint8_t (*sp_iso_orders)[SP_ISO_MOVERS] = orders_room;

/* 1: mover a is drawn before mover b. Two of the same depth are in the order
 * of the program's list. The movers that do not show go to the
 * end, so that they do not stand between two others. */
static uint8_t first(uint8_t a, uint8_t b, uint8_t new)
{
    const sp_iso_mine_t *p = &sp_iso_mine[a], *q = &sp_iso_mine[b];

    if (p->now.pic == SP_ISO_NONE)
        return 0;
    if (q->now.pic == SP_ISO_NONE)
        return 1;
    if (!sp_iso.before) {
        if (p->depth[new] != q->depth[new])
            return p->depth[new] < q->depth[new];
        return a < b;
    }
    return sp_iso.before(new ? &p->now : &p->was, (const sp_iso_block_t *)(new ? &q->now : &q->was));
}

/* Each order starts from the one that it was, so few of them move. */
void sp_iso_sort(void)
{
    uint8_t new, n, k, m;
    uint8_t *o;

    for (new = 0; new != 2; ++new) {
        o = sp_iso_orders[new];
        for (n = 1; n < SP_ISO_MOVERS; ++n) {
            m = o[n];
            for (k = n; k && first(m, o[k - 1], new); --k)
                o[k] = o[k - 1];
            o[k] = m;
        }
    }
}
