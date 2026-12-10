#include <stdint.h>
#include "file/file.h"
#include "file/appended/nex.h"
#include "file/appended/open.h"

uint8_t sp_nex_data_open(void)
{
    return appended_open(sp_nex_fd);
}
