#define SP_L2_INTERNAL
#include <stdint.h>
#include "layer2/layer2.h"

void sp_l2_640_pixel_put_clip(int16_t x, int16_t y, uint8_t colour)
{
    SP_L2_STATE;
    uint8_t pg, col;
    volatile uint8_t *p;

    if ((uint16_t)x > 639 || (uint16_t)y > 255)
        return;

    /* Byte column x/2. The byte is read back, so reads are mapped too. */
    pg = (uint8_t)(x >> 6);
    col = (uint8_t)(x >> 1) & 31;   /* byte column inside the 8K page */
    SP_L2_BEGIN(SP_L2_PORT_READ_ENABLE | IL2C_ENABLE_LOWER_16K);
    SP_L2_PAGE(pg);
    p = SP_L2_VPTR(pg, ((uint16_t)col << 8) | (uint8_t)y);
    if ((uint8_t)x & 1)
        *p = (*p & 0xF0) | (colour & 0x0F);           /* odd x: bits 3:0 */
    else
        *p = (*p & 0x0F) | (uint8_t)(colour << 4);    /* even x: bits 7:4 */
    SP_L2_END();
}
