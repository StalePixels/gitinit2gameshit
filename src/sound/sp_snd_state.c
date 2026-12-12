#include <stdint.h>
#include "sound/sound.h"

/* The state of the sample player. It is in its own file so that the
 * program can link it in main memory and the functions in a bank. */
uint16_t sp_snd_port;
uint8_t sp_snd_prescaler;
uint8_t sp_snd_state;
uint32_t sp_snd_addr;
uint16_t sp_snd_left;
