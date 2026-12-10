#include <stdint.h>
#include "file/file.h"
#include "file/appended/nex.h"
#include "file/appended/seek.h"

uint8_t sp_nex_data_seek(uint32_t pos)
{
    return appended_seek(sp_nex_fd, pos);
}
