/*
 * The work of sp_nex_data_read and sp_dot_data_read: read up to size bytes
 * from the file fd into buf, and keep AD_POS. Include file/appended/nex.h or
 * dot.h first.
 */
#include <errno.h>
#include <arch/zxn/esxdos.h>

static uint16_t appended_read(uint8_t fd, void *buf, uint16_t size)
{
    uint16_t n;

    errno = 0;
    n = esx_f_read(fd, buf, size);
    if (errno)
        AD_POS = AD_POS_UNKNOWN;
    else if (AD_POS != AD_POS_UNKNOWN)
        AD_POS += n;
    return n;
}
