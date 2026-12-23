/* The desktop build's <input.h>: the keyboard calls. The IN_KEY_SCANCODE_
 * names are z88dk's, from zxn_names.h.
 */
#ifndef SP_DESKTOP_INPUT_H
#define SP_DESKTOP_INPUT_H

#include <stdint.h>
#include "arch/zxn.h"

int in_inkey(void);
int in_key_pressed(uint16_t scancode);
int in_test_key(void);
uint16_t in_key_scancode(int c);
void in_wait_key(void);
void in_wait_nokey(void);

#endif
