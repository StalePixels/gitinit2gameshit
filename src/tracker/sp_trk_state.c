#include <stdint.h>
#include "tracker/tracker.h"

/* What the program, the interrupt and the music bank share. It is in its own
 * file so that it links in main memory whichever bank uses it. */
volatile uint8_t sp_trk_tune;
volatile uint8_t sp_trk_hold;
volatile uint8_t sp_trk_playing;
volatile uint8_t sp_trk_chips;
volatile uint16_t sp_trk_ticks;
sp_trk_fx_t sp_trk_fx;
uint8_t sp_trk_page;
uint8_t sp_trk_60hz;
