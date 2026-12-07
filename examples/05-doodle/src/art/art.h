/* The drawing code that lives in bank ART_BANK.
 * Main memory fills art_cmd, then calls one of these with sp_far16.
 */
#ifndef ART_H
#define ART_H

#include <stdint.h>

#define ART_BANK 40

typedef struct {
    int16_t x0, y0;   /* line start, or ellipse centre */
    int16_t x1, y1;   /* line end */
    uint16_t rx, ry;  /* ellipse radii */
    uint8_t colour;   /* palette index */
} art_cmd_t;

/* Defined in main.c, in main memory. */
extern art_cmd_t art_cmd;

/* Each takes no arguments and returns void *, as sp_far16 needs. */
void *art_line(void);
void *art_ellipse(void);
void *art_clear(void);

#endif
