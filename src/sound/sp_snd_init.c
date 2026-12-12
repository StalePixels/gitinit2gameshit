#include <stdint.h>
#include <arch/zxn.h>
#include "sound/sound.h"

/* Turns the DACs on, keeping the other bits of NextReg 0x08, and sets the
 * port and the prescaler that sp_snd_play sends to the zxnDMA. Bit 3 of
 * NextReg 0x08 turns on all four DACs; z88dk names it RP3_ENABLE_SPECDRUM. */
void sp_snd_init(uint16_t port, uint8_t prescaler)
{
    ZXN_NEXTREGA(REG_PERIPHERAL_3, ZXN_READ_REG(REG_PERIPHERAL_3) | RP3_ENABLE_SPECDRUM);
    sp_snd_port = port;
    sp_snd_prescaler = prescaler;
}
