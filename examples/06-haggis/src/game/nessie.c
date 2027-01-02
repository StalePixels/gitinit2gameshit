/* Nessie. She likes haggis and hats. She does not like the pipes. */
#include "../iso/iso.h"
#include "../shared.h"
#include "game.h"

#define SHORE   AT(12)              /* she keeps this far from the land */
#define LEFT    (AT(GLEN_LOCH_X) + SHORE)
#define RIGHT   (AT(GLEN_LOCH_X + GLEN_LOCH_XSIZE) - SHORE)
#define TOP     (AT(GLEN_LOCH_Y) + SHORE)
#define BOTTOM  (AT(GLEN_LOCH_Y + GLEN_LOCH_YSIZE) - SHORE)
#define SWIM    20

enum { UNDER, BUBBLES, UP, EATS };
static uint8_t mode, wait, hat, passes;
static int16_t x, y;
static int16_t to_x, to_y;          /* the place in the loch that is next to her dinner */

static void dive(void)
{
    mode = UNDER;
    wait = GLEN_NESSIE_WAIT * ISO_SECOND + (chance() & 31);
}

void nessie_start(void)
{
    x = AT(GLEN_NESSIE_X);
    y = AT(GLEN_NESSIE_Y);
    hat = 0;
    dive();
    iso_movers[NESSIE].palette = SET_NESSIE;
}

static int16_t inside(int16_t at, int16_t low, int16_t high)
{
    return at < low ? low : at > high ? high : at;
}

static int16_t nearest;             /* from the water to the dinner that is the nearest so far */

static void dinner(int16_t at_x, int16_t at_y)
{
    int16_t lx = inside(at_x, LEFT, RIGHT), ly = inside(at_y, TOP, BOTTOM);
    int16_t gap = (at_x > lx ? at_x - lx : lx - at_x) + (at_y > ly ? at_y - ly : ly - at_y);

    if (gap < nearest) {
        nearest = gap;
        to_x = lx;
        to_y = ly;
    }
}

/* Finds who is nearest to the water: a haggis, or a piper with a hat. */
static void hungry(void)
{
    uint8_t n;
    haggis_t *h = haggis;

    nearest = 0x7FFF;
    for (n = GLEN_HAGGIS_COUNT; n; --n, ++h)
        if (h->mode == WILD || h->mode == FOLLOWS)
            dinner(h->x, h->y);
    if (tammy)
        dinner(piper_x, piper_y);
}

static void swim(void)
{
    int8_t across = 0;

    hungry();
    if (x < to_x - SWIM)
        x += SWIM, ++across;
    else if (x > to_x + SWIM)
        x -= SWIM, --across;
    if (y < to_y - SWIM)
        y += SWIM, --across;
    else if (y > to_y + SWIM)
        y -= SWIM, ++across;
    look(NESSIE, across);
}

/* She turns to what is at this place, and has it. */
static void eats(int16_t at_x, int16_t at_y, const char *text, uint8_t what)
{
    look(NESSIE, at_x - at_y > x - y ? 1 : -1);
    mode = EATS;
    wait = ISO_SECOND;
    sound = what;
    panel_say(text);
}

static void bites(void)
{
    uint8_t n;
    haggis_t *h = haggis;

    if (tammy && is_near(x, y, piper_x, piper_y, GLEN_NESSIE_REACH)) {
        tammy = 0;
        hat = 1;
        eats(piper_x, piper_y, "NESSIE HAS YOUR TAMMY!", SOUND_TAMMY);
        panel_numbers();
        return;
    }
    for (n = GLEN_HAGGIS_COUNT; n; --n, ++h)
        if ((h->mode == WILD || h->mode == FOLLOWS) && is_near(x, y, h->x, h->y, GLEN_NESSIE_REACH)) {
            haggis_eaten(h);
            ++eaten;
            eats(h->x, h->y, "NESSIE HAD A HAGGIS!", SOUND_GULP);
            return;
        }
}

void nessie_pass(void)
{
    uint8_t pic = SP_ISO_NONE;

    ++passes;
    if (wait)
        --wait;
    switch (mode) {
    case UNDER:
        swim();
        if (!wait && state == PLAY) {
            mode = BUBBLES;
            wait = ISO_SECOND;
        }
        break;
    case BUBBLES:
        pic = PIC_BUBBLES;
        swim();
        if (!wait) {
            mode = UP;
            wait = GLEN_NESSIE_STAY * ISO_SECOND;
            sound = SOUND_SPLASH;
        }
        break;
    case UP:
        pic = hat ? PIC_NESSIE_TAMMY : PIC_NESSIE;
        swim();
        if (pipes && is_near(x, y, piper_x, piper_y, GLEN_NESSIE_FEAR)) {
            sound = SOUND_SPLASH;
            panel_say("NESSIE HATES THE PIPES!");
            dive();
        } else if (!wait)
            dive();
        else if (state == PLAY)
            bites();
        break;
    default:
        pic = passes & 4 && !hat ? PIC_NESSIE : hat ? PIC_NESSIE_TAMMY : PIC_NESSIE_EATS;
        if (!wait)
            dive();
    }
    show(NESSIE, x, y, passes >> 3 & 1, pic);
}
