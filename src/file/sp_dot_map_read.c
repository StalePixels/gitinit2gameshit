#ifndef dotn
#error "sp_dot_map_read is for dot commands only (-Ddotn). A NEX uses sp_nex_map_read: docs/file.md"
#endif

#include <stdint.h>
#include "file/file.h"
#include "file/appended/dot.h"
#include "file/appended/map_read.h"

uint8_t sp_dot_map_read(uint32_t pos, void *buf, uint16_t size)
{
    return appended_map_read(pos, buf, size);
}
