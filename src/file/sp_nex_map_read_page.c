#include <stdint.h>
#include "file/file.h"
#include "file/appended/nex.h"
#include "file/appended/map_read_page.h"

uint8_t sp_nex_map_read_page(uint32_t pos, uint8_t page, uint16_t off, uint16_t size)
{
    return appended_map_read_page(pos, page, off, size);
}
