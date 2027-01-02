/* What must be in main memory: the interrupt, and the way into the bank. */
#include "iso.h"
#include "iso_pages.h"
#include "mem/mem.h"

sp_iso_mover_t iso_movers[ISO_MOVERS];

void *iso_bank_start(void);
void *iso_bank_frame(void);

void iso_interrupt(void)
{
    sp_clock_frame();
    sp_iso_show();
}

void iso_start(void)
{
    sp_far16(iso_bank_start, ISO_BANK * 2);
}

void iso_frame(void)
{
    sp_far16(iso_bank_frame, ISO_BANK * 2);
}
