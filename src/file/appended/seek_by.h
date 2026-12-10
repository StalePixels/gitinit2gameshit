/*
 * The work of sp_nex_data_seek_fwd, sp_nex_data_seek_bwd, sp_dot_data_seek_fwd
 * and sp_dot_data_seek_bwd: move the position of the file fd n bytes,
 * forward (ESX_SEEK_FWD) or back (ESX_SEEK_BWD).
 */
#include <errno.h>
#include <arch/zxn/esxdos.h>

static uint8_t appended_seek_by(uint8_t fd, uint32_t n, uint8_t whence)
{
    errno = 0;
    esx_f_seek(fd, n, whence);
    return (uint8_t)errno;
}
