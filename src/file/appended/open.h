/*
 * The work of sp_nex_data_open and sp_dot_data_open: read the 8-byte
 * trailer at the end of the file fd ("NXAD" after the 32-bit offset of the
 * data) and set AD_BASE. Include file/appended/nex.h or dot.h first.
 */
#include <errno.h>
#include <arch/zxn/esxdos.h>

static uint8_t appended_open(uint8_t fd)
{
    struct esx_stat st;
    uint8_t tail[8];

    if (!fd)
        return AD_NO_HANDLE;
    AD_POS = AD_POS_UNKNOWN;
    errno = 0;
    if (esx_f_fstat(fd, &st))
        return (uint8_t)errno;
    if (st.size < 8)
        return AD_NO_DATA;
    esx_f_seek(fd, st.size - 8, ESX_SEEK_SET);
    if (errno)
        return (uint8_t)errno;
    if (esx_f_read(fd, tail, 8) != 8)
        return errno ? (uint8_t)errno : AD_NO_DATA;
    if (tail[4] != 'N' || tail[5] != 'X' || tail[6] != 'A' || tail[7] != 'D')
        return AD_NO_DATA;
    if (*(uint32_t *)tail > st.size - 8)
        return AD_NO_DATA;
    AD_BASE = *(uint32_t *)tail;
    return 0;
}
