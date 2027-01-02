/* The sounds of the game, on chip 0, and the pipes, which are silent while nobody plays them. */
#include "tracker/tracker.h"
#include "../shared.h"

typedef struct {
    uint8_t ticks;
    uint8_t volume;
    uint16_t period;                /* 109375 / the frequency */
    int8_t slide;                   /* added to the period in each tick */
    uint8_t noise;                  /* 0: a tone. 1 to 31: noise of this period */
    uint8_t leap;                   /* the tone is an octave higher in every second group of so many ticks. 0: never */
} sound_t;

static const sound_t sounds[] = {
    { 0, 0, 0, 0, 0, 0 },
    { 22, 12, 480, 24, 0, 0 },      /* the air goes out of the bag */
    { 24, 13, 160, -3, 0, 4 },      /* a haggis in the pen */
    { 18, 15, 200, 40, 0, 0 },      /* gulp */
    { 20, 13, 0, 0, 12, 0 },        /* splash */
    { 30, 13, 120, 6, 0, 3 },       /* the tammy */
    { 30, 11, 300, 3, 0, 2 },       /* midges */
    { 75, 13, 330, 6, 0, 0 },       /* a round lost */
    { 4, 12, 90, 0, 0, 0 },         /* the last seconds */
};

static uint8_t now, left;
static uint16_t period;

/* sp_trk_tick calls it in each tick, after the tune and before the chips. */
void effects(void)
{
    uint8_t *r = sp_trk_chip[0].reg;
    const sound_t *s;
    uint16_t p;
    uint8_t volume;

    if (!pipes) {                   /* the tune goes on, and nobody hears it */
        uint8_t *tune = sp_trk_chip[1].reg, *drones = sp_trk_chip[2].reg;

        tune[8] = tune[9] = tune[10] = 0;
        drones[8] = drones[9] = drones[10] = 0;
    }
    if (rain) {                     /* on channel C: soft noise */
        r[6] = 6;
        r[7] = (r[7] & 0xDF) | 0x04;
        r[10] = 7;
    }
    if (sound) {
        now = sound;
        sound = SOUND_NONE;
        left = sounds[now].ticks;
        period = sounds[now].period;
    }
    if (!left)
        return;
    s = sounds + now;
    --left;
    period += s->slide;
    p = period;
    if (s->leap && left / s->leap & 1)
        p >>= 1;
    volume = left < s->volume ? left : s->volume;       /* it fades in its last ticks */
    if (s->noise) {
        r[6] = s->noise;
        r[7] = (r[7] & 0xF7) | 0x01;
    } else {
        r[0] = (uint8_t)p;
        r[1] = (uint8_t)(p >> 8);
    }
    r[8] = volume;
}
