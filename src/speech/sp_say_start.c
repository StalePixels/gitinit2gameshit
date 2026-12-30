#include <string.h>
#include "speech/speech.h"
#include "speech/sp_say_tables.h"

/* The name of a sound in brackets, without them: its number, or NO_SOUND. */
static uint8_t sound_named(const char *name, uint8_t n)
{
    const uint8_t *p = sp_say_names;
    uint8_t k;

    if (n == 1 && (uint8_t)((name[0] | 32) - 'a') < 26)
        return sp_say_letters[(uint8_t)((name[0] | 32) - 'a')];
    while (*p) {
        for (k = 0; k != n && *p == (uint8_t)(name[k] | 32); ++k)
            ++p;
        if (k == n && *p & 128)
            return *p & 127;
        while (!(*p & 128))
            ++p;
        ++p;
    }
    return NO_SOUND;
}

/* The sound at text, of n letters. Sets how many letters it has, and its last one, which
 * says whether the pitch is up. */
static uint8_t symbol_length;
static char symbol_last;

static uint8_t sound_at(const char *text, uint8_t n)
{
    uint8_t k;

    symbol_length = 1;
    symbol_last = *text;
    if (*text != '(')
        return sound_named(text, 1);
    for (k = 1; k != n; ++k)
        if (text[k] == ')') {
            symbol_length = k + 1;
            symbol_last = text[k - 1];
            return sound_named(text + 1, k - 1);
        }
    return NO_SOUND;
}

/* The steps of a pause, or 0. */
static uint8_t pause_at(char c)
{
    switch (c) {
    case '\'': return PAUSE_SHORT;
    case ' ': return PAUSE_SPACE;
    case ',': return PAUSE_COMMA;
    case '.': return PAUSE_STOP;
    }
    return 0;
}

uint8_t sp_say_start(const char *text, uint8_t n) __z88dk_callee
{
    sp_say_segment_t *s = sp_say_segment;
    const uint8_t *from, *follow;
    uint8_t left_out = 0, sound, length, up, k, count, after;

    sp_say_segments = 0;
    sp_say_now = 0;
    sp_say_total = 0;
    while (n) {
        k = pause_at(*text);
        if (k) {
            if (sp_say_segments == SP_SAY_SEGMENTS)
                return SP_SAY_CUT;
            /* the mouth stays as it was, with no voice */
            if (sp_say_segments) {
                memcpy(s, s - 1, sizeof *s);
                if (s->level[0] == NASAL_HUM && s->voice)
                    s->level[0] = NASAL_F1;
            } else {
                memset(s, 0, sizeof *s);
                s->level[0] = 38;           /* 450, 1400 and 2500 Hz */
                s->level[1] = 117;
                s->level[2] = 208;
            }
            memset(s->level + 3, 0, 7);     /* the strengths, the voice, the breath and the noise */
            s->steps = k;
            s->reach = 22;
            s->up = 0;
            sp_say_total += k;
            ++s;
            ++sp_say_segments;
            ++text;
            --n;
            continue;
        }
        sound = sound_at(text, n);
        length = symbol_length;
        up = symbol_last >= 'A' && symbol_last <= 'Z';
        text += length;
        n -= length;
        if (sound == NO_SOUND) {
            left_out += length;
            if (left_out == SP_SAY_CUT)
                --left_out;
            continue;
        }
        from = sp_say_segments_of + (uint16_t)sp_say_first[sound] * SEGMENT;
        count = sp_say_first[sound + 1] - sp_say_first[sound];
        follow = 0;
        if (n && (sound == SOUND_K || sound == SOUND_G || sound == SOUND_H)) {
            after = sound_at(text, n);
            if (after != NO_SOUND)
                follow = sp_say_follow + (sound == SOUND_K ? FOLLOW_K : sound == SOUND_G ? FOLLOW_G : FOLLOW_H)
                    + (uint16_t)after * (uint8_t)(count * 6);
        }
        for (; count; --count) {
            if (sp_say_segments == SP_SAY_SEGMENTS)
                return SP_SAY_CUT;
            memcpy(s, from, SEGMENT);
            from += SEGMENT;
            if (follow) {
                memcpy(s->level, follow, 6);
                follow += 6;
            }
            s->up = up;
            sp_say_total += s->steps;
            ++s;
            ++sp_say_segments;
        }
    }
    return left_out;
}
