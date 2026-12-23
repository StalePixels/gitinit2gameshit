/* esxDOS file calls on the host's files. Names are relative to the folder in
 * SP_DESKTOP_FILES, or to the current folder: a drive letter and a leading
 * slash are taken off.
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif

#include "arch/zxn/esxdos.h"
#include "machine.h"

#define FILES  16
#define FAILED 255

static FILE *files[FILES + 1];      /* handles 1 to FILES; the appended data has the last one */

/* The state of src/file/sp_nex_fd.asm: the handle of the file with the
 * appended data, 0 when there is none. */
uint8_t sp_nex_fd;
uint32_t sp_nex_base;
uint32_t sp_nex_pos = 0xFFFFFFFFu;

void sp_host_data_open(const char *path)
{
    files[FILES] = fopen(path, "rb");
    if (files[FILES])
        sp_nex_fd = FILES;
}

/* After a call that failed: errno becomes esxDOS's number for the error,
 * which programs compare with the ESX_ names. */
static unsigned char fail(void)
{
    switch (errno) {
    case ENOENT: errno = ESX_ENOENT; break;
    case EEXIST: errno = ESX_EEXIST; break;
    case EBADF:  errno = ESX_EBADF; break;
    case EMFILE: errno = ESX_ENFILE; break;
    case EISDIR: errno = ESX_EISDIR; break;
    case EROFS: case EACCES: case EPERM: errno = ESX_ERDONLY; break;
    case ENOSPC: errno = ESX_ENOSPC; break;
    case ENAMETOOLONG: errno = ESX_ENAMETOOLONG; break;
    default: errno = ESX_EIO;
    }
    return FAILED;
}

static FILE *file_of(unsigned char handle)
{
    if (handle >= 1 && handle <= FILES && files[handle])
        return files[handle];
    errno = EBADF;
    fail();
    return NULL;
}

static int path_of(const char *name, char *path, size_t size)
{
    const char *folder = getenv("SP_DESKTOP_FILES");

    if (name[0] && name[1] == ':')
        name += 2;
    while (*name == '/')
        ++name;
    if (snprintf(path, size, "%s/%s", folder ? folder : ".", name) < (int)size)
        return 1;
    errno = ENAMETOOLONG;
    fail();
    return 0;
}

unsigned char esx_f_open(const char *filename, unsigned char mode)
{
    char path[1024];
    unsigned char h;
    FILE *f, *old;

    for (h = 1; h <= FILES && files[h]; ++h) { }
    if (h > FILES) {
        errno = EMFILE;
        return fail();
    }
    if (!path_of(filename, path, sizeof path))
        return FAILED;
    old = fopen(path, (mode & ESX_MODE_WRITE) ? "r+b" : "rb");
    switch (mode & 0x0C) {
    case ESX_MODE_OPEN_CREAT_TRUNC:
        if (old) fclose(old);
        f = fopen(path, "w+b");
        break;
    case ESX_MODE_OPEN_CREAT_NOEXIST:
        if (old) {
            fclose(old);
            errno = EEXIST;
            return fail();
        }
        f = fopen(path, "w+b");
        break;
    case ESX_MODE_OPEN_CREAT:
        f = old ? old : fopen(path, "w+b");
        break;
    default:
        f = old;
    }
    if (!f)
        return fail();
    files[h] = f;
    return h;
}

unsigned char esx_f_close(unsigned char handle)
{
    FILE *f = file_of(handle);

    if (!f)
        return FAILED;
    files[handle] = NULL;
    return fclose(f) ? fail() : 0;
}

unsigned char esx_f_sync(unsigned char handle)
{
    FILE *f = file_of(handle);

    if (!f)
        return FAILED;
    return fflush(f) ? fail() : 0;
}

uint32_t esx_f_fgetpos(unsigned char handle)
{
    FILE *f = file_of(handle);

    return f ? (uint32_t)ftell(f) : 0xFFFFFFFFu;
}

static uint32_t size_of(FILE *f)
{
    long at = ftell(f), size;

    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, at, SEEK_SET);
    return (uint32_t)size;
}

unsigned char esx_f_fstat(unsigned char handle, struct esx_stat *es)
{
    FILE *f = file_of(handle);

    if (!f)
        return FAILED;
    memset(es, 0, sizeof *es);
    es->drive = '*';
    es->size = size_of(f);
    return 0;
}

unsigned char esx_f_stat(const char *filename, struct esx_stat *es)
{
    unsigned char h = esx_f_open(filename, ESX_MODE_READ), result;

    if (h == FAILED)
        return FAILED;
    result = esx_f_fstat(h, es);
    esx_f_close(h);
    return result;
}

unsigned char esx_f_unlink(const char *filename)
{
    char path[1024];

    if (!path_of(filename, path, sizeof path))
        return FAILED;
    return remove(path) ? fail() : 0;
}

unsigned char esx_f_mkdir(const char *pathname)
{
    char path[1024];

    if (!path_of(pathname, path, sizeof path))
        return FAILED;
#ifdef _WIN32
    return _mkdir(path) ? fail() : 0;
#else
    return mkdir(path, 0777) ? fail() : 0;
#endif
}

uint32_t esx_f_seek(unsigned char handle, uint32_t distance, unsigned char whence)
{
    FILE *f = file_of(handle);
    long to;

    if (!f)
        return 0xFFFFFFFFu;
    to = whence == ESX_SEEK_SET ? (long)distance
         : whence == ESX_SEEK_FWD ? ftell(f) + (long)distance : ftell(f) - (long)distance;
    if (to < 0)
        to = 0;
    return fseek(f, to, SEEK_SET) ? 0xFFFFFFFFu : (uint32_t)to;
}

/* C needs a seek between a read and a write of one file. */
uint16_t esx_f_read(unsigned char handle, void *dst, size_t nbytes)
{
    FILE *f = file_of(handle);

    if (!f)
        return 0;
    fseek(f, 0, SEEK_CUR);
    return (uint16_t)fread(dst, 1, nbytes & 0xFFFF, f);
}

uint16_t esx_f_write(unsigned char handle, const void *src, size_t nbytes)
{
    FILE *f = file_of(handle);

    if (!f)
        return 0;
    fseek(f, 0, SEEK_CUR);
    return (uint16_t)fwrite(src, 1, nbytes & 0xFFFF, f);
}
