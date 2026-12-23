/* The desktop build's <arch/zxn/sysvar.h>. Only FRAMES has a value. */
#ifndef SP_DESKTOP_SYSVAR_H
#define SP_DESKTOP_SYSVAR_H

#include <stdint.h>

uint8_t *sp_host_frames(void);
#undef __SYSVAR_FRAMES
#define __SYSVAR_FRAMES  sp_host_frames()

#endif
