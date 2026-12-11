#ifndef dotn
#error "sp_dot_map_read is for dot commands only (-Ddotn). A NEX uses sp_nex_map_read: docs/file.md"
#endif

#include <stdint.h>
#include "file/file.h"

/* sp_dot_map_state.c lays the state out as an sp_file_map_t. */
#define MAP ((const sp_file_map_t *)&sp_dot_map_pages)

uint8_t sp_dot_map_read(uint32_t pos, void *buf, uint16_t size)
{
    return sp_file_map_read(MAP, sp_dot_base + pos, buf, size);
}
