#ifndef SHARED_H
#define SHARED_H

#include <stdint.h>

/* What more than one bank uses. It is in main memory: main.c. */

extern volatile uint8_t pipes;      /* 1 while the pipes sound */
extern volatile uint8_t rain;       /* 1 while it rains */
extern volatile uint8_t sound;      /* a SOUND_ for the effects to start, which then make it 0 */

enum { SOUND_NONE, SOUND_SIGH, SOUND_PEN, SOUND_GULP, SOUND_SPLASH, SOUND_TAMMY, SOUND_MIDGES, SOUND_LOST, SOUND_TICK };

extern uint16_t late;               /* frames that had no new picture */

/* The program's own banks. The view's are in iso/iso_pages.h. */
#define GAME_BANK   22              /* 16K: the rules and the panel */
#define MUSIC_BANK  23              /* 16K: the player, the tune and the effects */
#define PANEL_PAGE  31              /* 8K: the tiles of the panel */

/* The effects function of the player, in the music bank. Only its address goes out of it. */
void effects(void);

#endif
