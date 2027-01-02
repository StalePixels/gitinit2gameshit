/*
 * text: string helpers for wrapping, NextZXOS messages, numbers as digits,
 * number parsing and checksums. No hardware access. sp_bcd_add is assembly,
 * and the others are plain C.
 *
 * No function here changes an MMU slot or calls another library function.
 *
 * Checks: the string functions stop at a 0 byte. sp_parse_u16 checks every
 * character and the value. No function checks a pointer, and sp_sum8
 * reads len bytes whatever they hold.
 */

#ifndef SP_TEXT_H
#define SP_TEXT_H

#include <stdint.h>
#include <stdbool.h>

/*
 * sp_txt_wrap_point: find where to end the next line of word-wrapped text.
 * The line runs to the first 0 byte, the first '\n' or width characters,
 * whichever comes first. When it stops at width in the middle of a word
 * (the next character is not ' ', '\n' or 0), the cut moves back to the
 * last space in the line; a line with no space in it after its first
 * character is cut at width.
 *   str:   the text still to print.
 *   width: line width in characters, 1 to 255. Not checked; 0 returns 0.
 * Returns the number of characters to print on this line. The character
 * at str[result] is then 0, ' ', '\n' or the start of a cut word; the
 * caller skips one ' ' or '\n' there before the next line.
 * Changes: nothing. MMU: none.
 * Calls: none.
 */
uint8_t sp_txt_wrap_point(const char *str, uint8_t width);

/*
 * sp_txt_bit7_len: length of a string that ends with bit 7 set on its last
 * character, the form of NextZXOS and esxDOS error messages. A 0 byte
 * before such a character also ends the string and is not counted.
 *   str: the string.
 * Returns the number of characters, the one with bit 7 set included.
 * Changes: nothing. MMU: none.
 * Calls: none.
 */
uint16_t sp_txt_bit7_len(const char *str);

/*
 * sp_parse_u16: read an unsigned decimal number, 0 to 65535.
 * The whole string must be digits '0' to '9': no sign, no spaces.
 *   str: the text, ended by a 0 byte.
 *   out: where the value goes. Written only on success.
 * Returns true on success; false for an empty string, any other
 * character, or a value over 65535.
 * Changes: nothing. MMU: none.
 * Calls: none.
 */
bool sp_parse_u16(const char *str, uint16_t *out);

/*
 * sp_u16_digits: write a number as decimal digits, aligned to the right in
 * width characters, with pad in front. No 0 byte goes at the end. It does not
 * divide.
 *   to:    room for width characters.
 *   value: the number.
 *   width: 0 to 255. 0 writes nothing.
 *   pad:   the character in front of the digits, for example ' ' or '0'.
 * Returns the digits that the number has, 1 to 5. When that is more than
 * width, only the last width digits are written.
 * Changes: nothing. MMU: none.
 * Calls: none.
 */
uint8_t sp_u16_digits(char *to, uint16_t value, uint8_t width, char pad);

/*
 * sp_bcd_add: add a packed BCD number to another: to = to + add. Each byte
 * holds two decimal digits, and the lowest byte comes first. A carry out of
 * the last byte is lost, so 99 99 + 01 00 is 00 00.
 *   to, add: bytes bytes each, every half byte 0 to 9. Not checked. They can
 *            be the same number, which doubles it.
 *   bytes:   1 to 255, or 0 for 256.
 * Changes: nothing else. Keeps IX and IY. MMU: none.
 * Calls: none.
 */
void sp_bcd_add(uint8_t *to, const uint8_t *add, uint8_t bytes) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_bcd_digits: write a packed BCD number, lowest byte first, as 2 * bytes
 * characters: pad for each 0 in front, then the digits. The number 0 is one
 * '0' after the pads. No 0 byte goes at the end.
 *   to:    room for 2 * bytes characters.
 *   bcd:   the number, every half byte 0 to 9. Not checked.
 *   bytes: 1 to 127. Not checked; 0 writes nothing and returns 0.
 *   pad:   the character for each 0 in front, for example ' ' or '0'.
 * Returns the digits that the number has, at least 1.
 * Changes: nothing. MMU: none.
 * Calls: none.
 */
uint8_t sp_bcd_digits(char *to, const uint8_t *bcd, uint8_t bytes, char pad);

/*
 * sp_sum8: the sum of len bytes, modulo 256.
 *   buf: the bytes.
 *   len: 0 to 65535.
 * Returns the sum; 0 for len 0.
 * Changes: nothing. MMU: none.
 * Calls: none.
 */
uint8_t sp_sum8(const void *buf, uint16_t len);

#endif
