#include <stdint.h>
#include "room/sp_room_inner.h"

void sp_room_stop(uint8_t n)
{
    sp_room_act(n, SP_ROOM_STAND, sp_room_cast[n].facing);
}
