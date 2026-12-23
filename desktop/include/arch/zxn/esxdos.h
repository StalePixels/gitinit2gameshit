/* The desktop build's <arch/zxn/esxdos.h>: the file calls, on the host's
 * files (docs/desktop.md, "Files"). A call that is not here does not compile.
 */
#ifndef SP_DESKTOP_ESXDOS_H
#define SP_DESKTOP_ESXDOS_H

#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include "arch/zxn.h"

struct dos_tm {
    uint16_t time;
    uint16_t date;
};

struct esx_stat {
    uint8_t drive;
    uint8_t device;
    uint8_t attr;
    struct dos_tm time;     /* always 0 */
    uint32_t size;
};

unsigned char esx_f_open(const char *filename, unsigned char mode);
unsigned char esx_f_close(unsigned char handle);
unsigned char esx_f_sync(unsigned char handle);
unsigned char esx_f_fstat(unsigned char handle, struct esx_stat *es);
unsigned char esx_f_stat(const char *filename, struct esx_stat *es);
unsigned char esx_f_unlink(const char *filename);
unsigned char esx_f_mkdir(const char *pathname);
uint32_t esx_f_fgetpos(unsigned char handle);
uint32_t esx_f_seek(unsigned char handle, uint32_t distance, unsigned char whence);
uint16_t esx_f_read(unsigned char handle, void *dst, size_t nbytes);
uint16_t esx_f_write(unsigned char handle, const void *src, size_t nbytes);

#endif
