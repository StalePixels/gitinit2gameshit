#include <stdint.h>
#include <z80.h>
#include <intrinsic.h>
#include "room/sp_room_inner.h"

uint8_t sp_room_click(sp_room_click_t *c) __z88dk_fastcall
{
    uint8_t ints = z80_get_int_state();

    intrinsic_di();                 /* the three belong to one press */
    c->buttons = sp_room_pressed;
    c->x = sp_room_press_x;
    c->y = sp_room_press_y;
    sp_room_pressed = 0;
    z80_set_int_state(ints);
    return c->buttons;
}
