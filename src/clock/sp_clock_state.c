#include <stdint.h>
#include "clock/clock.h"

/* What the interrupt and the program share. It is in its own file so that it
 * links in main memory whichever bank uses it. */
volatile uint8_t sp_clock_frames;
volatile uint8_t sp_clock_ticks;
uint8_t sp_clock_units;
uint8_t sp_clock_part;
uint8_t sp_clock_seen;
uint8_t sp_clock_table[63];
