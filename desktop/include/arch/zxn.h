/* The desktop build's <arch/zxn.h>: z88dk's names for NextRegs, ports and
 * their bits, with the register and port access going to the machine model in
 * desktop/. sp.py desktop build writes zxn_names.h from the z88dk image.
 */
#ifndef SP_DESKTOP_ARCH_ZXN_H
#define SP_DESKTOP_ARCH_ZXN_H

#include <stddef.h>
#include <stdint.h>
#include "zxn_names.h"

void sp_host_nr_write(uint8_t reg, uint8_t value);
uint8_t sp_host_nr_read(uint8_t reg);
void sp_host_out(uint16_t port, uint8_t value);
uint8_t sp_host_in(uint16_t port);

#define ZXN_NEXTREG(reg, val)    sp_host_nr_write(reg, val)
#define ZXN_NEXTREGA(reg, val)   sp_host_nr_write(reg, val)
#define ZXN_WRITE_REG(reg, val)  sp_host_nr_write(reg, val)
#define ZXN_READ_REG(reg)        sp_host_nr_read(reg)

#define ZXN_WRITE_MMU0(val)  sp_host_nr_write(0x50, val)
#define ZXN_WRITE_MMU1(val)  sp_host_nr_write(0x51, val)
#define ZXN_WRITE_MMU2(val)  sp_host_nr_write(0x52, val)
#define ZXN_WRITE_MMU3(val)  sp_host_nr_write(0x53, val)
#define ZXN_WRITE_MMU4(val)  sp_host_nr_write(0x54, val)
#define ZXN_WRITE_MMU5(val)  sp_host_nr_write(0x55, val)
#define ZXN_WRITE_MMU6(val)  sp_host_nr_write(0x56, val)
#define ZXN_WRITE_MMU7(val)  sp_host_nr_write(0x57, val)
#define ZXN_READ_MMU0()  sp_host_nr_read(0x50)
#define ZXN_READ_MMU1()  sp_host_nr_read(0x51)
#define ZXN_READ_MMU2()  sp_host_nr_read(0x52)
#define ZXN_READ_MMU3()  sp_host_nr_read(0x53)
#define ZXN_READ_MMU4()  sp_host_nr_read(0x54)
#define ZXN_READ_MMU5()  sp_host_nr_read(0x55)
#define ZXN_READ_MMU6()  sp_host_nr_read(0x56)
#define ZXN_READ_MMU7()  sp_host_nr_read(0x57)

#define zx_border(colour)  sp_host_out(0xFE, colour)

/* z88dk's calling convention words mean nothing to the host compiler. */
#define __preserves_regs(...)
#define __z88dk_fastcall
#define __z88dk_callee
#define __naked

#endif
