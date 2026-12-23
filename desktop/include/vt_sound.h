/* The desktop build's <vt_sound.h>: Stefan Bylund's C API for the Vortex
 * Tracker II player (https://github.com/stefanbylund/vt_sound), on the C
 * player in desktop/vt_sound.c.
 */
#ifndef _VT_SOUND_H
#define _VT_SOUND_H

#include <stdbool.h>
#include <stdint.h>

uint8_t *vt_get_setup(void);            /* does not reach the player: see vt_sound.c */
void vt_init(const void *module_address);
void vt_play(void);                     /* one frame of the tune, to the selected AY */
void vt_play_isr(void);
void vt_set_play_isr_enabled(bool enabled);
void vt_mute(void);
uint16_t *vt_get_cur_pos(void);         /* nor does this */

#endif
