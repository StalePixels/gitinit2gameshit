#include <stdint.h>
#include <string.h>
#include <z80.h>
#include <intrinsic.h>
#include "room/sp_room_inner.h"
#include "dma/dma.h"
#include "layer2/layer2.h"
#include "sprite/sprite.h"

sp_room_box_t sp_room_edge;
sp_room_way_t sp_room_ways[SP_ROOM_CAST];
sp_room_side_t sp_room_sides[2];
uint8_t sp_room_side;
uint8_t sp_room_page;

void sp_room_start(void)
{
    SP_ROOM_KEEP;
    uint8_t ints = z80_get_int_state();

    intrinsic_di();
    sp_room_ready = 0;
    sp_room_pressed = 0;
    memset(sp_room_cast, 0, sizeof(sp_room_cast));
    memset(sp_room_ways, 0, sizeof(sp_room_ways));
    memset(sp_room_sides, 0, sizeof(sp_room_sides));
    sp_room_side = 1;                           /* bank[0] shows */
    memset(&sp_room_mouse, 0, sizeof(sp_room_mouse));
    sp_room_mouse.x = 160;
    sp_room_mouse.y = 128;
    sp_l2_mode_set(SP_L2_MODE_320, 0);
    ZXN_NEXTREGA(REG_LAYER_2_RAM_BANK, sp_room.bank[0]);
    sp_l2_320_scroll_set(0, 0);
    sp_l2_320_clip_set(0, 319, 0, 255);
    sp_spr_hide_all(0, 0);
    SP_ROOM_MAP(sp_room.work);
    /* Nowhere to walk yet. This also gives the zxnDMA a block that has ended,
     * which the waits in sp_room_paint and sp_room_cover need. */
    *SP_PTR(SP_ROOM_WALK_ALL) = 0;
    sp_dma_copy(SP_PTR(SP_ROOM_WALK_ALL), SP_PTR(SP_ROOM_WALK_ALL + 1), SP_ROOM_MAP_BYTES - 1);
    SP_ROOM_BACK_;
    z80_set_int_state(ints);
}
