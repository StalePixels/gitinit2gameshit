#ifndef dotn
#error "sp_dot_data_seek is for dot commands only (-Ddotn). A NEX uses sp_nex_data_seek: docs/file.md"
#endif

#include <stdint.h>
#include <arch/zxn/esxdos.h>
#include "file/file.h"
#include "file/appended/dot.h"
#include "file/appended/seek.h"

uint8_t sp_dot_data_seek(uint32_t pos)
{
    return appended_seek(esx_m_gethandle(), pos);
}
