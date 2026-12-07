/* bounce: balls bounce around a Layer 2 background. Keys O and P move the
 * paddle; every ball that hits it scores a point.
 */
#include <stdint.h>
#include <input.h>          /* z88dk: in_inkey */
#include <arch/zxn.h>       /* z88dk: RSLS_*, RPC_SELECT_* */

#include "layer2/layer2.h"
#include "draw/draw.h"
#include "sprite/sprite.h"
#include "palette/palette.h"
#include "irq/irq.h"
#include "mem/mem.h"

#include "game.h"
#include "fx/fx.h"

ball_t balls[NBALLS];
int16_t paddle_x = (SCREEN_W - PADDLE_W) / 2;
uint16_t score;

#define PAT8_BALL   0     /* 8-bit pattern number */
#define PAT8_PADDLE 1
#define PAT4_BALL   4     /* 4-bit pattern number: the first half of 256-byte pattern 2 */
#define PADDLE_SLOT NBALLS

/* Sprite patterns and the 4-bit palette, from art/ (see src/art.asm). */
extern const uint8_t pattern_ball8[256];
extern const uint8_t pattern_paddle8[256];
extern const uint8_t pattern_ball4[128];
extern const uint8_t palette_ball4[32];

/* Background band colours, RRRGGGBB. */
static const uint8_t bands[] = { 0x02, 0x06, 0x0A, 0x4A, 0x8A, 0xAA, 0xCA, 0xE6 };

/* Seven segment digits: bits a b c d e f g. */
static const uint8_t seg[10] = { 0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F };

#define fill sp_l2_320_rect_fill

static void draw_background(void)
{
    uint8_t i;

    for (i = 0; i < 8; ++i)
        fill(0, i * 32, SCREEN_W, 32, bands[i]);
    /* A cross of lines through the bands. */
    sp_draw_line(0, 24, 319, 255, 0xFF, sp_l2_320_pixel_put);
    sp_draw_line(319, 24, 0, 255, 0xFF, sp_l2_320_pixel_put);
}

static void draw_digit(int16_t x, uint8_t d)
{
    uint8_t m = seg[d];
    const uint8_t c = 0xFC;

    if (m & 0x01) fill(x + 2, 2, 8, 2, c);
    if (m & 0x02) fill(x + 10, 4, 2, 8, c);
    if (m & 0x04) fill(x + 10, 14, 2, 8, c);
    if (m & 0x08) fill(x + 2, 22, 8, 2, c);
    if (m & 0x10) fill(x, 14, 2, 8, c);
    if (m & 0x20) fill(x, 4, 2, 8, c);
    if (m & 0x40) fill(x + 2, 12, 8, 2, c);
}

static void draw_score(void)
{
    uint16_t v = score;
    int8_t i;

    fill(0, 0, SCREEN_W, 24, 0x00);
    for (i = 3; i >= 0; --i) {
        draw_digit(8 + i * 16, (uint8_t)(v % 10));
        v /= 10;
    }
}

static void show_sprites(void)
{
    uint8_t i;
    const ball_t *b;

    for (i = 0; i < NBALLS; ++i) {
        b = &balls[i];
        if (i & 1)
            sp_spr_attr5_set(i, b->x, b->y, PAT4_BALL,
                             SP_SPR_VISIBLE, SP_SPR_4BPP);
        else
            sp_spr_attr4_set(i, b->x, b->y, PAT8_BALL,
                             SP_SPR_VISIBLE);
    }
    sp_spr_attr5_set(PADDLE_SLOT, paddle_x, PADDLE_Y,
                     PAT8_PADDLE, SP_SPR_VISIBLE, SP_SPR_XSCALE_4X);
}

int main(void)
{
    uint8_t i, key;
    uint16_t shown = 0xFFFF;

    sp_l2_mode_set(SP_L2_MODE_320, 0);
    sp_l2_320_clip_set(0, 319, 0, 255);
    draw_background();
    sp_l2_show();

    sp_spr_8bpp_pattern_upload(PAT8_BALL, 1, pattern_ball8);
    sp_spr_8bpp_pattern_upload(PAT8_PADDLE, 1, pattern_paddle8);
    sp_spr_4bpp_pattern_upload(PAT4_BALL, 1, pattern_ball4);
    sp_pal_9bit_load(RPC_SELECT_SPRITES_PALETTE_0, 0, palette_ball4, 16);

    sp_spr_hide_all(0, 0);
    sp_spr_transparency_set(0xE3);
    sp_spr_layers_set(RSLS_SPRITES_VISIBLE | RSLS_SPRITES_OVER_BORDER | RSLS_LAYER_PRIORITY_SLU);

    for (i = 0; i < NBALLS; ++i) {
        balls[i].x = 20 + i * 45;
        balls[i].y = 40 + i * 20;
        balls[i].dx = (i & 1) ? -(1 + (i >> 1)) : (1 + (i >> 1));
        balls[i].dy = 1 + (i % 3);
    }

    for (;;) {
        key = in_inkey();
        if (key == 'o' && paddle_x > 0)
            paddle_x -= 4;
        else if (key == 'p' && paddle_x < SCREEN_W - PADDLE_W)
            paddle_x += 4;

        sp_far16(fx_step, SP_BANK16(FX_BANK));

        sp_frame_wait(1);
        show_sprites();
        if (score != shown) {
            draw_score();
            shown = score;
        }
    }
}
