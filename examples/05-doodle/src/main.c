/* .DOODLE: draw on Layer 2 with the Kempston mouse.
 *
 * Left button: lines from the last point. Right button: an ellipse.
 * P: rotate the palette. C: clear. SPACE: put everything back and exit.
 */
#include <stdint.h>
#include <arch/zxn.h>
#include <z80.h>

#include "layer2/layer2.h"
#include "input/input.h"
#include "irq/irq.h"
#include "mem/mem.h"
#include "palette/palette.h"
#include "sprite/sprite.h"
#include "art/art.h"

#define W 256
#define H 192
#define FIRST 1            /* palette entries FIRST..FIRST+COLOURS-1 are the rainbow */
#define COLOURS 60
#define ROTATE_STEP 5     /* entries a press of P moves the palette */
#define SPRITE_OFFSET 32   /* screen origin in sprite coordinates */

#define NR_SPRITE_LAYERS 0x15
#define NR_SPRITE_TRANSPARENCY 0x4B
#define NR_L2_CONTROL 0x70
#define NR_DISPLAY_CONTROL_1 0x69

art_cmd_t art_cmd;

static uint16_t rainbow[COLOURS + 1];
static uint8_t saved_pal[512];

/* 16x16 arrow, one byte per pixel. 0xE3 is the default transparent colour. */
static uint8_t arrow[256];

static void make_arrow(void)
{
    uint8_t r, c;
    for (r = 0; r < 16; ++r)
        for (c = 0; c < 16; ++c) {
            uint8_t v = 0xE3;
            if (c <= r && c < 11 && r < 14) v = (c == 0 || c == r || r == 13) ? 0x00 : 0xFF;
            arrow[r * 16 + c] = v;
        }
}

/* Entry 0 is black. The others walk round the colour wheel. */
static void make_rainbow(void)
{
    uint8_t i, seg, k, r, g, b;
    rainbow[0] = sp_rgb333_to_9bit(0, 0, 0);
    for (i = 0; i < COLOURS; ++i) {
        seg = i / 10;
        k = (uint8_t)((i % 10) * 7 / 9);   /* 0..7 */
        switch (seg) {
        case 0:  r = 7;     g = k;     b = 0;     break;
        case 1:  r = 7 - k; g = 7;     b = 0;     break;
        case 2:  r = 0;     g = 7;     b = k;     break;
        case 3:  r = 0;     g = 7 - k; b = 7;     break;
        case 4:  r = k;     g = 0;     b = 7;     break;
        default: r = 7;     g = 0;     b = 7 - k; break;
        }
        /* Red 7, green 0 and blue 6 or 7 give the first byte 0xE3, the
         * global transparent colour, which Layer 2 does not show. */
        if (r == 7 && g == 0 && b >= 6) g = 1;
        rainbow[FIRST + i] = sp_rgb333_to_9bit(r, g, b);
    }
}

/* Moves every rainbow entry ROTATE_STEP places along, and loads the palette. */
static void palette_rotate(void)
{
    uint16_t tmp[ROTATE_STEP];
    uint8_t i;
    for (i = 0; i < ROTATE_STEP; ++i)
        tmp[i] = rainbow[FIRST + i];
    for (i = 0; i < COLOURS - ROTATE_STEP; ++i)
        rainbow[FIRST + i] = rainbow[FIRST + i + ROTATE_STEP];
    for (i = 0; i < ROTATE_STEP; ++i)
        rainbow[FIRST + COLOURS - ROTATE_STEP + i] = tmp[i];
    sp_pal_9bit_load(RPC_SELECT_LAYER_2_PALETTE_0, 0, (const uint8_t *)rainbow, COLOURS + 1);
}

int main(void)
{
    sp_mouse_t mouse;
    uint8_t last_key = 0, key, colour = FIRST, tick = 0, drawing = 0;
    int16_t lx = 0, ly = 0;
    uint8_t old_layers, old_transp, old_l2ctl, l2_was_on;

    old_layers = ZXN_READ_REG(NR_SPRITE_LAYERS);
    old_transp = ZXN_READ_REG(NR_SPRITE_TRANSPARENCY);
    old_l2ctl = ZXN_READ_REG(NR_L2_CONTROL);
    l2_was_on = ZXN_READ_REG(NR_DISPLAY_CONTROL_1) & 0x80;
    sp_pal_9bit_save(RPC_SELECT_LAYER_2_PALETTE_0, 0, saved_pal, 0);

    make_arrow();
    make_rainbow();
    sp_l2_mode_set(SP_L2_MODE_256, 0);
    sp_pal_9bit_load(RPC_SELECT_LAYER_2_PALETTE_0, 0, (const uint8_t *)rainbow, COLOURS + 1);
    sp_far16(art_clear, SP_BANK16(ART_BANK));
    sp_l2_show();

    sp_spr_transparency_set(0xE3);
    sp_spr_8bpp_pattern_upload(0, 1, arrow);
    sp_spr_layers_set(old_layers | RSLS_SPRITES_VISIBLE);

    mouse.x = W / 2;
    mouse.y = H / 2;
    mouse.raw_x = mouse.raw_y = mouse.primed = 0;
    mouse.held = mouse.pressed = mouse.released = 0;

    for (;;) {
        sp_frame_wait(1);
        sp_mouse_read(&mouse, W, H);
        sp_mouse_buttons_update(&mouse);
        sp_spr_attr4_set(0, mouse.x + SPRITE_OFFSET, mouse.y + SPRITE_OFFSET, 0, SP_SPR_VISIBLE);

        if (mouse.pressed & SP_MOUSE_LEFT) {
            lx = mouse.x; ly = mouse.y; drawing = 1;
        }
        if ((mouse.held & SP_MOUSE_LEFT) && drawing) {
            if (mouse.x != lx || mouse.y != ly) {
                art_cmd.x0 = lx; art_cmd.y0 = ly;
                art_cmd.x1 = mouse.x; art_cmd.y1 = mouse.y;
                art_cmd.colour = colour;
                sp_far16(art_line, SP_BANK16(ART_BANK));
                lx = mouse.x; ly = mouse.y;
                if (++tick >= 3) {
                    tick = 0;
                    if (++colour >= FIRST + COLOURS) colour = FIRST;
                }
            }
        } else {
            drawing = 0;
        }
        if (mouse.pressed & SP_MOUSE_RIGHT) {
            art_cmd.x0 = mouse.x; art_cmd.y0 = mouse.y;
            art_cmd.rx = 24; art_cmd.ry = 14;
            art_cmd.colour = colour;
            sp_far16(art_ellipse, SP_BANK16(ART_BANK));
            if (++colour >= FIRST + COLOURS) colour = FIRST;
        }

        key = sp_key_edge(&last_key);
        if (key == ' ') break;
        if (key == 'c' || key == 'C') sp_far16(art_clear, SP_BANK16(ART_BANK));
        if (key == 'p' || key == 'P') palette_rotate();
    }

    sp_spr_hide_all(0, 0);
    sp_spr_layers_set(old_layers);
    sp_spr_transparency_set(old_transp);
    sp_pal_9bit_load(RPC_SELECT_LAYER_2_PALETTE_0, 0, saved_pal, 0);
    sp_l2_mode_set(old_l2ctl & 0x30, old_l2ctl & 0x0F);
    if (!l2_was_on) sp_l2_hide();
    return 0;
}
