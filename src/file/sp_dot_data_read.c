#ifndef dotn
#error "sp_dot_data_read is for dot commands only (-Ddotn). A NEX uses sp_nex_data_read: docs/file.md"
#endif

#include <stdint.h>
#include <arch/zxn/esxdos.h>
#include "file/file.h"
#include "file/appended/dot.h"
#include "file/appended/read.h"

uint16_t sp_dot_data_read(void *buf, uint16_t size)
{
    return appended_read(esx_m_gethandle(), buf, size);
}
