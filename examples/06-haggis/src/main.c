/* haggis: lead the wild haggis into the pen with your pipes, before it rains. */
#include <stdint.h>
#include <arch/zxn.h>

#include "iso/iso.h"
#include "mem/mem.h"
#include "tracker/tracker.h"
#include "game/game.h"
#include "shared.h"

volatile uint8_t pipes;
volatile uint8_t rain;
volatile uint8_t sound;
uint16_t late;

static uint8_t rain_x, rain_y;

static void interrupt(void)
{
    sp_clock_frame();
    sp_iso_show();
    sp_trk_frame();
    if (rain) {                         /* the whole ULA screen goes down and to the left */
        rain_x += 2;
        rain_y = rain_y < 6 ? rain_y + 186 : rain_y - 6;
        ZXN_NEXTREGA(REG_ULA_OFFSET_X, rain_x);
        ZXN_NEXTREGA(REG_ULA_OFFSET_Y, rain_y);
    }
}

int main(void)
{
    ZXN_NEXTREG(REG_TURBO_MODE, 3);     /* 28 MHz */
    sp_far16(game_start, SP_BANK16(GAME_BANK));
    sp_clock_start(interrupt);
    iso_start();
    for (;;)
        iso_frame();
}
