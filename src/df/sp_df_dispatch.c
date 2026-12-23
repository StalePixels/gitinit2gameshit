#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <arch/zxn.h>
#include <compress/zx7.h>
#include "file/file.h"
#include "mem/mem.h"
#include "df/df.h"

/* The reader. Link it in an 8K CODE page: sp_df_call runs it at
 * 0xC000-0xDFFF with the ROM in MMU0 and MMU1. The request is sp_df_req,
 * in main memory.
 *
 * While it runs:
 *   MMU2 holds the stage page at 0x4000: the 16-byte directory entries
 *        on their way to the DIR pages, a packed entry while it is
 *        unpacked, each piece of a raw entry on its way to a bank, and
 *        in its last 1K, a block on its way to the CACHE page.
 *   MMU7 holds one of the reader's pages at 0xE000, as the work needs it:
 *        a DIR page, the POOL page, the CHUNK page or the CACHE page.
 *   MMU0 and MMU1 hold the target bank while an entry is copied or unpacked
 *        into a bank, and the ROM again before the next file call.
 * MMU2 and MMU7 are put back before it returns.
 *
 * A DIR entry is 8 bytes: kind in bits 0-1 and the flags in bits 2-4 of
 * byte 0, the entry offset in bytes 1-3, then a 16-bit field (a text
 * table's or a record table's record count, a blob's unpacked size), then
 * the stored size. A raw record table's record size is its stored size
 * divided by its count. DIR page k holds entries 1024k to
 * 1024k + 1023.
 *
 * The POOL page holds 4096 words: the record offsets of the plain text
 * tables read last, so a record is one seek and one read, and the two
 * lists of the packed tables read last. A table's words go in the first
 * time one of its records is read. When a table does not fit in what is
 * left, or POOL_SLOTS tables are there, the pool starts again empty. A
 * plain table with more than 4095 records reads its two offsets from the
 * file each time.
 *
 * Each part of a split text table is an entry of its own. A packed part
 * keeps its records in zx7 chunks of up to CHUNK_SIZE bytes unpacked. The
 * CHUNK page holds two unpacked chunks, at 0xE000 and 0xF000; a chunk that
 * is not there replaces the one used less recently.
 *
 * A NextZXOS seek costs more the further into the file it goes, so a read
 * of up to CACHE_BLOCK bytes goes through the CACHE page when there is one:
 * eight blocks of 1K, each the 1K of the file from an offset that is a
 * multiple of 1K. A block that is not there is read in place of the one
 * used least recently: one seek and one read of 1K. Larger reads go to the
 * file. */

#define STAGE      SP_PTR(0x4000)
#define STAGE_SIZE 8192
#define WIN        SP_PTR(0xE000)
#define POOL_WORDS 4096
#define POOL_SLOTS 64
#define CHUNK_SIZE 4096
#define NO_ID      0xFFFF
#define DIR_PER_PAGE 1024
#define FILE_DIR_SIZE 16
#define HDR_SIZE   16
#define VERSION    1
#define CACHE_BLOCK 1024
#define CACHE_SLOTS 8
#define CACHE_LAND (STAGE + STAGE_SIZE - CACHE_BLOCK)

/* In a desktop build a buffer is a pointer of the computer: nothing is past
 * its end at 0xC000, and sp_df_load_far has made buf the place in the bank. */
#ifdef SP_DESKTOP
#define REC_PAST_END(size) 0
typedef uint8_t *far_t;
#define FAR_START  ((uint8_t *)sp_df_req.buf)
#else
#define REC_PAST_END(size) ((size) > 0xC000 - (uint16_t)sp_df_req.buf)
typedef uint16_t far_t;
#define FAR_START  ((uint16_t)sp_df_req.buf - 0xC000)
#endif

/* The program's file and its appended data: the sp_nex_ functions and
 * state in a NEX, the sp_dot_ ones in a dot command. */
#ifdef dotn
#define DATA_OPEN        sp_dot_data_open
#define DATA_SEEK        sp_dot_data_seek
#define DATA_READ        sp_dot_data_read
#define DATA_POS         sp_dot_pos
#define DATA_POS_UNKNOWN SP_DOT_POS_UNKNOWN
#else
#define DATA_OPEN        sp_nex_data_open
#define DATA_SEEK        sp_nex_data_seek
#define DATA_READ        sp_nex_data_read
#define DATA_POS         sp_nex_pos
#define DATA_POS_UNKNOWN SP_NEX_POS_UNKNOWN
#endif

static uint16_t entries;

/* The entry that entry_get read last. */
static uint8_t e_kind, e_flags;
static uint32_t e_off;
static uint16_t e_aux, e_stored;

static uint16_t pool_id[POOL_SLOTS];
static uint16_t pool_at[POOL_SLOTS];
static uint16_t pool_len[POOL_SLOTS];
static uint8_t pool_n;
static uint16_t pool_used;
static uint16_t pool_cur;   /* the words that pool_words found */

/* The chunks in the CHUNK page: entry id and chunk number of each slot,
 * and the slot used last. */
static uint16_t c_id[2], c_no[2];
static uint8_t c_last;

/* The blocks in the CACHE page: block number (file offset / 1K) of each
 * slot, the bytes that it holds, and when it was used last. */
static uint16_t k_blk[CACHE_SLOTS], k_len[CACHE_SLOTS];
static uint8_t k_used[CACHE_SLOTS], k_clock;

/* Block blk in a slot of the CACHE page. Returns the slot, with the CACHE
 * page in MMU7, or CACHE_SLOTS on a read failure. A block is read into the
 * last 1K of the stage first; a caller's buffer in the stage is below it. */
static uint8_t cache_get(uint16_t blk)
{
    uint8_t s, old = 0;
    uint16_t n;

    for (s = 0; s < CACHE_SLOTS; ++s) {
        if (k_blk[s] == blk)
            goto found;
        if ((uint8_t)(k_clock - k_used[s]) > (uint8_t)(k_clock - k_used[old]))
            old = s;
    }
    s = old;
    k_blk[s] = NO_ID;
    if (DATA_SEEK((uint32_t)blk << 10))
        return CACHE_SLOTS;
    n = DATA_READ(CACHE_LAND, CACHE_BLOCK);
    if (errno)
        return CACHE_SLOTS;
    ZXN_WRITE_MMU7(sp_df_req.cfg.cache_page);
    memcpy(WIN + (uint16_t)s * CACHE_BLOCK, CACHE_LAND, n);
    k_blk[s] = blk;
    k_len[s] = n;
found:
    k_used[s] = ++k_clock;
    ZXN_WRITE_MMU7(sp_df_req.cfg.cache_page);
    return s;
}

static uint8_t seek_read(uint32_t pos, void *buf, uint16_t n)
{
    uint8_t *d = buf;
    uint16_t at, k;
    uint8_t s;

    pos += e_off;
    if (!sp_df_req.cfg.cache_page || n > CACHE_BLOCK) {
        if (DATA_SEEK(pos))
            return 1;
        return DATA_READ(buf, n) != n;
    }
    while (n) {
        s = cache_get((uint16_t)(pos >> 10));
        if (s == CACHE_SLOTS)
            return 1;
        at = (uint16_t)pos & (CACHE_BLOCK - 1);
        k = CACHE_BLOCK - at;
        if (k > n)
            k = n;
        if (at + k > k_len[s])
            return 1;
        memcpy(d, WIN + (uint16_t)s * CACHE_BLOCK + at, k);
        d += k;
        pos += k;
        n -= k;
    }
    return 0;
}

/* Reads directory entry id into the e_ variables. Returns 0 when id is not
 * an entry. */
static uint8_t entry_get(uint16_t id)
{
    const uint8_t *d;

    if (id >= entries)
        return 0;
    ZXN_WRITE_MMU7(sp_df_req.cfg.dir_page + (uint8_t)(id >> 10));
    d = WIN + (id & (DIR_PER_PAGE - 1)) * 8;
    e_kind = d[0] & 3;
    e_flags = d[0] >> 2;
    e_off = d[1] | ((uint32_t)d[2] << 8) | ((uint32_t)d[3] << 16);
    e_aux = d[4] | (d[5] << 8);
    e_stored = d[6] | (d[7] << 8);
    return 1;
}

/* find: 1 to find the data with DATA_OPEN, 0 when sp_df_open_at has set
 * the base already. */
static uint8_t open_all(uint8_t find)
{
    uint8_t err;
    uint16_t i, n, k;
    uint32_t dir_off;
    const uint8_t *s;
    uint8_t *d;

    entries = 0;
    pool_n = 0;
    pool_used = 0;
    c_id[0] = NO_ID;
    c_id[1] = NO_ID;
    for (k = 0; k < CACHE_SLOTS; ++k)
        k_blk[k] = NO_ID;
    if (find) {
        err = DATA_OPEN();
        if (err)
            return err;
    } else {
#ifndef dotn
        if (!sp_nex_fd)
            return SP_NEX_NO_HANDLE;
#endif
        DATA_POS = DATA_POS_UNKNOWN;
    }
    errno = 0;
    e_off = 0;
    if (seek_read(0, STAGE, HDR_SIZE))
        return errno ? (uint8_t)errno : SP_DF_E_BAD;
    if (memcmp(STAGE, "SPDF", 4) || STAGE[4] != VERSION)
        return SP_DF_E_BAD;
    n = STAGE[6] | (STAGE[7] << 8);
    dir_off = *(uint32_t *)(STAGE + 8);
    /* Compare pages, not entries: 64 pages hold 65,536 entries, past 16 bits. */
    if (n && (n - 1) / DIR_PER_PAGE >= sp_df_req.cfg.dir_pages)
        return SP_DF_E_BAD;
    /* The file's 16-byte entries, 512 at a time through the stage. */
    for (i = 0; i < n; i += k) {
        k = n - i;
        if (k > STAGE_SIZE / FILE_DIR_SIZE)
            k = STAGE_SIZE / FILE_DIR_SIZE;
        if (seek_read(dir_off + (uint32_t)i * FILE_DIR_SIZE, STAGE, k * FILE_DIR_SIZE))
            return errno ? (uint8_t)errno : SP_DF_E_BAD;
        for (s = STAGE; s < STAGE + k * FILE_DIR_SIZE; s += FILE_DIR_SIZE) {
            uint16_t id = i + (uint16_t)((s - STAGE) / FILE_DIR_SIZE);
            /* offset below 2^24, stored and unpacked sizes below 2^16 */
            if (s[7] || s[10] || s[11] || s[14] || s[15])
                return SP_DF_E_BAD;
            ZXN_WRITE_MMU7(sp_df_req.cfg.dir_page + (uint8_t)(id >> 10));
            d = WIN + (id & (DIR_PER_PAGE - 1)) * 8;
            d[0] = (s[0] & 3) | ((s[1] & 7) << 2);
            d[1] = s[4];
            d[2] = s[5];
            d[3] = s[6];
            if (s[0] == SP_DF_KIND_BLOB) {
                d[4] = s[12];
                d[5] = s[13];
            } else {
                d[4] = s[2];
                d[5] = s[3];
            }
            d[6] = s[8];
            d[7] = s[9];
        }
    }
    entries = n;
    return 0;
}

/* The pool words of the current text table entry, id: for a plain table
 * its record offsets, for a packed one its first-record list, then its
 * chunk offset list. They are read the first time. Returns them, with the
 * POOL page in MMU7 and their count in pool_cur, or 0 on a read failure or
 * when they do not fit the pool. */
static const uint16_t *pool_words(uint16_t id)
{
    uint16_t n, pos = 4;
    uint8_t i;

    for (i = 0; i < pool_n; ++i)
        if (pool_id[i] == id)
            goto found;
    if (e_flags & SP_DF_FLAG_ZX7) {
        if (seek_read(4, &n, 2))
            return 0;
        n = 2 * (n + 1);
        pos = 6;
    } else
        n = e_aux + 1;
    if (n > POOL_WORDS)
        return 0;
    if (pool_n == POOL_SLOTS || n > POOL_WORDS - pool_used) {
        pool_n = 0;
        pool_used = 0;
        i = 0;
    }
    if (seek_read(pos, STAGE, n * 2))
        return 0;
    ZXN_WRITE_MMU7(sp_df_req.cfg.pool_page);
    memcpy(WIN + pool_used * 2, STAGE, n * 2);
    pool_id[i] = id;
    pool_at[i] = pool_used;
    pool_len[i] = n;
    pool_used += n;
    ++pool_n;
found:
    ZXN_WRITE_MMU7(sp_df_req.cfg.pool_page);
    pool_cur = pool_len[i];
    return (const uint16_t *)WIN + pool_at[i];
}

/* The two record offsets of record index of the current plain text table
 * (entry id), into o. Returns 1 on a read failure. */
static uint8_t offsets_get(uint16_t id, uint16_t index, uint16_t *o)
{
    const uint16_t *p;

    if (e_aux >= POOL_WORDS)
        return seek_read(4 + (uint32_t)index * 2, o, 4);
    p = pool_words(id);
    if (!p)
        return 1;
    o[0] = p[index];
    o[1] = p[index + 1];
    return 0;
}

/* Record index of the current packed text table (entry id): finds its chunk
 * by a binary search of the first-record list, unpacks the chunk into the
 * CHUNK page unless it is there, and puts the record's two offsets from the
 * chunk start in o. Returns the chunk, with the CHUNK page in MMU7, or 0. */
static const uint8_t *chunk_get(uint16_t id, uint16_t index, uint16_t *o)
{
    const uint16_t *p;
    uint16_t lo, hi, mid, at, end;
    uint8_t s;

    if (!sp_df_req.cfg.chunk_page || !(p = pool_words(id)))
        return 0;
    /* p[0] is 0 and p[C] the record count, so p[lo] <= index < p[hi]. */
    lo = 0;
    hi = pool_cur / 2 - 1;
    while (hi - lo > 1) {
        mid = (lo + hi) / 2;
        if (p[mid] <= index)
            lo = mid;
        else
            hi = mid;
    }
    index -= p[lo];
    at = p[pool_cur / 2 + lo];
    end = p[pool_cur / 2 + lo + 1];
    for (s = 0; s < 2; ++s)
        if (c_id[s] == id && c_no[s] == lo)
            break;
    if (s == 2) {
        s = c_last ^ 1;
        if (end - at > STAGE_SIZE || seek_read(at, STAGE, end - at))
            return 0;
        ZXN_WRITE_MMU7(sp_df_req.cfg.chunk_page);
        dzx7_standard(STAGE, WIN + s * CHUNK_SIZE);
        c_id[s] = id;
        c_no[s] = lo;
    }
    c_last = s;
    ZXN_WRITE_MMU7(sp_df_req.cfg.chunk_page);
    p = (const uint16_t *)(WIN + s * CHUNK_SIZE);
    o[0] = p[index];
    o[1] = p[index + 1];
    return (const uint8_t *)p;
}

/* Record sp_df_req.index of text table sp_df_req.id. An index past the
 * records of a part that goes on is read from the next parts. */
static uint16_t text_get(void)
{
    uint16_t o[2], len;
    uint16_t id = sp_df_req.id, index = sp_df_req.index;
    const uint8_t *chunk = 0;
    char *buf = sp_df_req.buf;

    for (;;) {
        if (!entry_get(id) || e_kind != SP_DF_KIND_TEXT)
            return SP_DF_ERR;
        if (index < e_aux)
            break;
        if (!(e_flags & SP_DF_FLAG_MORE))
            return SP_DF_ERR;
        index -= e_aux;
        ++id;
    }
    if (e_flags & SP_DF_FLAG_ZX7) {
        if (!(chunk = chunk_get(id, index, o)))
            return SP_DF_ERR;
    } else if (offsets_get(id, index, o))
        return SP_DF_ERR;
    len = o[1] - o[0];
    if (len >= sp_df_req.size)
        return SP_DF_ERR;
    if (chunk)
        memcpy(buf, chunk + o[0], len);
    else if (len && seek_read(o[0], buf, len))
        return SP_DF_ERR;
    buf[len] = 0;
    return len;
}

/* The stored bytes of the current packed entry, into the stage. */
static uint8_t stage_load(void)
{
    if (e_stored > STAGE_SIZE)
        return 1;
    return seek_read(0, STAGE, e_stored);
}

/* Where the zx7 stream of the current packed entry starts in the stage. */
static const uint8_t *z_src;

/* The unpacked size of entry sp_df_req.id, a blob or a record table, or
 * SP_DF_ERR. A packed entry is read into the stage first. A packed record
 * table starts with its unpacked size in 2 bytes, then the stream. */
static uint16_t load_size(void)
{
    if (!entry_get(sp_df_req.id))
        return SP_DF_ERR;
    z_src = STAGE;
    if (e_kind == SP_DF_KIND_REC) {
        if (!(e_flags & SP_DF_FLAG_ZX7))
            return e_stored;
        if (stage_load())
            return SP_DF_ERR;
        z_src = STAGE + 2;
        return *(uint16_t *)STAGE;
    }
    if (e_kind != SP_DF_KIND_BLOB || ((e_flags & SP_DF_FLAG_ZX7) && stage_load()))
        return SP_DF_ERR;
    return e_aux;
}

static uint16_t load_buf(void)
{
    uint16_t n = load_size();

    if (n > sp_df_req.size)
        return SP_DF_ERR;
    if (e_flags & SP_DF_FLAG_ZX7)
        dzx7_standard(z_src, sp_df_req.buf);
    else if (seek_read(0, sp_df_req.buf, n))
        return SP_DF_ERR;
    return n;
}

/* Record index of a raw record table: one seek and one read. */
static uint16_t rec_get(void)
{
    uint16_t size;

    if (!entry_get(sp_df_req.id) || e_kind != SP_DF_KIND_REC
        || (e_flags & SP_DF_FLAG_ZX7) || sp_df_req.index >= e_aux)
        return SP_DF_ERR;
    size = e_stored / e_aux;
    if (REC_PAST_END(size)
        || seek_read((uint32_t)sp_df_req.index * size, sp_df_req.buf, size))
        return SP_DF_ERR;
    return size;
}

/* A blob or record table into the 16K bank whose first page is sp_df_req.page, at the
 * address sp_df_req.buf has when the bank is at 0xC000. The bank is
 * mapped in MMU0 and MMU1 only to copy or unpack into it; the ROM is back
 * before each file call. */
static uint16_t load_far(void)
{
    far_t at = FAR_START;
    uint16_t done, n, size = load_size();

    if (size > sp_df_req.size)
        return 1;
    if (e_flags & SP_DF_FLAG_ZX7) {
        ZXN_WRITE_MMU0(sp_df_req.page);
        ZXN_WRITE_MMU1(sp_df_req.page + 1);
        dzx7_standard(z_src, (void *)at);
        ZXN_WRITE_MMU0(0xFF);
        ZXN_WRITE_MMU1(0xFF);
        return 0;
    }
    if (DATA_SEEK(e_off))
        return 1;
    for (done = 0; done < size; done += n) {
        n = size - done;
        if (n > STAGE_SIZE)
            n = STAGE_SIZE;
        if (DATA_READ(STAGE, n) != n)
            return 1;
        ZXN_WRITE_MMU0(sp_df_req.page);
        ZXN_WRITE_MMU1(sp_df_req.page + 1);
        memcpy((void *)(at + done), STAGE, n);
        ZXN_WRITE_MMU0(0xFF);
        ZXN_WRITE_MMU1(0xFF);
    }
    return 0;
}

/* The record count of a text table, all its parts, or of a record table. */
static uint16_t count_get(void)
{
    uint16_t id = sp_df_req.id, n = 0;

    if (!entry_get(id) || (e_kind != SP_DF_KIND_TEXT && e_kind != SP_DF_KIND_REC))
        return 0;
    for (;;) {
        n += e_aux;
        if (e_kind != SP_DF_KIND_TEXT || !(e_flags & SP_DF_FLAG_MORE) || !entry_get(++id))
            return n;
    }
}

void *sp_df_dispatch(void)
{
    uint8_t mmu2 = ZXN_READ_REG(REG_MMU2);
    uint8_t mmu7 = ZXN_READ_REG(REG_MMU7);
    uint16_t r = SP_DF_ERR;

    ZXN_WRITE_MMU2(sp_df_req.cfg.stage_page);
    switch (sp_df_req.op) {
    case SP_DF_OP_OPEN:
    case SP_DF_OP_OPEN_AT:
        r = open_all(sp_df_req.op == SP_DF_OP_OPEN);
        sp_df_req.ready = r == 0;
        break;
    case SP_DF_OP_COUNT:
        r = count_get();
        break;
    case SP_DF_OP_TEXT:
        r = text_get();
        break;
    case SP_DF_OP_LOAD:
        r = load_buf();
        break;
    case SP_DF_OP_FAR:
        r = load_far();
        break;
    case SP_DF_OP_REC:
        r = rec_get();
        break;
    }
    ZXN_WRITE_MMU7(mmu7);
    ZXN_WRITE_MMU2(mmu2);
    sp_df_req.result = r;
    return 0;
}
