#include <errno.h>
#include <arch/zxn/esxdos.h>
#include "file/file.h"

uint8_t sp_nex_data_open(void)
{
    struct esx_stat st;
    uint8_t tail[8];

    if (!sp_nex_fd)
        return SP_NEX_NO_HANDLE;
    sp_nex_pos = SP_NEX_POS_UNKNOWN;
    errno = 0;
    if (esx_f_fstat(sp_nex_fd, &st))
        return (uint8_t)errno;
    if (st.size < 8)
        return SP_NEX_NO_DATA;
    esx_f_seek(sp_nex_fd, st.size - 8, ESX_SEEK_SET);
    if (errno)
        return (uint8_t)errno;
    if (esx_f_read(sp_nex_fd, tail, 8) != 8)
        return errno ? (uint8_t)errno : SP_NEX_NO_DATA;
    if (tail[4] != 'N' || tail[5] != 'X' || tail[6] != 'A' || tail[7] != 'D')
        return SP_NEX_NO_DATA;
    if (*(uint32_t *)tail > st.size - 8)
        return SP_NEX_NO_DATA;
    sp_nex_base = *(uint32_t *)tail;
    return 0;
}
