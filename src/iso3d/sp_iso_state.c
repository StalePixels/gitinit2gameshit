#include <stdint.h>
#include "iso3d/sp_iso_inner.h"

/* What the program, the engine in its bank and the interrupt share. */
sp_iso_t sp_iso;

sp_iso_frame_t sp_iso_frames[SP_ISO_LISTS];
uint8_t sp_iso_in;
volatile uint8_t sp_iso_out;
volatile uint8_t sp_iso_ready;
volatile uint8_t sp_iso_missed;
volatile uint8_t sp_iso_shown;
uint8_t sp_iso_on;
uint8_t sp_iso_mode;
uint8_t sp_iso_due;
sp_iso_rect_t sp_iso_rects[SP_ISO_RECTS];
uint8_t sp_iso_rects_n;
