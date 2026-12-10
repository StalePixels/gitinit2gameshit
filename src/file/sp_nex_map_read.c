#include <stdint.h>
#include "file/file.h"
#include "file/appended/nex.h"
#include "file/appended/map_read.h"

uint8_t sp_nex_map_read(uint32_t pos, void *buf, uint16_t size)
{
    return appended_map_read(pos, buf, size);
}
