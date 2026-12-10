/*
 * The work of sp_nex_data_seek and sp_dot_data_seek: set the position of
 * the file fd to AD_BASE + pos, with no call when AD_POS is there already.
 * Include file/appended/nex.h or dot.h first.
 */
#include <errno.h>
#include <arch/zxn/esxdos.h>

static uint8_t appended_seek(uint8_t fd, uint32_t pos)
{
    pos += AD_BASE;
    if (pos == AD_POS)
        return 0;
    errno = 0;
    esx_f_seek(fd, pos, ESX_SEEK_SET);
    AD_POS = errno ? AD_POS_UNKNOWN : pos;
    return (uint8_t)errno;
}
