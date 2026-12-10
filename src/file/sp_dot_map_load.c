#ifndef dotn
#error "sp_dot_map_load is for dot commands only (-Ddotn). A NEX uses sp_nex_map_load: docs/file.md"
#endif

#include <stdint.h>
#include <arch/zxn/esxdos.h>
#include "file/file.h"
#include "file/appended/dot.h"
#include "file/appended/map_load.h"

uint8_t sp_dot_map_load(const uint8_t *pages, uint8_t n)
{
    return appended_map_load(esx_m_gethandle(), pages, n);
}
