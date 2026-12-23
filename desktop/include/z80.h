/* The desktop build's <z80.h>. */
#ifndef SP_DESKTOP_Z80_H
#define SP_DESKTOP_Z80_H

#include "arch/zxn.h"

#define z80_outp(port, value)  sp_host_out(port, value)
#define z80_inp(port)          sp_host_in(port)
uint8_t z80_get_int_state(void);
void z80_set_int_state(uint8_t state);
/* Both return the address after the last byte; n 0 is 256. */
void *z80_otir(const void *src, uint8_t port, uint8_t n);
void *z80_inir(void *dst, uint8_t port, uint8_t n);

#endif
