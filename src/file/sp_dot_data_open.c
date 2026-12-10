#ifndef dotn
#error "sp_dot_data_open is for dot commands only (-Ddotn). A NEX uses sp_nex_data_open: docs/file.md"
#endif

#include <stdint.h>
#include <arch/zxn/esxdos.h>
#include "file/file.h"
#include "file/appended/dot.h"
#include "file/appended/open.h"

uint8_t sp_dot_data_open(void)
{
    return appended_open(esx_m_gethandle());
}
