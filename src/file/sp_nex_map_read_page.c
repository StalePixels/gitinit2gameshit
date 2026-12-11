#include <stdint.h>
#include "file/file.h"

/* sp_nex_map_state.c lays the state out as an sp_file_map_t. */
#define MAP ((const sp_file_map_t *)&sp_nex_map_pages)

uint8_t sp_nex_map_read_page(uint32_t pos, uint8_t page, uint16_t off, uint16_t size)
{
    return sp_file_map_read_page(MAP, sp_nex_base + pos, page, off, size);
}
