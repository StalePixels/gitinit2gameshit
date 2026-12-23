/* Draws one frame from the registers and memory as they are at line 192:
 * ULA screen and border, tilemap, Layer 2 and sprites, in the order that
 * NextReg 0x15 gives. A change in the middle of a frame is not seen.
 *
 * The picture is 640x256: one row for each display line, and two columns for
 * each pixel of the 320-wide modes. The 256x192 screens start at (64, 32).
 */
#include <string.h>

#include "machine.h"

#define W      SP_HOST_WIDTH
#define H      SP_HOST_HEIGHT
#define CLEAR  0xFFFF           /* no pixel here */

typedef uint16_t layer_t[H][W];

static layer_t ula, tiles, layer2, sprites;
static uint8_t tile_under[H][W];    /* 1: this tilemap pixel is under the ULA */

static bool see_through(uint16_t colour)    /* the global transparent colour */
{
    return ((colour >> 1) & 0xFF) == sp_host_nr[0x14];
}

static void draw_ula(void)
{
    const uint8_t *screen = sp_host_ram + 10 * 8192;
    const uint16_t *pal = sp_host_palette[(sp_host_nr[0x43] & 2) ? 4 : 0];
    const uint8_t *clip = sp_host_clip[2];
    bool next = sp_host_nr[0x43] & 1;
    uint8_t mask = sp_host_nr[0x42];
    uint16_t border = pal[next ? 128 + sp_host_border : 16 + sp_host_border];
    int x, y, sx, sy, index;
    uint8_t attr, on, ink, paper;
    uint16_t colour;

    for (y = 0; y < H; ++y)
        for (x = 0; x < W; ++x)
            ula[y][x] = see_through(border) ? CLEAR : border;
    for (y = 0; y < 192; ++y) {
        sy = (y + sp_host_nr[0x27]) % 192;
        for (x = 0; x < 256; ++x) {
            ula[32 + y][64 + x * 2] = ula[32 + y][65 + x * 2] = CLEAR;
            if (x < clip[0] || x > clip[1] || y < clip[2] || y > clip[3])
                continue;
            sx = (x + sp_host_nr[0x26]) & 255;
            attr = screen[6144 + (sy >> 3) * 32 + (sx >> 3)];
            on = (screen[((sy & 0xC0) << 5) | ((sy & 7) << 8) | ((sy & 0x38) << 2) | (sx >> 3)] >> (7 - (sx & 7))) & 1;
            if (next) {
                ink = attr & mask;
                for (paper = attr, index = mask; index; index >>= 1)
                    paper >>= 1;
                colour = pal[on ? ink : 128 + paper];
            } else {
                if ((attr & 0x80) && (sp_host_frame & 16))
                    on ^= 1;
                ink = (attr & 7) | ((attr & 0x40) >> 3);
                paper = 16 + (((attr >> 3) & 7) | ((attr & 0x40) >> 3));
                colour = pal[on ? ink : paper];
            }
            if (!see_through(colour))
                ula[32 + y][64 + x * 2] = ula[32 + y][65 + x * 2] = colour;
        }
    }
}

/* A tilemap or tile definition address: 16K bank 5, or the 8K of bank 7. */
static uint8_t tile_ram(uint8_t base, unsigned offset)
{
    offset += (base & 0x3Fu) << 8;
    return (base & 0x80) ? sp_host_ram[14 * 8192 + (offset & 0x1FFF)]
                         : sp_host_ram[10 * 8192 + (offset & 0x3FFF)];
}

static void draw_tiles(void)
{
    uint8_t control = sp_host_nr[0x6B];
    int columns = (control & 0x40) ? 80 : 40;
    int wide = (control & 0x40) ? 1 : 2;
    int cell = (control & 0x20) ? 1 : 2;
    bool text = control & 0x08;
    const uint16_t *pal = sp_host_palette[(control & 0x10) ? 7 : 3];
    const uint8_t *clip = sp_host_clip[3];
    int scroll_x = ((sp_host_nr[0x2F] & 3) << 8) | sp_host_nr[0x30];
    int x, y, sx, sy, px, py, t, i;
    unsigned at, code;
    uint8_t attr, index;

    for (y = clip[2]; y <= clip[3]; ++y) {
        sy = (y + sp_host_nr[0x31]) & 255;
        for (x = 0; x < columns * 8; ++x) {
            if (x * wide < clip[0] * 4 || x * wide > clip[1] * 4 + 3)
                continue;
            sx = (x + scroll_x) % (columns * 8);
            at = (unsigned)((sy >> 3) * columns + (sx >> 3)) * cell;
            code = tile_ram(sp_host_nr[0x6E], at);
            attr = cell == 2 ? tile_ram(sp_host_nr[0x6E], at + 1) : sp_host_nr[0x6C];
            if (control & 0x02)
                code |= (attr & 1u) << 8;
            px = sx & 7;
            py = sy & 7;
            if (text) {
                index = (uint8_t)((attr & 0xFE) | ((tile_ram(sp_host_nr[0x6F], code * 8 + py) >> (7 - px)) & 1));
                if (see_through(pal[index]))
                    continue;
            } else {
                if (attr & 0x08) px = 7 - px;       /* the mirrors turn the rotated tile over */
                if (attr & 0x04) py = 7 - py;
                if (attr & 0x02) {
                    t = px;
                    px = py;
                    py = 7 - t;
                }
                index = tile_ram(sp_host_nr[0x6F], code * 32 + py * 4 + (px >> 1));
                index = (px & 1) ? index & 15 : index >> 4;
                if (index == (sp_host_nr[0x4C] & 15))
                    continue;
                index |= attr & 0xF0;
            }
            for (i = 0; i < wide; ++i) {
                tiles[y][x * wide + i] = pal[index] & 0x1FF;
                tile_under[y][x * wide + i] = (attr & 1) && !(control & 0x03);
            }
        }
    }
}

static void draw_layer2(void)
{
    uint8_t mode = (sp_host_nr[0x70] >> 4) & 3;
    uint8_t shift = (uint8_t)(sp_host_nr[0x70] << 4);
    const uint8_t *ram = sp_host_ram + (sp_host_nr[0x12] & 0x7F) * 16384;
    const uint8_t *end = sp_host_ram + sizeof sp_host_ram;
    const uint16_t *pal = sp_host_palette[(sp_host_nr[0x43] & 4) ? 5 : 1];
    const uint8_t *clip = sp_host_clip[0];
    int width = mode ? 320 : 256, height = mode ? 256 : 192;
    int left = mode ? 0 : 64, top = mode ? 0 : 32;
    int scroll_x = sp_host_nr[0x16] | ((mode && (sp_host_nr[0x71] & 1)) ? 256 : 0);
    int x, y, sx, sy, half;
    const uint8_t *p;
    uint8_t index;

    for (y = clip[2]; y <= clip[3] && y < height; ++y) {
        sy = (y + sp_host_nr[0x17]) % height;
        for (x = 0; x < width; ++x) {
            if ((mode ? x >> 1 : x) < clip[0] || (mode ? x >> 1 : x) > clip[1])
                continue;
            sx = (x + scroll_x) % width;
            p = ram + (mode ? (sx << 8) | sy : (sy << 8) | sx);
            if (p >= end)
                continue;
            for (half = 0; half < 2; ++half) {
                index = mode < 2 ? *p : half ? *p & 15 : *p >> 4;
                index = (uint8_t)(index + shift);
                if (!see_through(pal[index]))
                    layer2[top + y][left + x * 2 + half] = pal[index];
            }
        }
    }
}

typedef struct {
    int x, y;
    uint8_t shift, mirror_x, mirror_y, rotate, scale_x, scale_y;
    uint8_t pattern;            /* in halves of 256 bytes */
    bool four, unified, visible;
} sprite_t;

static void draw_sprite(const sprite_t *s, const uint16_t *pal, const int *window)
{
    int width = 16 << s->scale_x, height = 16 << s->scale_y;
    int u, v, x, y, px, py, t;
    uint8_t index;
    const uint8_t *data = sp_host_patterns + (s->four ? s->pattern : s->pattern & 0x7E) * 128;

    for (v = 0; v < height; ++v) {
        y = (s->y + v) & 511;
        if (y < window[2] || y > window[3])
            continue;
        for (u = 0; u < width; ++u) {
            x = (s->x + u) & 511;
            if (x < window[0] || x > window[1])
                continue;
            px = u >> s->scale_x;
            py = v >> s->scale_y;
            if (s->mirror_x) px = 15 - px;      /* the mirrors turn the rotated pattern over */
            if (s->mirror_y) py = 15 - py;
            if (s->rotate) {
                t = px;
                px = py;
                py = 15 - t;
            }
            if (s->four) {
                index = data[py * 8 + (px >> 1)];
                index = (px & 1) ? index & 15 : index >> 4;
                if (index == (sp_host_nr[0x4B] & 15))
                    continue;
            } else {
                index = data[py * 16 + px];
                if (index == sp_host_nr[0x4B])
                    continue;
            }
            index = (uint8_t)(index + (s->shift << 4));
            sprites[y][x * 2] = sprites[y][x * 2 + 1] = pal[index] & 0x1FF;
        }
    }
}

static int byte_sign(int v) { return (v & 0x80) ? (v & 0xFF) - 256 : v & 0xFF; }

static void draw_sprites(void)
{
    uint8_t system = sp_host_nr[0x15];
    const uint16_t *pal = sp_host_palette[(sp_host_nr[0x43] & 8) ? 6 : 2];
    const uint8_t *clip = sp_host_clip[1];
    int window[4] = { 0, 319, 0, 255 };
    sprite_t all[128], *s, anchor;
    const uint8_t *a;
    uint8_t ext, mirror_x, mirror_y;
    int i, dx, dy, t;

    if (!(system & 0x02)) {
        window[0] = clip[0] + 32;
        window[1] = clip[1] + 32;
        window[2] = clip[2] + 32;
        window[3] = clip[3] + 32;
    } else if (system & 0x20) {
        window[0] = clip[0] * 2;
        window[1] = clip[1] * 2 + 1;
        window[2] = clip[2];
        window[3] = clip[3];
    }
    if (window[1] > 319) window[1] = 319;
    if (window[3] > 255) window[3] = 255;

    memset(&anchor, 0, sizeof anchor);
    for (i = 0; i < 128; ++i) {
        a = sp_host_attr[i];
        s = &all[i];
        ext = (a[3] & 0x40) ? a[4] : 0;
        s->visible = a[3] >> 7;
        s->shift = a[2] >> 4;
        s->mirror_x = (a[2] >> 3) & 1;
        s->mirror_y = (a[2] >> 2) & 1;
        s->rotate = (a[2] >> 1) & 1;
        s->scale_x = (ext >> 3) & 3;
        s->scale_y = (ext >> 1) & 3;
        if ((ext & 0xC0) != 0x40) {
            s->x = a[0] | ((a[2] & 1) << 8);
            s->y = a[1] | ((ext & 1) << 8);
            s->four = ext >> 7;
            s->pattern = (uint8_t)(((a[3] & 0x3F) << 1) | ((ext >> 6) & 1));
            s->unified = (ext >> 5) & 1;
            anchor = *s;
            continue;
        }
        /* A relative sprite: its place, and for a unified anchor its shape, come from the anchor. */
        s->visible = s->visible && anchor.visible;
        s->four = anchor.four;
        s->pattern = (uint8_t)(((a[3] & 0x3F) << 1) | (anchor.four ? (ext >> 5) & 1 : 0));
        if (ext & 1)
            s->pattern = (s->pattern + anchor.pattern) & 0x7F;
        if (a[2] & 1)
            s->shift = (s->shift + anchor.shift) & 15;
        dx = byte_sign(a[0]);
        dy = byte_sign(a[1]);
        if (anchor.unified) {
            mirror_x = s->mirror_x;
            mirror_y = s->mirror_y;
            if (anchor.rotate) {
                t = dx;
                dx = dy;
                dy = t;
                mirror_x = s->mirror_y ^ s->rotate;
                mirror_y = s->mirror_x ^ s->rotate;
            }
            if (anchor.rotate ^ anchor.mirror_x) dx = byte_sign(-dx);
            if (anchor.mirror_y) dy = byte_sign(-dy);
            dx *= 1 << anchor.scale_x;
            dy *= 1 << anchor.scale_y;
            s->mirror_x = anchor.mirror_x ^ mirror_x;
            s->mirror_y = anchor.mirror_y ^ mirror_y;
            s->rotate ^= anchor.rotate;
            s->scale_x = anchor.scale_x;
            s->scale_y = anchor.scale_y;
        }
        s->x = (anchor.x + dx) & 511;
        s->y = (anchor.y + dy) & 511;
    }
    for (i = 0; i < 128; ++i) {         /* the last one drawn is on top */
        s = &all[(system & 0x40) ? 127 - i : i];
        if (s->visible)
            draw_sprite(s, pal, window);
    }
}

static uint16_t blend(uint16_t a, uint16_t b, int less)
{
    uint16_t out = 0;
    int shift, v;

    for (shift = 0; shift <= 6; shift += 3) {
        v = ((a >> shift) & 7) + ((b >> shift) & 7) - less;
        out |= (uint16_t)((v < 0 ? 0 : v > 7 ? 7 : v) << shift);
    }
    return out;
}

static uint32_t rgb(uint16_t c)
{
    return 0xFF000000u | (uint32_t)((c >> 6) & 7) * 255 / 7 << 16
           | (uint32_t)((c >> 3) & 7) * 255 / 7 << 8 | (uint32_t)(c & 7) * 255 / 7;
}

void sp_host_draw(uint32_t *pixels)
{
    /* The layers from the top for NextReg 0x15 bits 4:2: S sprites, L Layer 2, U ULA and tilemap. */
    static const char orders[6][4] = { "SLU", "LSU", "SUL", "LUS", "USL", "ULS" };
    uint8_t order = (sp_host_nr[0x15] >> 2) & 7;
    uint8_t mixing = (sp_host_nr[0x68] >> 5) & 3;
    uint16_t fallback = (uint16_t)((sp_host_nr[0x4A] << 1) | ((sp_host_nr[0x4A] & 3) ? 1 : 0));
    uint32_t colours[512];
    uint16_t u, t, l, s, both, mix, over, c;
    const char *o;
    int x, y;

    memset(ula, 0xFF, sizeof ula);
    memset(tiles, 0xFF, sizeof tiles);
    memset(layer2, 0xFF, sizeof layer2);
    memset(sprites, 0xFF, sizeof sprites);
    memset(tile_under, 0, sizeof tile_under);
    if (!(sp_host_nr[0x68] & 0x80)) draw_ula();
    if (sp_host_nr[0x6B] & 0x80) draw_tiles();
    if (sp_host_nr[0x69] & 0x80) draw_layer2();
    if (sp_host_nr[0x15] & 0x01) draw_sprites();
    for (x = 0; x < 512; ++x)
        colours[x] = rgb((uint16_t)x);

    for (y = 0; y < H; ++y)
        for (x = 0; x < W; ++x) {
            u = ula[y][x];
            t = tiles[y][x];
            l = layer2[y][x];
            s = sprites[y][x];
            both = t == CLEAR || (tile_under[y][x] && u != CLEAR) ? u : t;
            c = CLEAR;
            if (order < 6) {
                if (l != CLEAR && (l & SP_HOST_PRIORITY))
                    c = l;
                for (o = orders[order]; *o && c == CLEAR; ++o)
                    c = *o == 'S' ? s : *o == 'L' ? l : both;
            } else {
                /* Layer 2 is mixed with one layer; the other one, if any, is over the result. */
                mix = mixing == 0 ? u : mixing == 3 ? t : mixing == 2 ? both : CLEAR;
                over = mixing == 0 ? t : mixing == 3 ? u : mixing == 2 ? CLEAR : both;
                if (l != CLEAR && mix != CLEAR)
                    l = (l & SP_HOST_PRIORITY) | blend(l, mix, order == 7 ? 5 : 0);
                if (l != CLEAR && (l & SP_HOST_PRIORITY)) c = l;
                else if (s != CLEAR) c = s;
                else if (over != CLEAR) c = over;
                else c = l;
            }
            *pixels++ = colours[(c == CLEAR ? fallback : c) & 0x1FF];
        }
}
