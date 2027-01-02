#include <stdint.h>
#include "room/sp_room_inner.h"

void sp_room_show(void)
{
    int16_t x;
    uint8_t high;

    if (sp_room_ready) {
        ZXN_NEXTREGA(REG_LAYER_2_RAM_BANK, sp_room_next);
        sp_room_ready = 0;
    }
    sp_mouse_320_update(&sp_room_mouse);
    if (sp_room_mouse.pressed) {
        sp_room_pressed = sp_room_mouse.pressed;
        sp_room_press_x = sp_room_mouse.x;
        sp_room_press_y = (uint8_t)sp_room_mouse.y;
    }
    x = sp_room_mouse.x - sp_room.hot_x;            /* 9 bits: it wraps at 512 */
    high = (uint8_t)((uint16_t)x >> 8) & 1;
    IO_SPRITE_SLOT = 0;
    IO_SPRITE_ATTRIBUTE = (uint8_t)x;
    x = sp_room_mouse.y - sp_room.hot_y;
    IO_SPRITE_ATTRIBUTE = (uint8_t)x;
    IO_SPRITE_ATTRIBUTE = high;
    if (sp_room.pointer == SP_ROOM_NO_POINTER) {
        IO_SPRITE_ATTRIBUTE = 0;
        return;
    }
    IO_SPRITE_ATTRIBUTE = 0xC0 | sp_room.pointer;   /* visible, and a fifth byte */
    IO_SPRITE_ATTRIBUTE = (uint8_t)((uint16_t)x >> 8) & 1;
}
