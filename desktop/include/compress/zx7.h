/* The desktop build's <compress/zx7.h>. */
#ifndef SP_DESKTOP_ZX7_H
#define SP_DESKTOP_ZX7_H

void dzx7_standard(const void *src, void *dst);
#define dzx7_turbo  dzx7_standard
#define dzx7_mega   dzx7_standard

#endif
