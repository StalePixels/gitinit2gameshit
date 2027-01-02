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
 * sp_keys_* read the keyboard's half rows from port 0xFE, and give every key
 * that is down. sp_key_* go through z88dk's in_inkey, and give the ASCII
 * code of one key.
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
 * Keys by their place on the keyboard. A key is its half row (0 to 7, as port
 * 0xFEFE, 0xFDFE ... 0x7FFE) * 8 + its bit in that port (0 to 4).
 * SP_KEY_CAPS is CAPS SHIFT and SP_KEY_SYM is SYMBOL SHIFT.
 */
#define SP_KEY(row, bit)  ((uint8_t)((row) * 8 + (bit)))
#define SP_KEY_NONE       0xFF

/* Half row 0, port 0xFEFE */
#define SP_KEY_CAPS    SP_KEY(0, 0)
#define SP_KEY_Z       SP_KEY(0, 1)
#define SP_KEY_X       SP_KEY(0, 2)
#define SP_KEY_C       SP_KEY(0, 3)
#define SP_KEY_V       SP_KEY(0, 4)
/* Half row 1, port 0xFDFE */
#define SP_KEY_A       SP_KEY(1, 0)
#define SP_KEY_S       SP_KEY(1, 1)
#define SP_KEY_D       SP_KEY(1, 2)
#define SP_KEY_F       SP_KEY(1, 3)
#define SP_KEY_G       SP_KEY(1, 4)
/* Half row 2, port 0xFBFE */
#define SP_KEY_Q       SP_KEY(2, 0)
#define SP_KEY_W       SP_KEY(2, 1)
#define SP_KEY_E       SP_KEY(2, 2)
#define SP_KEY_R       SP_KEY(2, 3)
#define SP_KEY_T       SP_KEY(2, 4)
/* Half row 3, port 0xF7FE */
#define SP_KEY_1       SP_KEY(3, 0)
#define SP_KEY_2       SP_KEY(3, 1)
#define SP_KEY_3       SP_KEY(3, 2)
#define SP_KEY_4       SP_KEY(3, 3)
#define SP_KEY_5       SP_KEY(3, 4)
/* Half row 4, port 0xEFFE */
#define SP_KEY_0       SP_KEY(4, 0)
#define SP_KEY_9       SP_KEY(4, 1)
#define SP_KEY_8       SP_KEY(4, 2)
#define SP_KEY_7       SP_KEY(4, 3)
#define SP_KEY_6       SP_KEY(4, 4)
/* Half row 5, port 0xDFFE */
#define SP_KEY_P       SP_KEY(5, 0)
#define SP_KEY_O       SP_KEY(5, 1)
#define SP_KEY_I       SP_KEY(5, 2)
#define SP_KEY_U       SP_KEY(5, 3)
#define SP_KEY_Y       SP_KEY(5, 4)
/* Half row 6, port 0xBFFE */
#define SP_KEY_ENTER   SP_KEY(6, 0)
#define SP_KEY_L       SP_KEY(6, 1)
#define SP_KEY_K       SP_KEY(6, 2)
#define SP_KEY_J       SP_KEY(6, 3)
#define SP_KEY_H       SP_KEY(6, 4)
/* Half row 7, port 0x7FFE */
#define SP_KEY_SPACE   SP_KEY(7, 0)
#define SP_KEY_SYM     SP_KEY(7, 1)
#define SP_KEY_M       SP_KEY(7, 2)
#define SP_KEY_N       SP_KEY(7, 3)
#define SP_KEY_B       SP_KEY(7, 4)

/*
 * sp_keys_scan - read the whole keyboard.
 *   rows: 8 bytes, one for each half row in the order of SP_KEY. Bits 4:0
 *         are its keys, 1 = down; bits 7:5 are 0. Any number of keys can be
 *         down.
 *   MMU: none. Calls: none.
 */
void sp_keys_scan(uint8_t *rows) __preserves_regs(d,e,iyl,iyh) __z88dk_fastcall;

/*
 * sp_keys_map - turn 8 keys into the 8 bits of a byte.
 *   rows: from sp_keys_scan.
 *   keys: 8 SP_KEY_* values, for bits 0 to 7 of the result. SP_KEY_NONE for
 *         a bit that has no key. In the order of SP_JOY_* the result can be
 *         ORed with sp_joy1_read().
 *   Returns the bits of the keys that are down.
 *   MMU: none. Calls: none.
 */
uint8_t sp_keys_map(const uint8_t *rows, const uint8_t *keys) __preserves_regs(iyl,iyh) __z88dk_callee;

/* Keys for sp_keys_map in the order of SP_JOY_*: right, left, down, up and
 * fire 1. The other three are SP_KEY_NONE. */
extern const uint8_t sp_keys_cursor[8];     /* 8 5 6 7, fire 0 */
extern const uint8_t sp_keys_sinclair1[8];  /* 7 6 8 9, fire 0 */
extern const uint8_t sp_keys_sinclair2[8];  /* 2 1 3 4, fire 5 */

/*
 * sp_keys_first - the first key that is down, for a "choose your keys" menu.
 *   rows: from sp_keys_scan.
 *   Returns the lowest SP_KEY_* that is down, or SP_KEY_NONE.
 *   MMU: none. Calls: none.
 */
uint8_t sp_keys_first(const uint8_t *rows) __z88dk_fastcall;

/*
 * sp_keys_up_wait - wait until no key is down.
 *   MMU: none. Calls: none.
 */
void sp_keys_up_wait(void);

/* Controls: bits that are down now, and bits that changed at the last
 * update. Zero it before the first update. */
typedef struct {
    uint8_t held;     /* down now */
    uint8_t pressed;  /* went down at the last update */
    uint8_t released; /* went up at the last update */
} sp_controls_t;

/*
 * sp_controls_update - put `now` in c->held, and set c->pressed and
 * c->released to the bits that changed since the last update.
 *   now: bits with 1 = down, from sp_keys_map, sp_joy1_read or both.
 *   MMU: none. Calls: none.
 */
void sp_controls_update(sp_controls_t *c, uint8_t now) __preserves_regs(d,e,iyl,iyh) __z88dk_callee;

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
