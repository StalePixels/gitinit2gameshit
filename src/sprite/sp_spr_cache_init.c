#include <string.h>
#include "sprite/sprite.h"

void sp_spr_cache_init(sp_spr_cache_t *c, uint8_t *place, uint16_t tiles, uint8_t first, uint8_t count)
{
    if (first > 127)
        count = 0;
    else if (count > (uint8_t)(128 - first))
        count = 128 - first;
    c->place = place;
    c->tiles = tiles;
    c->first = first;
    c->count = count;
    c->hand = first;
    c->now = 2;
    c->fresh = 0;
    memset(c->used, 0, sizeof c->used);
    memset(c->tile_at, 0xFF, sizeof c->tile_at);
    if (tiles)
        memset(place, SP_SPR_NONE, tiles);
}
