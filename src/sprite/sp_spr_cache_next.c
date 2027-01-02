#include "sprite/sprite.h"

/* used[p] is the picture that used pattern p last. Pictures are numbered 2 to
 * 255. When the number goes round, the picture before it becomes 1 and every
 * older one 0, so a number from the last round never matches a new one. */
void sp_spr_cache_next(sp_spr_cache_t *c)
{
    uint8_t *u;
    uint8_t n;

    if (++c->now)
        return;
    c->now = 2;
    u = c->used;
    for (n = 128; n; --n, ++u)
        *u = *u == 255 ? 1 : 0;
}
