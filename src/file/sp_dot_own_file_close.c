#include <arch/zxn/esxdos.h>
#include "file/file.h"

uint8_t sp_dot_own_file_close(void)
{
    return esx_f_close(esx_m_gethandle());
}
