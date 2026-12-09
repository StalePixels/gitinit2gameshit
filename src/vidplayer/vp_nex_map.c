// Open a video that is part of the NEX's own file (vp_nex.h, docs/vidplayer.md
// "vp_nex_open_map"). Links in main memory: it maps the file map's pages at
// 0xC000 (MMU6) and the play page at 0x2000 (MMU1), and makes no esxDOS call.

#ifdef dotn
#error vp_nex_map.c is for a NEX
#endif

#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>
#include <arch/zxn/esxdos.h>

#include "file/file.h"
#include "vp_nex.h"

static struct sd_filemap cur;
static uint32_t start, end, last, lo, hi, addr, sum;
static uint16_t k, n;
static uint8_t mmu1, old6, r;

// sectors as card address units: blocks, or bytes on a byte-addressed card

static uint32_t units(uint32_t s)
{
   if (sp_nex_map_flags & 0x02) return s;
   return s * 512UL;
}

static uint8_t put(void)
{
   if (n == VP_NEX_FRAGMENTS) return VP_NEX_FRAGMENTED;
   vp_fm[n++] = cur;
   return 0;
}

uint8_t vp_nex_open_map(uint32_t first, uint32_t sectors)
{
   vp_nex_frames = 0;

   if (sectors == 0) return VP_NEX_EMPTY;
   if (sectors % (uint32_t)vp_nex_info.frame_size) return VP_NEX_BAD_FORMAT;

   last = first + sectors;
   if ((sp_nex_map_n == 0) || (last < first) || (last > (sp_nex_map_size >> 9))) return SP_NEX_MAP_END;

   mmu1 = ZXN_READ_REG(REG_MMU1);
   old6 = ZXN_READ_REG(REG_MMU6);
   ZXN_NEXTREGA(REG_MMU1, vp_nex_world);

   // the card pieces of file sectors first to last - 1, contiguous ones joined

   n = 0;
   r = 0;
   start = 0;
   cur.length = 0;

   for (k = 0; (k != sp_nex_map_n) && (start < last); ++k)
   {
      ZXN_NEXTREGA(REG_MMU6, sp_nex_map_pages[k >> 10]);
      addr = *(uint32_t *)(0xc000 + (k & 1023) * 8);
      end = *(uint32_t *)(0xc000 + (k & 1023) * 8 + 4);

      if (end > first)
      {
         lo = (start < first) ? first : start;
         hi = (end < last) ? end : last;
         addr += units(lo - start);

         if (cur.length && (sum == addr))
         {
            cur.length += hi - lo;
            sum += units(hi - lo);
         }
         else
         {
            if (cur.length && (r = put())) break;
            cur.length = hi - lo;
            cur.address = addr;
            sum = addr + units(hi - lo);
         }
      }

      start = end;
   }

   ZXN_NEXTREGA(REG_MMU6, old6);

   if ((r == 0) && ((r = put()) == 0))
   {
      // the entry after the last is zero: the player reads it after the last sector

      memset(&vp_fm[n], 0, sizeof(vp_fm[n]));

      _esx_stream_card_flags = sp_nex_map_flags;
      vp_card_flags = sp_nex_map_flags;

      vp_nex_frames = sectors / (uint32_t)vp_nex_info.frame_size;
   }

   ZXN_NEXTREGA(REG_MMU1, mmu1);

   return r;
}
