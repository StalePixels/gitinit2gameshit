// Play video in a NEX (vp_nex.h, docs/vidplayer.md "Play video in a NEX").
// Links in main memory. Every esxDOS call here runs with the caller's MMU1
// (the ROM); the play page is mapped at 0x2000 only between those calls.

#ifdef dotn
#error vp_nex.c is for a NEX; a dot command plays video with main.c
#endif

#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <arch/zxn.h>
#include <arch/zxn/esxdos.h>

#include "vp_nex.h"
#include "zxn/zxn.h"

__sfr __banked __at SP_IO_CTC_1 IO_CTC_1;
__sfr __banked __at SP_IO_CTC_2 IO_CTC_2;

struct vpi vp_nex_info;
uint32_t vp_nex_frames;
uint32_t vp_nex_left;

uint8_t vp_nex_world;          // the play page
static uint8_t audio;          // the sound buffer page
static uint8_t mmu1;           // the caller's MMU1

static struct esx_filemap filemap;
static struct esx_filemap_entry entry;
static struct esx_stat es;

static struct sd_filemap cur;
static struct sd_filemap *p;
static uint32_t sum, total;
static uint16_t n;
static uint8_t i, old6, r;

#define WORLD_IN()   ZXN_NEXTREGA(REG_MMU1, vp_nex_world)
#define WORLD_OUT()  ZXN_NEXTREGA(REG_MMU1, mmu1)

// sectors as card address units: blocks, or bytes on a byte-addressed card

static uint32_t units(uint32_t s)
{
   if (_esx_stream_card_flags & 0x02) return s;
   return s * 512UL;
}

static void page_fill(uint8_t page, uint8_t v)
{
   ZXN_NEXTREGA(REG_MMU6, page);
   memset((void *)0xc000, v, 8192);
}

// a Layer 2 palette (NextReg 0x43 value ctrl) as the fixed palette: entry n is colour n

static void palette_fixed(uint8_t ctrl)
{
   ZXN_NEXTREGA(REG_PALETTE_CONTROL, ctrl);
   ZXN_NEXTREG(REG_PALETTE_INDEX, 0);

   i = 0;
   do
   {
      ZXN_NEXTREGA(REG_PALETTE_VALUE_8, i);
   }
   while (++i);
}

uint8_t vp_nex_init(const struct vp_nex_pages *pages)
{
   if (pages->layer2 & 0x11) return VP_NEX_BAD_LAYER2;

   vp_nex_world = pages->world;
   audio = pages->audio;
   mmu1 = ZXN_READ_REG(REG_MMU1);

   ZXN_NEXTREG(REG_TURBO_MODE, __RTM_28MHZ);

   IO_CTC_1 = 0x03;            // reset
   IO_CTC_1 = 0x03;
   IO_CTC_2 = 0x03;
   IO_CTC_2 = 0x03;

   IO_DMA = D_DISABLE_DMA;
   IO_DMA = 0xc3;              // reset

   // the player's information block, from the first player page

   old6 = ZXN_READ_REG(REG_MMU6);

   ZXN_NEXTREGA(REG_MMU6, pages->player);
   memcpy(&vp_nex_info, (void *)(0xc000 + 0x1300), sizeof(vp_nex_info));

   // both Layer 2 buffers black, the sound buffer silent

   for (i = 0; i != 10; ++i)
   {
      page_fill(pages->layer2 + i, 0);
      page_fill(pages->layer2 + 16 + i, 0);
   }

   page_fill(audio, 0x80);

   ZXN_NEXTREGA(REG_MMU6, old6);

   // Layer 2 palettes 0 and 1: the fixed palette

   palette_fixed(RPC_SELECT_LAYER_2_PALETTE_0);
   palette_fixed(RPC_SELECT_LAYER_2_PALETTE_1);

   // display: as PLAYVID's state.c sets it for playback

   ZXN_NEXTREGA(REG_PERIPHERAL_2, ZXN_READ_REG(REG_PERIPHERAL_2) & 0x47);   // hotkeys off
   ZXN_NEXTREG(REG_SPRITE_LAYER_SYSTEM, 0x02);                              // sprites off, S L U
   ZXN_NEXTREG(REG_GLOBAL_TRANSPARENCY_COLOR, 0x00);                        // global transparent colour
   ZXN_NEXTREG(REG_FALLBACK_COLOR, 0x00);                                   // fallback colour
   ZXN_NEXTREG(REG_PALETTE_CONTROL, RPC_SELECT_LAYER_2_PALETTE_1);          // show L2 palette 0, write L2 palette 1
   ZXN_NEXTREG(REG_PALETTE_INDEX, 0x00);                                    // palette index: the players never set it
   ZXN_NEXTREGA(REG_LAYER_2_RAM_BANK, pages->layer2 >> 1);                  // shown Layer 2 bank
   ZXN_NEXTREGA(REG_LAYER_2_CONTROL, vp_nex_info.mode);
   ZXN_NEXTREGA(REG_LAYER_2_OFFSET_Y, vp_nex_info.scroll_y);
   ZXN_NEXTREGA(REG_LAYER_2_OFFSET_X, vp_nex_info.scroll_x_lsb);
   ZXN_NEXTREGA(REG_LAYER_2_OFFSET_X_MSB, vp_nex_info.scroll_x_msb & 0x01);
   ZXN_NEXTREGA(REG_ULA_CONTROL, ZXN_READ_REG(REG_ULA_CONTROL) | RUC_DISABLE_ULA_OUTPUT);
   ZXN_NEXTREGA(REG_DISPLAY_CONTROL, ZXN_READ_REG(REG_DISPLAY_CONTROL) | RDC_ENABLE_LAYER_2);
   ZXN_NEXTREG(REG_CLIP_WINDOW_CONTROL, RCWC_RESET_LAYER_2_CLIP_INDEX);
   ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, vp_nex_info.clip_x1);
   ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, vp_nex_info.clip_x2);
   ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, vp_nex_info.clip_y1);
   ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, vp_nex_info.clip_y2);

   // the play page: pages, player variables, player entry

   WORLD_IN();

   vp_nex_page_audio = audio;
   vp_nex_page_player = pages->player;

   video_player_vars.w_layer2_page = pages->layer2 + 16;   // the buffer not shown
   video_player_vars.w_layer2_palette = RPC_SELECT_LAYER_2_PALETTE_1;

   // entry: +6 HDMI, +3 60 Hz, +2 stereo (sound on)

   i = 2;
   if ((ZXN_READ_REG(REG_VIDEO_TIMING) & 0x07) == 0x07) i += 6;
   if (ZXN_READ_REG(REG_PERIPHERAL_1) & RP1_RATE_60) i += 3;
   vp_nex_entry = i;

   WORLD_OUT();

   return 0;
}

// The jump table has three entries for each display: silent, mono, stereo.
// The entry vp_nex_init chose is the display's stereo entry.

void vp_nex_sound(uint8_t on)
{
   WORLD_IN();
   vp_nex_entry = (vp_nex_entry / 3) * 3 + (on ? 2 : 0);
   WORLD_OUT();
}

static uint8_t fm_put(void)
{
   if (n == VP_NEX_FRAGMENTS) return VP_NEX_FRAGMENTED;

   WORLD_IN();
   vp_fm[n] = cur;
   WORLD_OUT();

   ++n;
   return 0;
}

uint8_t vp_nex_open(const char *name)
{
   static uint8_t fd;

   vp_nex_frames = 0;

   if ((fd = esx_f_open(name, ESX_MODE_OPEN_EXIST | ESX_MODE_R)) == 0xff) return errno;

   // the card fragments, contiguous ones joined

   filemap.mapsz = 1;
   filemap.map = &entry;

   n = 0;
   total = 0;
   cur.length = 0;
   r = 0;

   while (1)
   {
      entry.sectors = 0;
      esx_disk_filemap(fd, &filemap);

      if (entry.sectors == 0) break;

      total += entry.sectors;

      if (cur.length && (sum == entry.address))
      {
         cur.length += entry.sectors;
         sum += units(entry.sectors);
         continue;
      }

      if (cur.length && (r = fm_put())) goto close;

      cur.length = entry.sectors;
      cur.address = entry.address;
      sum = entry.address + units(entry.sectors);
   }

   if (cur.length == 0)
   {
      r = VP_NEX_EMPTY;
      goto close;
   }

   if (r = fm_put()) goto close;

   // the file size: whole sectors and whole frames

   if (esx_f_fstat(fd, &es))
   {
      r = errno;
      goto close;
   }

   if (es.size % 512UL)
   {
      r = VP_NEX_BAD_FORMAT;
      goto close;
   }

   es.size /= 512UL;

   if ((es.size == 0) || (es.size % (uint32_t)vp_nex_info.frame_size))
   {
      r = (es.size == 0) ? VP_NEX_EMPTY : VP_NEX_BAD_FORMAT;
      goto close;
   }

   // FAT allocates whole clusters: cut the fragments back to the file size

   total -= es.size;

   WORLD_IN();

   p = &vp_fm[n - 1];
   while (total >= p->length)
   {
      total -= p->length;
      --p;
   }
   p->length -= total;

   // the entry after the last is zero: the player reads it after the last sector

   memset(p + 1, 0, sizeof(*p));

   vp_card_flags = _esx_stream_card_flags;

   WORLD_OUT();

   vp_nex_frames = es.size / (uint32_t)vp_nex_info.frame_size;

close:

   esx_f_close(fd);
   return r;
}

uint8_t vp_nex_play(uint32_t first, uint32_t count, uint8_t keys)
{
   static uint32_t start;

   if ((first >= vp_nex_frames) || (count == 0) || (count > vp_nex_frames - first)) return VP_NEX_STREAM;

   start = first * (uint32_t)vp_nex_info.frame_size;

   // the fragment that holds the first sector

   WORLD_IN();

   v_sector_start = start;

   p = vp_fm - 1;
   sum = 0;
   do
   {
      sum += (++p)->length;
   }
   while (sum <= start);

   v_file_fragment = p + 1;
   v_fragment_remaining = sum - start;
   entry.address = p->address + units(p->length - v_fragment_remaining);

   v_frame_count = -count;     // the player counts up to 0
   vp_nex_keys = keys;

   WORLD_OUT();

   // silent sound buffer

   old6 = ZXN_READ_REG(REG_MMU6);
   page_fill(audio, 0x80);
   ZXN_NEXTREGA(REG_MMU6, old6);

   if (esx_disk_stream_start(&entry) == 0) return VP_NEX_STREAM;

   WORLD_IN();
   r = vp_nex_run();
   vp_nex_left = -v_frame_count;
   WORLD_OUT();

   esx_disk_stream_end();

   return r;
}
