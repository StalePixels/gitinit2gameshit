#include <stdint.h>
#include "room/sp_room_inner.h"

void sp_room_put(uint8_t n, int16_t x, uint8_t y, uint8_t facing)
{
    sp_room_cast[n].x = x;
    sp_room_cast[n].y = y;
    sp_room_act(n, SP_ROOM_STAND, facing);
}
