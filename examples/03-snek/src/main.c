/* Snek: main memory runs the frame loop and calls the game bank. */
#include <stdint.h>

#include "mem/mem.h"
#include "irq/irq.h"
#include "game/game.h"

int main(void)
{
    for (;;) {
        sp_far16(snek_new, SP_BANK16(GAME_BANK));
        while (sp_far16(snek_step, SP_BANK16(GAME_BANK)) == 0)
            sp_frame_wait(1);
        sp_far16(snek_over, SP_BANK16(GAME_BANK));
    }
}
