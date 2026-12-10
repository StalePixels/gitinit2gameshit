#ifndef dotn
#error "sp_dot_data_seek_fwd is for dot commands only (-Ddotn). A NEX uses sp_nex_data_seek_fwd: docs/file.md"
#endif

#include <stdint.h>
#include <arch/zxn/esxdos.h>
#include "file/file.h"
#include "file/appended/dot.h"
#include "file/appended/seek_by.h"

uint8_t sp_dot_data_seek_fwd(uint32_t n)
{
    return appended_seek_by(esx_m_gethandle(), n, ESX_SEEK_FWD);
}
