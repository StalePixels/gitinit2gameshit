/* What must be in main memory: the movers, and the way into the bank. */
#include "iso.h"
#include "iso_pages.h"
#include "mem/mem.h"

#if GLEN_HAGGIS_COUNT < 2 || GLEN_HAGGIS_COUNT > 8
#error "art/map/glen.tmx needs 2 to 8 objects called haggis"
#endif

sp_iso_mover_t iso_movers[ISO_MOVERS];

void *iso_bank_start(void);
void *iso_bank_frame(void);

void iso_start(void)
{
    sp_far16(iso_bank_start, SP_BANK16(ISO_BANK));
}

void iso_frame(void)
{
    sp_far16(iso_bank_frame, SP_BANK16(ISO_BANK));
}
