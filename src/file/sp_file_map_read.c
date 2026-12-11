/*
 * The work of sp_file_map_read, which sp_nex_map_read and sp_dot_map_read
 * call too: stream bytes of a file from the SD card, through the file map
 * that sp_file_map_load reads.
 */
#include <stdint.h>
#include <arch/zxn.h>
#include "file/file.h"

/* Must be linked below 0xE000: in main memory, or in a CODE page. It maps
 * the pages of the file map in MMU7, one entry at a time, and puts the old
 * MMU7 back before it reads the card. The entry layout is in
 * sp_file_map_load.c. */
#define MAPWIN 0xE000

/* The card flags and the page set of the map that the read in progress
 * uses. sp_file_map_read sets them; a read runs to its end before the next
 * one starts. */
static uint8_t appended_flags;
static const uint8_t *appended_pages;

/* Streams len bytes (1 or more) into buf from the card, starting skip bytes
 * (0 to 511) into the 512-byte block at card address addr. The bytes must
 * all be in one entry of the file map. DISK_STRMSTART ($86) and
 * DISK_STRMEND ($87) take the card address in IXDE for a NEX and in HLDE for
 * a dot command, so both are set. The API says that on the Next the call
 * returns the data port in C, always 0xEB; C does not hold it in a NEX, so
 * the port is set to 0xEB here. After every 512 bytes the card sends a
 * 2-byte CRC, which is dropped, then 0xFF bytes until the token 0xFE that
 * starts the next block. The block reads use INI, 16 T-states per byte: the
 * fastest the port allows. Returns 0, SP_FILE_MAP_TOKEN, or the esxDOS error
 * code of a failed call. */
static uint8_t appended_stream(uint32_t addr, uint16_t skip, uint8_t *buf, uint16_t len) __naked __preserves_regs(iyl,iyh) __z88dk_callee
{
    (void)addr;
    (void)skip;
    (void)buf;
    (void)len;
__asm
    pop hl                      ; hl = the return address
    pop de                      ; de = addr, low word
    pop bc                      ; bc = addr, high word
    push ix
    push iy
    push hl                     ; stack: return address, iy, ix, skip, buf, len
    push bc
    pop ix                      ; ixde = addr, for a NEX
    ld h,b
    ld l,c                      ; hlde = addr, for a dot command
    ld a,(_appended_flags)
    and a,#0x7F                 ; bit 7 clear: the call waits for the first token
    rst __ESX_RST_SYS
    defb __ESX_DISK_STRMSTART
    jp c,appended_stream_done   ; a = the error code; no stream to end
    ld c,#__IO_SPI_DATA         ; the data port of the SD card on the Next
    ld iy,#6
    add iy,sp                   ; iy+0 skip, iy+2 buf, iy+4 len

    ld e,(iy+0)
    ld d,(iy+1)                 ; de = skip
    ld hl,#512
    or a,a
    sbc hl,de
    ld (iy+0),l
    ld (iy+1),h                 ; iy+0 now holds the bytes left in the block
    ld a,d
    or a,e
    jr z,appended_stream_data
appended_stream_skip:
    in a,(c)                    ; a byte before the start: dropped
    dec de
    ld a,d
    or a,e
    jr nz,appended_stream_skip

appended_stream_data:
    ld l,(iy+2)
    ld h,(iy+3)                 ; hl = buf
appended_stream_block:
    ld e,(iy+4)
    ld d,(iy+5)                 ; de = len
    ld a,(iy+0)
    sub a,e
    ld a,(iy+1)
    sbc a,d
    jr nc,appended_stream_n     ; len fits in the block: n = len
    ld e,(iy+0)
    ld d,(iy+1)                 ; n = the bytes left in the block
appended_stream_n:
    ld a,(iy+4)
    sub a,e
    ld (iy+4),a
    ld a,(iy+5)
    sbc a,d
    ld (iy+5),a                 ; len = len - n
    ld a,(iy+0)
    sub a,e
    ld (iy+0),a
    ld a,(iy+1)
    sbc a,d
    ld (iy+1),a                 ; left = left - n
    ld a,e
    and a,#15
    ld ixl,a                    ; ixl = n mod 16
    srl d
    rr e
    srl d
    rr e
    srl d
    rr e
    srl d
    rr e                        ; e = n / 16, at most 32
    ld a,e
    or a,a
    jr z,appended_stream_rest
appended_stream_16:
    ini
    ini
    ini
    ini
    ini
    ini
    ini
    ini
    ini
    ini
    ini
    ini
    ini
    ini
    ini
    ini
    dec e
    jr nz,appended_stream_16
appended_stream_rest:
    ld a,ixl
    or a,a
    jr z,appended_stream_more
    ld b,a
    inir
appended_stream_more:
    ld a,(iy+4)
    or a,(iy+5)
    jr z,appended_stream_end    ; len is 0: the read is complete
    ; the block is complete, and its CRC follows. The port takes 16 T-states
    ; a byte: a read sooner after the one before gives that byte again.
    in a,(c)
    nop
    in a,(c)
    nop
appended_stream_token:
    in a,(c)
    cp a,#0xFF
    jr z,appended_stream_token  ; 0xFF: the next block is not ready
    cp a,#0xFE
    jr nz,appended_stream_bad
    ld (iy+0),#0
    ld (iy+1),#2                ; left = 512
    jp appended_stream_block

appended_stream_bad:
    ld a,(_appended_flags)
    rst __ESX_RST_SYS
    defb __ESX_DISK_STRMEND
    ld a,#0xF4                  ; the bad-token result, 0xF4 in both builds
    jr appended_stream_done
appended_stream_end:
    ld a,(_appended_flags)
    rst __ESX_RST_SYS
    defb __ESX_DISK_STRMEND
    jr c,appended_stream_done   ; a = the error code
    xor a,a
appended_stream_done:
    ld l,a
    pop de                      ; de = the return address
    pop iy
    pop ix
    pop bc
    pop bc
    pop bc                      ; callee: the arguments are gone
    push de
    ret
__endasm;
}

/* The same helper in C, for reading. It is not compiled.
 * esx_disk_stream_start and esx_disk_stream_end return 0 with errno set when
 * the call fails, and nonzero when it works. Both pass the card flags from
 * __esx_stream_card_flags, which their header does not declare.

extern uint8_t _esx_stream_card_flags;  // __esx_stream_card_flags in z88dk

static uint8_t appended_stream(uint32_t addr, uint16_t skip, uint8_t *buf, uint16_t len) __z88dk_callee
{
    struct esx_filemap_entry e;
    uint16_t left = 512 - skip;
    uint8_t t;

    e.address = addr;
    e.sectors = 0;                  // not used on the Next
    _esx_stream_card_flags = appended_flags & 0x7F;  // bit 7 clear: wait for the first token
    errno = 0;
    if (!esx_disk_stream_start(&e))
        return (uint8_t)errno;
    while (skip--)
        z80_inp(__IO_SPI_DATA);
    for (;;) {
        for (; left && len; --left, --len)
            *buf++ = z80_inp(__IO_SPI_DATA);
        if (!len)
            break;
        z80_inp(__IO_SPI_DATA);              // the CRC
        z80_inp(__IO_SPI_DATA);
        while ((t = z80_inp(__IO_SPI_DATA)) == 0xFF)
            ;
        if (t != 0xFE) {
            esx_disk_stream_end();
            return SP_FILE_MAP_TOKEN;
        }
        left = 512;
    }
    errno = 0;
    esx_disk_stream_end();
    return (uint8_t)errno;
}
 */

/* Copies entry i of the page set to e: e[0] the card address, e[1] the
 * file sectors up to the end of the entry. e must be below 0xE000. */
static void appended_map_entry(uint16_t i, uint32_t *e)
{
    uint8_t old7 = ZXN_READ_REG(REG_MMU7);
    const uint32_t *p = (const uint32_t *)(MAPWIN + ((i & 1023) << 3));

    ZXN_WRITE_MMU7(appended_pages[i >> 10]);
    e[0] = p[0];
    e[1] = p[1];
    ZXN_WRITE_MMU7(old7);
}

uint8_t sp_file_map_read(const sp_file_map_t *map, uint32_t pos, void *buf, uint16_t size)
{
    uint32_t e[2], sec, start, avail, addr;
    uint16_t lo, hi, mid, first, skip, n;
    uint8_t *p = buf;
    uint8_t err;

    if (map->n == 0)
        return SP_FILE_MAP_END;
    if (pos + size < pos || pos + size > map->size)
        return SP_FILE_MAP_END;
    appended_flags = map->flags;
    appended_pages = map->pages;
    first = map->first;
    while (size) {
        /* The entry that holds file sector sec: the first one that ends
         * after it. lo and hi are entries of the page set. */
        sec = pos >> 9;
        lo = first;
        hi = first + map->n - 1;
        while (lo < hi) {
            mid = (lo + hi) >> 1;
            appended_map_entry(mid, e);
            if (e[1] > sec)
                hi = mid;
            else
                lo = mid + 1;
        }
        start = 0;
        if (lo != first) {
            appended_map_entry(lo - 1, e);
            start = e[1];
        }
        appended_map_entry(lo, e);
        /* Card addresses count bytes (flags bit 1 clear) or 512-byte
         * blocks (bit 1 set). */
        addr = e[0] + ((appended_flags & 2) ? sec - start : (sec - start) << 9);
        skip = (uint16_t)pos & 511;
        /* The read stops at the end of the entry and goes on at the next. */
        avail = ((e[1] - sec) << 9) - skip;
        n = (avail < size) ? (uint16_t)avail : size;
        err = appended_stream(addr, skip, p, n);
        if (err)
            return err;
        p += n;
        pos += n;
        size -= n;
    }
    return 0;
}
