#ifndef SP_INPUT_H
#define SP_INPUT_H

#include <stdint.h>

/*
 * Kempston mouse, joysticks and keyboard.
 *
 * The mouse is read straight from its ports (0xFBDF X, 0xFFDF Y, 0xFADF
 * buttons). Each port gives a free-running 8-bit count, so the movement
 * since the last read is the 8-bit difference; no driver state, no
 * re-centring, and the caller owns all state in a sp_mouse_t.
 * The keyboard goes through z88dk's in_inkey.
 */

/* Button bits in sp_mouse_t held, pressed and released, 1 = down. Port
 * 0xFADF gives the same bits active low (0 = down); sp_mouse_buttons_update
 * inverts them. NextReg 0x0A bit 3 swaps left and right. */
#define SP_MOUSE_RIGHT  0x01
#define SP_MOUSE_LEFT   0x02
#define SP_MOUSE_MIDDLE 0x04

/* The movement per read, in port counts, that sp_mouse_read accepts on each
 * axis. A movement outside the range is taken as a bad read, and that axis
 * does not move. Y is in port counts, which go up when the mouse moves up. */
#define SP_MOUSE_DX_MIN  (-78)
#define SP_MOUSE_DX_MAX  79
#define SP_MOUSE_DY_MIN  (-79)
#define SP_MOUSE_DY_MAX  79

typedef struct {
    int16_t x;        /* position, 0 to width-1 */
    int16_t y;        /* position, 0 to height-1, 0 at the top */
    uint8_t raw_x;    /* last port values; set by the first read */
    uint8_t raw_y;
    uint8_t primed;   /* 0 until the first read */
    uint8_t held;     /* buttons down now */
    uint8_t pressed;  /* buttons that went down at the last update */
    uint8_t released; /* buttons that went up at the last update */
} sp_mouse_t;

/*
 * sp_mouse_read - move m->x, m->y by the mouse movement since the last read.
 *   m:      caller state. Zero it and set x, y to the start position before
 *           the first call; the first call only records the ports.
 *   width:  1 to 32767; x is clamped to 0..width-1.
 *   height: 1 to 32767; y is clamped to 0..height-1.
 *   width and height are not checked: with 0 or less the position is
 *   width-1 or height-1, which is negative. The first call does not clamp
 *   the start position.
 *   Moving the mouse up decreases y. Each axis is checked on its own: a
 *   movement outside SP_MOUSE_DX_MIN..SP_MOUSE_DX_MAX (X) or
 *   SP_MOUSE_DY_MIN..SP_MOUSE_DY_MAX (Y) is dropped for that axis only.
 *   Returns 1 if x or y changed, else 0.
 *   MMU: none. Calls: none.
 */
uint8_t sp_mouse_read(sp_mouse_t *m, int16_t width, int16_t height) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_mouse_buttons_update - read the buttons into m->held and set
 * m->pressed and m->released to the buttons that changed since the last
 * update (SP_MOUSE_* bits).
 *   Returns m->held.
 *   MMU: none. Calls: none.
 */
uint8_t sp_mouse_buttons_update(sp_mouse_t *m) __preserves_regs(d,e,iyl,iyh) __z88dk_fastcall;

/*
 * sp_mouse_update - sp_mouse_read and then sp_mouse_buttons_update, in one
 * call: move m->x, m->y and update m->held, m->pressed and m->released.
 *   m, width, height: as for sp_mouse_read.
 *   Returns 1 if x or y changed, else 0. The buttons are in m->held.
 *   The first call records the ports and updates the buttons.
 *   sp_mouse_256_update, sp_mouse_320_update and sp_mouse_640_update do the
 *   same for one screen size, with the size built in, and are faster.
 *   MMU: none. Calls: none.
 */
uint8_t sp_mouse_update(sp_mouse_t *m, int16_t width, int16_t height) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_mouse_256_update, sp_mouse_320_update, sp_mouse_640_update -
 * sp_mouse_update for the Layer 2 screen sizes 256x192, 320x256 and
 * 640x256: x is clamped to 0..255, 0..319 or 0..639, and y to 0..191,
 * 0..255 or 0..255.
 *   Returns 1 if x or y changed, else 0. The buttons are in m->held.
 *   MMU: none. Calls: none.
 */
uint8_t sp_mouse_256_update(sp_mouse_t *m) __preserves_regs(iyl,iyh) __z88dk_fastcall;
uint8_t sp_mouse_320_update(sp_mouse_t *m) __preserves_regs(iyl,iyh) __z88dk_fastcall;
uint8_t sp_mouse_640_update(sp_mouse_t *m) __preserves_regs(iyl,iyh) __z88dk_fastcall;

/*
 * Joysticks and pads on the Next's two joystick ports. NextReg 0x05 sets
 * the mode of each; in Kempston and MD modes a port reads the bits below,
 * 1 = down. A port that no joystick is set to is not a joystick port:
 * read NextReg 0x05 first (SP_JOY_MODE_*).
 */
#define SP_JOY_RIGHT    0x01
#define SP_JOY_LEFT     0x02
#define SP_JOY_DOWN     0x04
#define SP_JOY_UP       0x08
#define SP_JOY_FIRE1    0x10  /* MD pad B, Master System pad button 1 */
#define SP_JOY_FIRE2    0x20  /* MD pad C, Master System pad button 2 */
#define SP_JOY_MD_A     0x40  /* MD modes only; 0 in Kempston modes */
#define SP_JOY_MD_START 0x80  /* MD modes only; 0 in Kempston modes */
#define SP_JOY_DIRS     0x0F

/* NextReg 0x05 gives each joystick a 3-bit mode: SP_JOY_MODE_1 and SP_JOY_MODE_2
 * take them from the register's value. The modes in which a joystick reads a port: */
#define SP_JOY_MODE_1(nr05)  ((uint8_t)((((nr05) >> 6) & 3) | (((nr05) >> 1) & 4)))
#define SP_JOY_MODE_2(nr05)  ((uint8_t)((((nr05) >> 4) & 3) | (((nr05) << 1) & 4)))
#define SP_JOY_KEMPSTON1 1   /* port 0x1F */
#define SP_JOY_KEMPSTON2 4   /* port 0x37 */
#define SP_JOY_MD1       5   /* port 0x1F */
#define SP_JOY_MD2       6   /* port 0x37 */

/*
 * sp_joy1_read - read pad 1, port 0x1F (Kempston 1 / MD 1 modes).
 * sp_joy2_read - read pad 2, port 0x37 (Kempston 2 / MD 2 modes).
 *   Returns the port's byte, a mix of the SP_JOY_* bits, 1 = down.
 *   MMU: none. Calls: none.
 */
uint8_t sp_joy1_read(void) __preserves_regs(d,e,iyl,iyh);
uint8_t sp_joy2_read(void) __preserves_regs(d,e,iyl,iyh);

/*
 * sp_key_edge - report a key once, when it goes down.
 *   last: caller state, 0 at the start.
 *   Returns the key code (in_inkey) when it differs from the last call's
 *   key and is not 0; else 0. A held key is reported once.
 *   MMU: none. Calls: none (z88dk in_inkey).
 */
uint8_t sp_key_edge(uint8_t *last);

/*
 * sp_key_wait_one_of - wait until no key is down, then until a key in
 * `keys` is pressed.
 *   keys: zero-terminated list of key codes as in_inkey returns them;
 *         case matters. Not checked: an empty list never returns.
 *   Returns the key pressed. Other keys are ignored.
 *   MMU: none. Calls: none (z88dk in_wait_nokey, in_inkey).
 */
uint8_t sp_key_wait_one_of(const char *keys);

#endif
