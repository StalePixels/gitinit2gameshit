# text

String helpers: word-wrap cut points, NextZXOS message strings, numbers as digits, packed BCD, number parsing and an 8-bit checksum.

```c
#include "text/text.h"
```

Compile with `-I` set to this repo's `src/` folder.

No function here accesses the hardware. `sp_bcd_add` is assembly, and the others are plain C. No function in this folder changes an MMU slot or calls another library function. `sp_parse_u16` uses the compiler's 32-bit arithmetic, which z88dk links in main memory unless the program moves its library.

## Checks and the caller

The string functions stop at a 0 byte, so the caller gives them strings that end with one. `sp_parse_u16` checks every character and the value, and returns `false` for anything it cannot read. No function checks a pointer. `sp_sum8` reads `len` bytes, whatever they hold. `sp_txt_wrap_point` does not check `width`: a `width` of 0 returns 0. The BCD functions do not check that each half byte is 0 to 9.

## sp_txt_wrap_point

```c
uint8_t sp_txt_wrap_point(const char *str, uint8_t width);
```

Finds where to end the next line of word-wrapped text. The line runs to the first 0 byte, the first `'\n'` or `width` characters, whichever comes first. When it stops at `width` in the middle of a word (the next character is not `' '`, `'\n'` or 0), the cut moves back to the last space in the line. A line with no space in it after its first character is cut at `width`.

**Arguments**
- `str`: the text still to print.
- `width`: line width in characters, 1 to 255. It is not checked; 0 returns 0.

**Returns** the number of characters to print on this line. The character at `str[result]` is then 0, `' '`, `'\n'` or the start of a cut word. The caller skips one `' '` or `'\n'` there before the next line.

**Changes** nothing.

**Calls** none.

**Since** `0.1.0`

## sp_txt_bit7_len

```c
uint16_t sp_txt_bit7_len(const char *str);
```

Gives the length of a string that ends with bit 7 set on its last character, the form of NextZXOS and esxDOS error messages. A 0 byte before such a character also ends the string and is not counted.

**Arguments**
- `str`: the string.

**Returns** the number of characters, the one with bit 7 set included.

**Changes** nothing.

**Calls** none.

**Since** `0.1.0`

## sp_parse_u16

```c
bool sp_parse_u16(const char *str, uint16_t *out);
```

Reads an unsigned decimal number, 0 to 65535. The whole string must be digits `'0'` to `'9'`: no sign and no spaces.

**Arguments**
- `str`: the text, ended by a 0 byte.
- `out`: where the value goes. Written only on success.

**Returns** `true` on success; `false` for an empty string, any other character, or a value over 65535.

**Changes** nothing.

**Calls** none.

**Since** `0.1.0`

## sp_u16_digits

```c
uint8_t sp_u16_digits(char *to, uint16_t value, uint8_t width, char pad);
```

Writes a number as decimal digits, aligned to the right in `width` characters, with `pad` in front. It writes no 0 byte at the end, so it can write into the middle of a line. It subtracts powers of 10 and does not divide.

**Arguments**
- `to`: room for `width` characters.
- `value`: the number, 0 to 65535.
- `width`: 0 to 255. 0 writes nothing.
- `pad`: the character in front of the digits, for example `' '` or `'0'`.

**Returns** the digits that the number has, 1 to 5. When that is more than `width`, the number does not fit, and only its last `width` digits are written.

**Changes** nothing.

**Calls** none.

**Since** `0.5.0`

## sp_bcd_add

```c
void sp_bcd_add(uint8_t *to, const uint8_t *add, uint8_t bytes) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Adds the packed BCD number `add` to `to`. Each byte holds two decimal digits, and the lowest byte comes first: 1234 in three bytes is `0x34, 0x12, 0x00`. A score in this form needs no division to print. A carry out of the last byte is lost: in two bytes, 9999 + 1 is 0.

**Arguments**
- `to`: `bytes` bytes, every half byte 0 to 9.
- `add`: `bytes` bytes, every half byte 0 to 9. It can be the same address as `to`, which doubles the number.
- `bytes`: 1 to 255, or 0 for 256.

**Returns** nothing.

**Changes** nothing outside `to`.

**Keeps** IX and IY. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_bcd_add.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.5.0`

## sp_bcd_digits

```c
uint8_t sp_bcd_digits(char *to, const uint8_t *bcd, uint8_t bytes, char pad);
```

Writes a packed BCD number, in the form of `sp_bcd_add`, as `2 * bytes` characters: `pad` for each 0 in front, then the digits. The number 0 is one `'0'` after the pads. It writes no 0 byte at the end.

**Arguments**
- `to`: room for `2 * bytes` characters.
- `bcd`: `bytes` bytes, lowest first, every half byte 0 to 9.
- `bytes`: 1 to 127. It is not checked; 0 writes nothing and returns 0.
- `pad`: the character for each 0 in front, for example `' '` or `'0'`.

**Returns** the digits that the number has, at least 1.

**Changes** nothing.

**Calls** none.

**Since** `0.5.0`

## sp_sum8

```c
uint8_t sp_sum8(const void *buf, uint16_t len);
```

Adds `len` bytes, modulo 256.

**Arguments**
- `buf`: the bytes.
- `len`: 0 to 65535.

**Returns** the sum; 0 for `len` 0.

**Changes** nothing.

**Calls** none.

**Since** `0.1.0`
