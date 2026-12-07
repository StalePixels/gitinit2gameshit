#include <stdbool.h>
#include <errno.h>
#include <arch/zxn/esxdos.h>
#include "file/file.h"

int sp_file_line_read(uint8_t handle, char *buf, uint16_t size)
{
    uint16_t at = 0;
    bool any = false;
    uint8_t c;

    for (;;) {
        errno = 0;
        if (esx_f_read(handle, &c, 1) != 1) {
            if (errno) {
                buf[at] = 0;
                return SP_FILE_READ_ERROR;
            }
            break;
        }
        any = true;
        if (c == '\n') break;
        if (c == '\r') continue;
        /* Past size - 1 bytes the rest of the line is read and dropped */
        if (at + 1 < size) buf[at++] = (char)c;
    }

    buf[at] = 0;
    return any ? (int)at : SP_FILE_EOF;
}
