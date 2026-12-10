/*
 * The work of sp_nex_map_load and sp_dot_map_load: read the map of card
 * addresses of the file fd into the program's pages. Include
 * file/appended/nex.h or dot.h first.
 */
#include <stdint.h>
#include <errno.h>
#include <arch/zxn.h>
#include <arch/zxn/esxdos.h>

/* The file map is in the program's pages, 8 bytes per entry: the card
 * address of the entry's first sector (4 bytes), then the number of file
 * sectors up to the end of the entry, counted from the start of the file
 * (4 bytes). Entry i is in page pages[i / 1024] at offset (i % 1024) * 8.
 * The pages are mapped at 0xC000 (MMU6) while the map is read, so this code
 * must be linked in main memory. */
#define WIN 0xC000

/* The arguments and results of one DISK_FILEMAP call. */
typedef struct {
    void *buf;          /* +0: room for max entries of 6 bytes, at 0x4000 or above */
    uint16_t max;       /* +2: entries to ask for */
    uint16_t got;       /* +4: entries written */
    uint8_t flags;      /* +6: the card flags */
    uint8_t fd;         /* +7: the file handle */
} appended_filemap_t;

/* With a progress function, each DISK_FILEMAP call asks for at most
 * AD_MAP_STEP entries, so the time of the load is spread over the
 * calls. */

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

static uint8_t appended_map_load(uint8_t fd, const uint8_t *pages, uint8_t n)
{
    struct esx_stat st;
    appended_filemap_t f;
    uint8_t probe[6];
    uint8_t old6, err;
    uint16_t count = 0, room, i;
    uint32_t end = 0, addr, total;
    uint8_t *src, *dst;

    AD_MAP_N = 0;
    if (!fd)
        return AD_NO_HANDLE;
    f.fd = fd;
    errno = 0;
    if (esx_f_fstat(fd, &st))
        return (uint8_t)errno;
    /* DISK_FILEMAP starts at the sector that NextZXOS holds as current: the
     * first sector after a seek to 0 and a read of one byte. */
    esx_f_seek(fd, 0, ESX_SEEK_SET);
    if (errno)
        return (uint8_t)errno;
    if (esx_f_read(fd, probe, 1) != 1)
        return errno ? (uint8_t)errno : AD_MAP_END;
    total = (st.size + 511) >> 9;

    old6 = ZXN_READ_REG(REG_MMU6);
    for (;;) {
        if ((count >> 10) == n) {
            /* Every page is full: one more entry means that the map does
             * not fit. */
            f.buf = probe;
            f.max = 1;
            err = appended_filemap(&f);
            if (!err && f.got)
                err = AD_MAP_FULL;
            break;
        }
        ZXN_WRITE_MMU6(pages[count >> 10]);
        /* The call writes 6-byte entries at the end of the page; they are
         * then spread to 8 bytes each from entry count % 1024 on. Each entry
         * is read before its 8 bytes are written, and those 8 bytes end at
         * or before the next entry still to be read. */
        room = AD_MAP_PER_PAGE - (count & 1023);
        if (AD_MAP_PROGRESS && room > AD_MAP_STEP)
            room = AD_MAP_STEP;
        src = (uint8_t *)(WIN + 8192 - 6 * room);
        f.buf = src;
        f.max = room;
        err = appended_filemap(&f);
        if (err || f.got == 0)
            break;
        AD_MAP_FLAGS = f.flags;
        dst = (uint8_t *)(WIN + 8 * (count & 1023));
        for (i = f.got; i; --i) {
            addr = *(uint32_t *)src;
            end += *(uint16_t *)(src + 4);
            src += 6;
            *(uint32_t *)dst = addr;
            *(uint32_t *)(dst + 4) = end;
            dst += 8;
        }
        count += f.got;
        if (AD_MAP_PROGRESS) {
            /* The caller's MMU6 while it runs; the loop maps the page
             * again. */
            ZXN_WRITE_MMU6(old6);
            AD_MAP_PROGRESS(end, total);
        }
    }
    ZXN_WRITE_MMU6(old6);

    if (err)
        return err;
    if (end < total)
        return AD_MAP_END;
    AD_MAP_PAGES = pages;
    AD_MAP_SIZE = st.size;
    AD_MAP_N = count;
    return 0;
}
