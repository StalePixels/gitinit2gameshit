# text

String helpers: word-wrap cut points, NextZXOS message strings, number parsing and an 8-bit checksum.

```c
#include "text/text.h"
```

Compile with `-I` set to this repo's `src/` folder.

Plain C with no hardware access. No function in this folder changes an MMU slot or calls another library function. `sp_parse_u16` uses the compiler's 32-bit arithmetic, which z88dk links in main memory unless the program moves its library.

## Checks and the caller

The string functions stop at a 0 byte, so the caller gives them strings that end with one. `sp_parse_u16` checks every character and the value, and returns `false` for anything it cannot read. No function checks a pointer. `sp_sum8` reads `len` bytes, whatever they hold. `sp_txt_wrap_point` does not check `width`: a `width` of 0 returns 0.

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
