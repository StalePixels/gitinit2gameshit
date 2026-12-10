#include <stdint.h>
#include "file/file.h"
#include "file/appended/nex.h"
#include "file/appended/map_load.h"

uint8_t sp_nex_map_load(const uint8_t *pages, uint8_t n)
{
    return appended_map_load(sp_nex_fd, pages, n);
}
