#include <stdint.h>
#include <arch/zxn/esxdos.h>
#include "file/file.h"
#include "file/appended/nex.h"
#include "file/appended/seek_by.h"

uint8_t sp_nex_data_seek_fwd(uint32_t n)
{
    return appended_seek_by(sp_nex_fd, n, ESX_SEEK_FWD);
}
