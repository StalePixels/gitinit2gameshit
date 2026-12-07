#include <errno.h>
#include <arch/zxn/esxdos.h>
#include "file/file.h"

uint8_t sp_nex_data_seek(uint32_t pos)
{
    pos += sp_nex_base;
    if (pos == sp_nex_pos)
        return 0;
    errno = 0;
    esx_f_seek(sp_nex_fd, pos, ESX_SEEK_SET);
    sp_nex_pos = errno ? SP_NEX_POS_UNKNOWN : pos;
    return (uint8_t)errno;
}
