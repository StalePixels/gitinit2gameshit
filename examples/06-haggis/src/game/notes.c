/* The notes that come out of the pipes. They only look nice: no rule reads them. */
#include "tracker/tracker.h"
#include "../iso/iso.h"
#include "../shared.h"
#include "game.h"

#define BEAT    30                  /* ticks of the tune: a quarter note in music/pipes.spm */
#define LIFE    28                  /* passes */

static struct {
    int16_t x, y;
    uint8_t z, age;                 /* age 0: it is not there */
} notes[NOTES];
static uint16_t beat;               /* the tick of the next one */
static uint8_t count;

void notes_start(void)
{
    uint8_t n;

    for (n = 0; n != NOTES; ++n) {
        notes[n].age = 0;
        hide(NOTE + n);
    }
}

static void leaves(int16_t x, int16_t y, uint8_t z)
{
    uint8_t n;

    for (n = 0; n != NOTES; ++n)
        if (!notes[n].age) {
            notes[n].x = x;
            notes[n].y = y;
            notes[n].z = z;
            notes[n].age = 1;
            iso_movers[NOTE + n].palette = SET_NOTE + count % 3;
            return;
        }
}

/* Every third note is over the head of a haggis that likes the tune. */
static void next_note(void)
{
    haggis_t *h = haggis;
    uint8_t n;

    if (++count % 3 == 0)
        for (n = GLEN_HAGGIS_COUNT; n; --n, ++h)
            if (h->mode == FOLLOWS) {
                leaves(h->x, h->y, 16);
                return;
            }
    leaves(piper_x, piper_y, 30);
}

void notes_pass(void)
{
    static const int8_t sway[16] = { 0, 24, 45, 59, 64, 59, 45, 24, 0, -24, -45, -59, -64, -59, -45, -24 };
    uint16_t now;
    uint8_t n;
    int8_t side;

    for (n = 0; n != NOTES; ++n) {
        if (!notes[n].age)
            continue;
        if (++notes[n].age == LIFE) {
            notes[n].age = 0;
            hide(NOTE + n);
            continue;
        }
        side = sway[(notes[n].age + (n << 2)) & 15];       /* more x and less y: straight across */
        show(NOTE + n, notes[n].x + side, notes[n].y - side, notes[n].z + notes[n].age + (notes[n].age >> 2),
             PIC_NOTE + n);
    }
    do                                  /* the interrupt can change it between its two bytes */
        now = sp_trk_ticks;
    while (now != sp_trk_ticks);
    if ((uint16_t)(now - beat) < 0x8000) {      /* it is not before the beat. Both wrap at 65536 */
        while ((uint16_t)(now - beat) < 0x8000)
            beat += BEAT;
        if (pipes)
            next_note();
    }
}
