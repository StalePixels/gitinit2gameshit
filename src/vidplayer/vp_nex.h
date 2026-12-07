#ifndef _VP_NEX_H
#define _VP_NEX_H

// Play video in a NEX (docs/vidplayer.md, "Play video in a NEX").
//
// The NEX links one player into four consecutive 8K pages and keeps a play
// page (vp_nex.inc and its per-frame hook) that is mapped at 0x2000 while a
// video plays. vp_nex.c runs in main memory and maps the play page at 0x2000
// (MMU1) only for the time it reads or writes the play page.

#include <stdint.h>
#include <arch/zxn/esxdos.h>

#include "sd.h"
#include "video.h"

// File fragments a video file can have; _vp_fm (vp_nex.inc) has one more,
// zeroed. A project can set its own with -DVP_NEX_FRAGMENTS=n, given to the
// compiler and to the assembler (docs/vidplayer.md, "The fragment table").

#ifndef VP_NEX_FRAGMENTS
#define VP_NEX_FRAGMENTS  128
#endif

// Results of vp_nex_init and vp_nex_open, besides an esxDOS error code.

#define VP_NEX_BAD_LAYER2   0xf0   // vp_nex_init: layer2 page not even, or bit 4 set
#define VP_NEX_FRAGMENTED   0xf1   // vp_nex_open: more than VP_NEX_FRAGMENTS fragments
#define VP_NEX_BAD_FORMAT   0xf2   // vp_nex_open: size not a whole number of the player's frames
#define VP_NEX_EMPTY        0xf3   // vp_nex_open: no frames

// Result of vp_nex_play besides the player's own: the stream did not start.

#define VP_NEX_STREAM       0xff

// The NEX's page plan for play. All are physical 8K pages, outside every
// 16K bank the NEX loads other than the play page's and the player's own.

struct vp_nex_pages
{
   uint8_t world;     // the play page, linked at 0x2000
   uint8_t audio;     // the sound buffer
   uint8_t player;    // first of the four pages that hold 0x8000 to 0xFFFF: the player at 0x9300
   uint8_t layer2;    // first Layer 2 page: even, bit 4 clear; uses layer2 to +9 and +16 to +25
};

extern struct vpi vp_nex_info;    // the player's information block, copied by vp_nex_init
extern uint8_t vp_nex_world;      // the play page, set by vp_nex_init
extern uint32_t vp_nex_frames;    // frames in the file that vp_nex_open opened
extern uint32_t vp_nex_left;      // frames not played when a key stopped the last vp_nex_play

// play page (vp_nex.inc)

extern unsigned char vp_nex_page_audio;
extern unsigned char vp_nex_page_player;
extern unsigned char vp_nex_entry;
extern unsigned char vp_nex_keys;
extern unsigned char vp_card_flags;
extern struct sd_filemap vp_fm[VP_NEX_FRAGMENTS + 1];

extern uint8_t vp_nex_run(void) __preserves_regs(iyl,iyh);

// main memory (vp_nex.c)

extern uint8_t vp_nex_init(const struct vp_nex_pages *pages);
extern uint8_t vp_nex_open(const char *name);
extern uint8_t vp_nex_play(uint32_t first, uint32_t count, uint8_t keys);
extern void vp_nex_sound(uint8_t on);

// main memory (vp_nex_map.c): a video inside the NEX's own file, from the
// file map that sp_nex_map_load (file/file.h) loaded

extern uint8_t vp_nex_open_map(uint32_t first, uint32_t sectors);

#endif
