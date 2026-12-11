#ifndef dotn
#error "sp_dot_map_load is for dot commands only (-Ddotn). A NEX uses sp_nex_map_load: docs/file.md"
#endif

#include <stdint.h>
#include <arch/zxn/esxdos.h>
#include "file/file.h"

/* sp_dot_map_state.c lays the state out as an sp_file_map_t. */
#define MAP ((sp_file_map_t *)&sp_dot_map_pages)

uint8_t sp_dot_map_load(const uint8_t *pages, uint8_t n)
{
    uint8_t fd = esx_m_gethandle();

    sp_dot_map_n = 0;
    if (!fd)
        return SP_DOT_NO_HANDLE;
    return sp_file_map_load(MAP, fd, pages, n, 0);
}
