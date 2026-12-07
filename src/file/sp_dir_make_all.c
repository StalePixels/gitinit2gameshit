#include <errno.h>
#include <arch/zxn/esxdos.h>
#include "file/file.h"

uint8_t sp_dir_make_all(char *path)
{
    char *at = path;
    char *level;
    char kept;

    if (at[0] && at[1] == ':') at += 2;
    if (*at == '/') at++;

    /* NextZXOS refuses a path with an empty level, so each run of '/' after
       the start is cut to one '/', in place. */
    {
        char *from = at;
        char *to = at;
        while (*from) {
            if (*from == '/' && (to == at || to[-1] == '/')) {
                from++;
                continue;
            }
            *to++ = *from++;
        }
        *to = 0;
    }

    for (;;) {
        level = at;
        while (*at && *at != '/') at++;
        kept = *at;

        if (at != level) {
            *at = 0;
            errno = 0;
            esx_f_mkdir(path);
            *at = kept;
            if (errno && errno != ESX_EEXIST) return (uint8_t)errno;
        }

        if (!kept) return 0;
        at++;
    }
}
