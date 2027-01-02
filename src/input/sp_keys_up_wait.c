#include <z80.h>
#include "input/input.h"
#include "zxn/zxn.h"

/* A high byte of 0 in the port address reads all the half rows at once: a bit
 * is 0 when a key of any half row is down. */
void sp_keys_up_wait(void)
{
    while ((z80_inp(__IO_FE) & 0x1F) != 0x1F)
        ;
}
