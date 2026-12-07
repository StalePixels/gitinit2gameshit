#include <errno.h>
#include <arch/zxn/esxdos.h>
#include "file/file.h"

uint8_t sp_nex_data_seek_fwd(uint32_t n)
{
    errno = 0;
    esx_f_seek(sp_nex_fd, n, ESX_SEEK_FWD);
    return (uint8_t)errno;
}
