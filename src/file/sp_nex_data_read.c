#include <errno.h>
#include <arch/zxn/esxdos.h>
#include "file/file.h"

uint16_t sp_nex_data_read(void *buf, uint16_t size)
{
    uint16_t n;

    errno = 0;
    n = esx_f_read(sp_nex_fd, buf, size);
    if (errno)
        sp_nex_pos = SP_NEX_POS_UNKNOWN;
    else if (sp_nex_pos != SP_NEX_POS_UNKNOWN)
        sp_nex_pos += n;
    return n;
}
