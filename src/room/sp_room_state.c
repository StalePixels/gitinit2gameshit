#include <stdint.h>
#include "room/sp_room_inner.h"

/* What the program, the engine in its bank and the interrupt share. */
sp_room_t sp_room;
sp_room_char_t sp_room_cast[SP_ROOM_CAST];
sp_mouse_t sp_room_mouse;

volatile uint8_t sp_room_ready;
volatile uint8_t sp_room_next;
volatile uint8_t sp_room_pressed;
volatile int16_t sp_room_press_x;
volatile uint8_t sp_room_press_y;
