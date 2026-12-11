#include <stdint.h>
#include "file/file.h"

/* sp_nex_map_state.c lays the state out as an sp_file_map_t. */
#define MAP ((sp_file_map_t *)&sp_nex_map_pages)

uint8_t sp_nex_map_load(const uint8_t *pages, uint8_t n)
{
    sp_nex_map_n = 0;
    if (!sp_nex_fd)
        return SP_NEX_NO_HANDLE;
    return sp_file_map_load(MAP, sp_nex_fd, pages, n, 0);
}
