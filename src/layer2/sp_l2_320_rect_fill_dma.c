#define SP_L2_INTERNAL
#include <stdint.h>
#include <arch/zxn.h>
#include "layer2/layer2.h"
#include "dma/dma.h"

/* The zxnDMA fills one column of the rectangle per transfer: a 320x256
 * column is h bytes in a row in memory, and the zxnDMA has no step
 * between rows. A program is sent once: port A is the colour byte, fixed;
 * port B counts up from the low byte y; both memory, cycle length 2, no
 * prescaler; length h; continuous mode; stop at the end of the block.
 * Each column then sends only the high byte of its address, load and
 * enable. In continuous mode the DMA holds the CPU from the enable until
 * the column is filled. At the end the function reads the status byte
 * until the end of the block, as the dma folder does, before it puts the
 * mapping back. */

/* The DMA reads the colour from here. It must not be where Layer 2 is
   mapped (layer2.md, "Rules for the caller"). */
static uint8_t sp_l2_320_rfd_colour;

void sp_l2_320_rect_fill_dma(uint16_t x, uint8_t y, uint16_t w, uint8_t h, uint8_t colour)
{
    SP_L2_STATE;
    uint16_t col, end;
    uint8_t pg;

    end = x + w;                    /* exclusive */
    sp_l2_320_rfd_colour = colour;

    SP_L2_BEGIN(IL2C_ENABLE_LOWER_16K);
    IO_DMA = 0x83;                  /* disable DMA */
    IO_DMA = 0x7D;                  /* WR0: A to B, port A address and length follow */
    IO_DMA = (uint8_t)(uint16_t)&sp_l2_320_rfd_colour;
    IO_DMA = (uint8_t)((uint16_t)&sp_l2_320_rfd_colour >> 8);
    IO_DMA = h;                     /* length: h, 0 is 256 */
    IO_DMA = h ? 0 : 1;
    IO_DMA = 0x64;                  /* WR1: port A memory, fixed; timing follows */
    IO_DMA = 0x02;                  /* cycle length 2 */
    IO_DMA = 0x50;                  /* WR2: port B memory, counts up; timing follows */
    IO_DMA = 0x22;                  /* cycle length 2, prescaler follows */
    IO_DMA = 0x00;                  /* prescaler 0 */
    IO_DMA = 0x82;                  /* WR5: stop at end of block */
    IO_DMA = 0xA5;                  /* WR4: continuous, port B address low byte follows */
    IO_DMA = y;
    for (col = x; col != end; ++col) {
        pg = (uint8_t)(col >> 5);
        SP_L2_PAGE(pg);
        IO_DMA = 0xA9;              /* WR4: continuous, port B address high byte follows */
        IO_DMA = (uint8_t)((uint16_t)SP_L2_PTR(pg, (uint16_t)((uint8_t)col & 31) << 8) >> 8);
        IO_DMA = 0xCF;              /* load */
        IO_DMA = 0x87;              /* enable: the DMA fills the column */
    }
    /* Wait for the end of the block: status bit 5 is 0 once it is reached. */
    do {
        IO_DMA = SP_DMA_READ_STATUS;
    } while (IO_DMA & SP_DMA_STATUS_NOT_END);
    SP_L2_END();
}
