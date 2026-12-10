#include <stdint.h>
#include "file/file.h"
#include "file/appended/nex.h"
#include "file/appended/read.h"

uint16_t sp_nex_data_read(void *buf, uint16_t size)
{
    return appended_read(sp_nex_fd, buf, size);
}
