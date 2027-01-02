# input

Kempston mouse, joysticks and keyboard.

```c
#include "input/input.h"
```

Compile with `-I` pointing at this repo's `src/` folder.

Hardware: the Kempston mouse ports 0xFBDF (X), 0xFFDF (Y) and 0xFADF (buttons); the joystick ports 0x1F and 0x37; the keyboard port 0xFE. `sp_key_edge` and `sp_key_wait_one_of` go through z88dk's `in_inkey` and `in_wait_nokey`.

The mouse is read straight from its ports, not through z88dk's mouse driver. Each port gives an 8-bit count that wraps, so the movement since the last read is the signed 8-bit difference of two reads. This needs no driver state and no re-centring, and the caller owns all the state in a `sp_mouse_t`.

MMU slots: no function here changes an MMU slot.

## Checks and the caller

`sp_mouse_read` and the `sp_mouse_*_update` functions check the movement of each read against the `SP_MOUSE_*` limits and clamp the position to the area on every read after the first, so the caller can use `m->x` and `m->y` as screen positions without a check of its own. They do not check `width` and `height`, and they do not clamp the start position on the first call. No function checks its pointer.

Keyboard:

- To read keys that are held, for example the controls of a game, call `sp_keys_scan` once and give its result to `sp_keys_map`. They read every key that is down, so a direction and fire work together. [Controls from keys and a joystick](#controls-from-keys-and-a-joystick) is an example.
- `sp_key_edge` and `sp_key_wait_one_of` report a key when it goes down, as an ASCII code, for text and menus. Neither reports a key that stays down, and neither reports a key while another is down.
- `sp_keys_scan`, `sp_keys_map`, `sp_keys_first` and `sp_controls_update` do not check their pointers or the values in `keys`.
- z88dk's `<input.h>` and this library's `"input/input.h"` have the same file name. They do not clash while the library is included as `"input/input.h"` and the include path points at this repo's `src/` folder, not at `src/input/`.


Macros and types:

- `SP_MOUSE_RIGHT` (0x01), `SP_MOUSE_LEFT` (0x02), `SP_MOUSE_MIDDLE` (0x04): button bits, 1 = down. Port 0xFADF gives the same bits active low (0 = down), and `sp_mouse_buttons_update` inverts them. NextReg 0x0A bit 3 swaps left and right.
- `SP_MOUSE_DX_MIN` (-78), `SP_MOUSE_DX_MAX` (79), `SP_MOUSE_DY_MIN` (-79), `SP_MOUSE_DY_MAX` (79): the movement per read, in port counts, that `sp_mouse_read` accepts on each axis. Y is in port counts, which go up when the mouse moves up.
- `SP_JOY_RIGHT` (0x01), `SP_JOY_LEFT` (0x02), `SP_JOY_DOWN` (0x04), `SP_JOY_UP` (0x08), `SP_JOY_FIRE1` (0x10), `SP_JOY_FIRE2` (0x20), `SP_JOY_MD_A` (0x40), `SP_JOY_MD_START` (0x80): the bits of a joystick port, 1 = down. Fire 1 is B on an MD pad and button 1 on a Master System pad; fire 2 is C and button 2. A and Start read only in the MD modes. `SP_JOY_DIRS` (0x0F) is the four directions.
- `SP_JOY_MODE_1(nr05)`, `SP_JOY_MODE_2(nr05)`: the 3-bit mode of joystick 1 and joystick 2, from a value of NextReg 0x05. `SP_JOY_KEMPSTON1` (1) and `SP_JOY_MD1` (5) read port 0x1F; `SP_JOY_KEMPSTON2` (4) and `SP_JOY_MD2` (6) read port 0x37. The other modes (Sinclair, Cursor, user-defined keys) give key presses, not a port.
- `SP_KEY(row, bit)`: a key by its place. `row` is its half row, 0 to 7, as port 0xFEFE, 0xFDFE, 0xFBFE, 0xF7FE, 0xEFFE, 0xDFFE, 0xBFFE or 0x7FFE, and `bit` its bit in that port, 0 to 4. The value is `row * 8 + bit`.
- `SP_KEY_A` to `SP_KEY_Z`, `SP_KEY_0` to `SP_KEY_9`, `SP_KEY_ENTER`, `SP_KEY_SPACE`, `SP_KEY_CAPS` (CAPS SHIFT), `SP_KEY_SYM` (SYMBOL SHIFT): the keys as `SP_KEY` values. They are not ASCII codes.
- `SP_KEY_NONE` (0xFF): no key.
- `sp_controls_t`:

```c
typedef struct {
    uint8_t held;     /* down now */
    uint8_t pressed;  /* went down at the last update */
    uint8_t released; /* went up at the last update */
} sp_controls_t;
```

- `sp_mouse_t`:

```c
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
```

## Controls from keys and a joystick

`sp_keys_cursor` and the other key sets are in the order of the `SP_JOY_*` bits, so keys and a joystick join with an OR:

```c
static uint8_t rows[8];
static sp_controls_t pad;                   /* zero at the start */

void controls_read(void)
{
    uint8_t now;

    sp_keys_scan(rows);
    now = sp_keys_map(rows, sp_keys_cursor);
    if (joystick)                           /* NextReg 0x05 sets a joystick to port 0x1F */
        now |= sp_joy1_read();
    sp_controls_update(&pad, now);
}
```

`pad.held & SP_JOY_LEFT` is then true while left is down, and `pad.pressed & SP_JOY_FIRE1` at the one update when fire goes down.

For keys that the player chooses, keep 8 bytes of `SP_KEY_*` values in the same order and give them to `sp_keys_map`. Fill them from `sp_keys_first`, with `sp_keys_up_wait` between one key and the next. For a key that the scan already has, such as pause, test its bit: `rows[SP_KEY_P >> 3] & 1 << (SP_KEY_P & 7)`.

## sp_mouse_read

```c
uint8_t sp_mouse_read(sp_mouse_t *m, int16_t width, int16_t height) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Moves `m->x` and `m->y` by the mouse movement since the last read, and clamps them to the area the caller gives. Moving the mouse up decreases `y`. The first call on a new `sp_mouse_t` only records the port values. Each axis is checked on its own. When the X movement is outside `SP_MOUSE_DX_MIN` to `SP_MOUSE_DX_MAX`, X does not move, and Y still moves. When the Y movement in port counts is outside `SP_MOUSE_DY_MIN` to `SP_MOUSE_DY_MAX`, Y does not move, and X still moves. The port values are recorded either way, so the next read measures from them. The movement is the signed 8-bit difference of two reads, so a counter that wraps between reads gives the real movement.

**Arguments**

- `m`: caller state. Zero it and set `x` and `y` to the start position before the first call.
- `width`: 1 to 32767. `x` is clamped to 0 to `width - 1`. Not checked: with 0 or less, `x` becomes `width - 1`, which is negative.
- `height`: 1 to 32767. `y` is clamped to 0 to `height - 1`. Not checked in the same way.

**Returns** 1 if `x` or `y` changed, else 0.

**Changes** nothing outside `m`.

**Keeps** IX and IY. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_mouse_read.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_mouse_buttons_update

```c
uint8_t sp_mouse_buttons_update(sp_mouse_t *m) __preserves_regs(d,e,iyl,iyh) __z88dk_fastcall;
```

Reads the buttons from port 0xFADF, where a button that is down reads 0, and stores them in `m->held` with 1 = down. It sets `m->pressed` and `m->released` to the buttons that went down or up since the last update.

**Arguments**

- `m`: caller state, as for `sp_mouse_read`.

**Returns** `m->held`, a mix of the `SP_MOUSE_*` bits.

**Changes** nothing outside `m`.

**Keeps** DE, IX and IY. A, BC, HL and the flags can change.

The function is assembly. `sp_mouse_buttons_update.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_mouse_update

```c
uint8_t sp_mouse_update(sp_mouse_t *m, int16_t width, int16_t height) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Does what `sp_mouse_read` and then `sp_mouse_buttons_update` do, in one call: it moves and clamps `m->x` and `m->y`, and updates `m->held`, `m->pressed` and `m->released`. The first call on a new `sp_mouse_t` records the port values and updates the buttons.

For the Layer 2 screen sizes, `sp_mouse_256_update`, `sp_mouse_320_update` and `sp_mouse_640_update` do the same with the size built in, and are faster.

**Arguments**

- `m`, `width`, `height`: as for `sp_mouse_read`.

**Returns** 1 if `x` or `y` changed, else 0. The buttons are in `m->held`.

**Changes** nothing outside `m`.

**Keeps** IX and IY. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_mouse_update.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_mouse_256_update

```c
uint8_t sp_mouse_256_update(sp_mouse_t *m) __preserves_regs(iyl,iyh) __z88dk_fastcall;
```

`sp_mouse_update` for a 256x192 screen: `x` is clamped to 0 to 255 and `y` to 0 to 191.

**Arguments**

- `m`: caller state, as for `sp_mouse_read`.

**Returns** 1 if `x` or `y` changed, else 0. The buttons are in `m->held`.

**Changes** nothing outside `m`.

**Keeps** IX and IY. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_mouse_256_update.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_mouse_320_update

```c
uint8_t sp_mouse_320_update(sp_mouse_t *m) __preserves_regs(iyl,iyh) __z88dk_fastcall;
```

`sp_mouse_update` for a 320x256 screen: `x` is clamped to 0 to 319 and `y` to 0 to 255.

**Arguments**

- `m`: caller state, as for `sp_mouse_read`.

**Returns** 1 if `x` or `y` changed, else 0. The buttons are in `m->held`.

**Changes** nothing outside `m`.

**Keeps** IX and IY. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_mouse_320_update.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_mouse_640_update

```c
uint8_t sp_mouse_640_update(sp_mouse_t *m) __preserves_regs(iyl,iyh) __z88dk_fastcall;
```

`sp_mouse_update` for a 640x256 screen: `x` is clamped to 0 to 639 and `y` to 0 to 255.

**Arguments**

- `m`: caller state, as for `sp_mouse_read`.

**Returns** 1 if `x` or `y` changed, else 0. The buttons are in `m->held`.

**Changes** nothing outside `m`.

**Keeps** IX and IY. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_mouse_640_update.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_joy1_read

```c
uint8_t sp_joy1_read(void) __preserves_regs(d,e,iyl,iyh);
```

Reads pad 1, port 0x1F. The port gives the stick and its buttons as they are now, 1 = down. Fire 2 is kept: z88dk's `in_stick_kempston` masks it off.

Port 0x1F reads as a pad only while NextReg 0x05 sets a joystick to Kempston 1 or MD 1 (`SP_JOY_KEMPSTON1`, `SP_JOY_MD1`). Read NextReg 0x05 and take the modes with `SP_JOY_MODE_1` and `SP_JOY_MODE_2` first. The function does not read or change NextReg 0x05: the modes are the user's, set by NextZXOS.

**Returns** the port's byte, a mix of the `SP_JOY_*` bits.

**Changes** nothing.

**Keeps** DE, IX and IY. A, BC, HL and the flags can change.

The function is assembly. `sp_joy1_read.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_joy2_read

```c
uint8_t sp_joy2_read(void) __preserves_regs(d,e,iyl,iyh);
```

Reads pad 2, port 0x37, as `sp_joy1_read` reads pad 1. Port 0x37 reads as a pad only while NextReg 0x05 sets a joystick to Kempston 2 or MD 2 (`SP_JOY_KEMPSTON2`, `SP_JOY_MD2`).

**Returns** the port's byte, a mix of the `SP_JOY_*` bits.

**Changes** nothing.

**Keeps** DE, IX and IY. A, BC, HL and the flags can change.

The function is assembly. `sp_joy2_read.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_keys_scan

```c
void sp_keys_scan(uint8_t *rows) __preserves_regs(d,e,iyl,iyh) __z88dk_fastcall;
```

Reads the whole keyboard, every key that is down.

**Arguments**

- `rows`: 8 bytes for the result, one for each half row in the order of `SP_KEY`. Bits 4:0 are its keys, 1 = down. Bits 7:5 are 0.

**Returns** nothing.

**Changes** nothing outside `rows`.

**Keeps** DE, IX and IY. A, BC, HL and the flags can change.

The function is assembly. `sp_keys_scan.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.5.0`

## sp_keys_map

```c
uint8_t sp_keys_map(const uint8_t *rows, const uint8_t *keys) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Turns 8 keys into the 8 bits of a byte. With `keys` in the order of the `SP_JOY_*` bits, the result can be ORed with `sp_joy1_read()`.

**Arguments**

- `rows`: the keyboard, from `sp_keys_scan`.
- `keys`: 8 `SP_KEY_*` values, for bits 0 to 7 of the result. `SP_KEY_NONE` for a bit that has no key. Two bits can have the same key.

**Returns** the bits of the keys that are down.

**Changes** nothing.

**Keeps** IX and IY. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_keys_map.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.5.0`

## sp_keys_cursor

```c
extern const uint8_t sp_keys_cursor[8];
```

Keys for `sp_keys_map`, in the order of the `SP_JOY_*` bits, for the cursor keys: 8 right, 5 left, 6 down, 7 up, 0 fire 1. The other three are `SP_KEY_NONE`.

**Calls** none. It is data.

**Since** `0.5.0`

## sp_keys_sinclair1

```c
extern const uint8_t sp_keys_sinclair1[8];
```

Keys for `sp_keys_map`, in the order of the `SP_JOY_*` bits, for Sinclair joystick 1: 7 right, 6 left, 8 down, 9 up, 0 fire 1. The other three are `SP_KEY_NONE`.

A joystick that NextReg 0x05 sets to Sinclair 1 presses these keys.

**Calls** none. It is data.

**Since** `0.5.0`

## sp_keys_sinclair2

```c
extern const uint8_t sp_keys_sinclair2[8];
```

Keys for `sp_keys_map`, in the order of the `SP_JOY_*` bits, for Sinclair joystick 2: 2 right, 1 left, 3 down, 4 up, 5 fire 1. The other three are `SP_KEY_NONE`.

A joystick that NextReg 0x05 sets to Sinclair 2 presses these keys.

**Calls** none. It is data.

**Since** `0.5.0`

## sp_keys_first

```c
uint8_t sp_keys_first(const uint8_t *rows) __z88dk_fastcall;
```

Finds a key that is down, for a menu where the player chooses the keys. With more than one key down it gives the one with the lowest `SP_KEY_*` value.

The cursor keys, DELETE and the other extra keys of the Next's keyboard each press two keys, a shift and another key. CAPS SHIFT has the value 0, so for those with CAPS SHIFT the result is `SP_KEY_CAPS`.

**Arguments**

- `rows`: the keyboard, from `sp_keys_scan`.

**Returns** the key as an `SP_KEY_*` value, or `SP_KEY_NONE` when no key is down.

**Changes** nothing.

**Calls** none.

**Since** `0.5.0`

## sp_keys_up_wait

```c
void sp_keys_up_wait(void);
```

Waits until no key is down. It reads the port, so it needs no scan and works with interrupts off. It does not look at a joystick, except one that NextReg 0x05 sets to press keys.

**Arguments** none.

**Returns** nothing.

**Changes** nothing.

**Calls** none.

**Since** `0.5.0`

## sp_controls_update

```c
void sp_controls_update(sp_controls_t *c, uint8_t now) __preserves_regs(d,e,iyl,iyh) __z88dk_callee;
```

Puts `now` in `c->held`, and sets `c->pressed` and `c->released` to the bits that went up to 1 or down to 0 since the last update.

`pressed` and `released` last for one update. Update once for each pass of the rules that reads them: an update that no pass reads loses its presses, and a pass with no update of its own sees them twice.

**Arguments**

- `c`: caller state. Zero it before the first update.
- `now`: the controls, 1 = down, from `sp_keys_map`, `sp_joy1_read` or both.

**Returns** nothing.

**Changes** nothing outside `c`.

**Keeps** DE, IX and IY. A, BC, HL and the flags can change.

The function is assembly. `sp_controls_update.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.5.0`

## sp_key_edge

```c
uint8_t sp_key_edge(uint8_t *last);
```

Reports a key once, when it goes down. A key held over many calls is reported on the first only.

**Arguments**

- `last`: caller state, 0 at the start.

**Returns** the key code from `in_inkey` when it differs from the key at the last call and is not 0, else 0.

**Changes** nothing outside `*last`.

**Calls** none. It uses z88dk's `in_inkey`.

**Since** `0.1.0`

## sp_key_wait_one_of

```c
uint8_t sp_key_wait_one_of(const char *keys);
```

Waits until no key is down, then until a key in `keys` is pressed. Other keys are ignored.

**Arguments**

- `keys`: zero-terminated list of key codes as `in_inkey` returns them. Case matters. Not checked: with an empty list the function never returns.

**Returns** the key pressed.

**Changes** nothing.

**Calls** none. It uses z88dk's `in_wait_nokey` and `in_inkey`.

**Since** `0.1.0`
