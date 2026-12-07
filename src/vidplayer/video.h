#ifndef _VIDEO_H
#define _VIDEO_H

#include <stdint.h>
#include "sd.h"

#define VIDEO_PLAYER_CODE_SIZE (0x10000 - 0x9300)

// video player information - valid after player is loaded

struct vpi
{
   unsigned char *description;    // text description of player
   unsigned char frame_size;      // size of each video frame in sectors
   unsigned char mode;            // nextreg 0x70 l2 mode for playback
   unsigned char scroll_y;        // y scroll setting for playback
   unsigned char scroll_x_lsb;    // x scroll lsb setting for playback
   unsigned char scroll_x_msb;    // x scroll msb setting for playback
   unsigned char clip_x1;         // clip rectangle for playback
   unsigned char clip_x2;
   unsigned char clip_y1;
   unsigned char clip_y2;
   unsigned char *key_stop;       // the key check's ret nz (VP_KEYS_STOP / VP_KEYS_IGNORE)
};

// Key control: each player checks the keyboard (port 0xFE, all rows) at the
// start of every frame, and returns the key bits when a key is down. Write
// VP_KEYS_IGNORE to *video_player_info.key_stop and keys no longer stop the
// player; VP_KEYS_STOP puts the check back. The byte stays as written while
// the player stays loaded.

#define VP_KEYS_STOP    0xc0      // ret nz
#define VP_KEYS_IGNORE  0x00      // nop

extern struct vpi video_player_info;
extern void *video_player_jump_table[];  // video player playback functions

// video playback miscellaneous

extern unsigned char _esx_stream_card_flags;
extern unsigned char vbi_counter; // time passage in 50 / 60 Hz frames

// per-frame hook: each player calls it once a frame, when the frame is read
// and before the player waits for the frame's display time. It must keep BC,
// DE, HL, IX, IY and the alternate registers (the sound interrupt owns the
// alternates); AF can change. It may map MMU3, which the player maps again
// before it writes Layer 2, and must not change MMU2 (the sound buffer) or
// write NextReg 0x40, 0x41, 0x43 or 0x44: each frame's palette writes start
// at the palette index where the last frame's stopped. It ends the play
// after the current frame by writing 0xFFFFFFFF to v_frame_count.
// In a dot command, main.c has the default, which does nothing; a program
// that adds work to each frame links its own v_frame_hook in place of
// main.c's. In a NEX, the program links v_frame_hook in its play page
// (vp_nex.inc).

extern void v_frame_hook(void);

// video player controls

extern uint32_t v_sector_start;   // sector number within video file to start playing from
extern uint32_t v_frame_count;    // number of video frames to play

extern struct sd_filemap *v_file_fragment;   // file fragment following current one
extern uint32_t v_fragment_remaining;        // sectors remaining in current file fragment

// video player variables

struct vpv
{
   unsigned char  w_layer2_page_count;   // number of pages in L2 screen (player managed)
   unsigned char  w_layer2_page;         // destination L2 page
   unsigned char  w_layer2_palette;      // destination palette
   unsigned char *w_audio_buffer;        // destination audio buffer (player managed)
};

extern struct vpv video_player_vars;

#endif
