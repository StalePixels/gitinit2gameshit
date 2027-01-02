#include <stdint.h>
#include "room/sp_room_inner.h"

void sp_room_act(uint8_t n, uint8_t action, uint8_t facing)
{
    sp_room_char_t *c = &sp_room_cast[n];

    c->walking = 0;
    c->action = action;
    c->facing = facing;
    c->step = 0;
    c->left = 0;
    c->playing = 1;
}
