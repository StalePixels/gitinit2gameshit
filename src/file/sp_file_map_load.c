#include <stdint.h>
#include <errno.h>
#include <arch/zxn.h>
#include <arch/zxn/esxdos.h>
#include "file/file.h"

/* The work of sp_file_map_load, which sp_nex_map_load and sp_dot_map_load
 * call too.
 *
 * The file map is in the program's pages, 8 bytes per entry: the card
 * address of the entry's first sector (4 bytes), then the number of file
 * sectors up to the end of the entry, counted from the start of the file
 * (4 bytes). Entry i of the page set is in page pages[i / 1024] at offset
 * (i % 1024) * 8. A map takes entries first to first + n - 1, so several
 * maps can share one page set. The pages are mapped at 0xC000 (MMU6) while
 * the map is read, so this code must be linked in main memory. */
#define WIN 0xC000

/* The arguments and results of one DISK_FILEMAP call. */
typedef struct {
    void *buf;          /* +0: room for max entries of 6 bytes, at 0x4000 or above */
    uint16_t max;       /* +2: entries to ask for */
    uint16_t got;       /* +4: entries written */
    uint8_t flags;      /* +6: the card flags */
    uint8_t fd;         /* +7: the file handle */
} appended_filemap_t;

/* Calls DISK_FILEMAP ($85) for the file f->fd. Returns 0, or the esxDOS error
 * code. The buffer goes in IX for a NEX and in HL for a dot command, so both
 * are set. IX and IY are kept round the call. */
static uint8_t appended_filemap(appended_filemap_t *f) __naked __preserves_regs(iyl,iyh) __z88dk_fastcall
{
    (void)f;
__asm
    push ix
    push iy
    push hl                     ; f
    ld e,(hl)
    inc hl
    ld d,(hl)                   ; de = buf
    inc hl
    ld c,(hl)
    inc hl
    ld b,(hl)                   ; bc = max
    inc hl
    inc hl
    inc hl
    inc hl
    ld a,(hl)                   ; a = fd
    push bc
    push de
    pop ix                      ; ix = buf, for a NEX
    ex de,hl                    ; hl = buf, for a dot command
    ld e,c
    ld d,b                      ; de = max
    rst __ESX_RST_SYS
    defb __ESX_DISK_FILEMAP
    pop bc                      ; bc = max
    pop hl                      ; hl = f
    jr c,appended_filemap_done  ; carry: a = the error code
    inc hl
    inc hl
    inc hl
    inc hl                      ; hl = f + 4, got
    push af                     ; a = the card flags
    ld a,c
    sub a,e
    ld (hl),a
    inc hl
    ld a,b
    sbc a,d
    ld (hl),a                   ; got = max - the entries not used
    inc hl
    pop af
    ld (hl),a                   ; flags
    xor a,a
appended_filemap_done:
    ld l,a
    pop iy
    pop ix
    ret
__endasm;
}

/* The same helper in C, with z88dk calls, for reading. It is not compiled.
 * esx_disk_filemap returns the number of entries it wrote, or 0 with errno
 * set. It asks for 255 entries at most, so it can write fewer than max; the
 * caller reads the rest with the next call. It keeps the card flags in
 * __esx_stream_card_flags, which its header does not declare.

extern uint8_t _esx_stream_card_flags;  // __esx_stream_card_flags in z88dk

static uint8_t appended_filemap(appended_filemap_t *f) __z88dk_fastcall
{
    struct esx_filemap fm;

    fm.mapsz = f->max > 255 ? 255 : (uint8_t)f->max;
    fm.map = f->buf;
    errno = 0;
    f->got = esx_disk_filemap(f->fd, &fm);
    if (errno)
        return (uint8_t)errno;
    f->flags = _esx_stream_card_flags;
    return 0;
}
 */

uint8_t sp_file_map_load(sp_file_map_t *map, uint8_t handle, const uint8_t *pages, uint8_t n, uint16_t first)
{
    struct esx_stat st;
    appended_filemap_t f;
    uint8_t probe[6];
    uint8_t old6, err;
    uint16_t g = first, room, i;
    uint32_t end = 0, addr, total;
    uint8_t *src, *dst;
    void (*progress)(uint32_t done, uint32_t total) = map->progress;

    map->n = 0;
    f.fd = handle;
    errno = 0;
    if (esx_f_fstat(handle, &st))
        return (uint8_t)errno;
    /* DISK_FILEMAP starts at the sector that NextZXOS holds as current: the
     * first sector after a seek to 0 and a read of one byte. */
    esx_f_seek(handle, 0, ESX_SEEK_SET);
    if (errno)
        return (uint8_t)errno;
    if (esx_f_read(handle, probe, 1) != 1)
        return errno ? (uint8_t)errno : SP_FILE_MAP_END;
    total = (st.size + 511) >> 9;

    /* g is the entry of the page set that the next DISK_FILEMAP entry goes
     * to. With a progress function, each call asks for at most
     * SP_FILE_MAP_STEP entries, so the time of the load is spread over the
     * calls. */
    old6 = ZXN_READ_REG(REG_MMU6);
    for (;;) {
        if ((g >> 10) >= n) {
            /* Every page is full: one more entry means that the map does
             * not fit. */
            f.buf = probe;
            f.max = 1;
            err = appended_filemap(&f);
            if (!err && f.got)
                err = SP_FILE_MAP_FULL;
            break;
        }
        ZXN_WRITE_MMU6(pages[g >> 10]);
        /* The call writes 6-byte entries at the end of the page; they are
         * then spread to 8 bytes each from entry g % 1024 on. Each entry is
         * read before its 8 bytes are written, and those 8 bytes end at or
         * before the next entry still to be read. */
        room = SP_FILE_MAP_PER_PAGE - (g & 1023);
        if (progress && room > SP_FILE_MAP_STEP)
            room = SP_FILE_MAP_STEP;
        src = (uint8_t *)(WIN + 8192 - 6 * room);
        f.buf = src;
        f.max = room;
        err = appended_filemap(&f);
        if (err || f.got == 0)
            break;
        dst = (uint8_t *)(WIN + 8 * (g & 1023));
        for (i = f.got; i; --i) {
            addr = *(uint32_t *)src;
            end += *(uint16_t *)(src + 4);
            src += 6;
            *(uint32_t *)dst = addr;
            *(uint32_t *)(dst + 4) = end;
            dst += 8;
        }
        g += f.got;
        if (progress) {
            /* The caller's MMU6 while it runs; the loop maps the page
             * again. */
            ZXN_WRITE_MMU6(old6);
            progress(end, total);
        }
    }
    ZXN_WRITE_MMU6(old6);

    if (err)
        return err;
    if (end < total)
        return SP_FILE_MAP_END;
    /* f.flags: the card flags of the last call that worked. */
    map->pages = pages;
    map->first = first;
    map->size = st.size;
    map->flags = f.flags;
    map->n = g - first;
    return 0;
}
