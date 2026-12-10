/*
 * df: a data file appended to the program's NEX or dot command, read at
 * run time.
 *
 * tools/sp_df.py builds the data file and its C header from a data folder;
 * sp.py nex append puts it on the end of a NEX, and sp.py dotn append on
 * the end of a dot command. The data file is a container of numbered
 * entries: text tables, read one record at a time; blobs, read whole; and
 * record tables of fixed-size records, read one record at a time or whole.
 * docs/df.md has the file format. The reader reads the data with the
 * sp_nex_data functions in a NEX and the sp_dot_data functions in a dot
 * command (file/file.h).
 *
 * The reader is sp_df_dispatch, in an 8K CODE page that the program
 * chooses. The functions here are small and run in main memory: each one
 * fills sp_df_req and calls the reader through sp_df_call. The reader keeps
 * the directory, the record offsets of the text tables used last and the
 * last two unpacked chunks of packed text tables in 8K RAM pages of its
 * own, so a record costs one seek and one read, or none.
 *
 * During a call:
 *   MMU0, MMU1  the ROM, for the NextZXOS file calls. sp_df_call saves what
 *               they held and puts it back, so a program may call with
 *               other pages mapped there.
 *   MMU2        the stage page (0x4000-0x5FFF). It is put back before the
 *               call returns.
 *   MMU6        the reader's CODE page (sp_far8).
 *   MMU7        the reader's own pages, one at a time: DIR, POOL or
 *               CHUNK. It is put back before the call returns.
 * So every buffer passed in must lie in 0x6000-0xBFFF. Any other buffer
 * gets SP_DF_ERR. A load into a bank goes through MMU0 and MMU1.
 *
 * Text records are returned as stored: CP437 bytes with the slot escapes
 * (0x01, then 0x20 + n) still in them, or 7-bit text (charset ascii7) with
 * its slot bytes 0x80-0xFF. A 0 byte is put after the record.
 */

#ifndef SP_DF_H
#define SP_DF_H

#include <stdint.h>

/* The pages the reader uses. All are 8K page numbers, as the MMU takes
 * them (NEX: a bank page is the physical page). */
typedef struct {
    uint8_t code_page;   /* CODE page with sp_df_dispatch */
    uint8_t stage_page;  /* 8K page put in MMU2 during a call */
    uint8_t dir_page;    /* the first DIR page */
    uint8_t dir_pages;   /* entries / 1024, rounded up (DF_DIR_PAGES) */
    uint8_t pool_page;   /* the record offsets of the text tables used last */
    uint8_t chunk_page;  /* two unpacked chunks; 0 when the data has no packed text table */
    uint8_t cache_page;  /* the 1K blocks of the file read last; 0 for no cache */
} sp_df_cfg_t;

#define SP_DF_ERR   0xFFFF   /* failure value of the uint16_t results */
#define SP_DF_E_BAD 0xF2     /* sp_df_open: not SPDF version 1, or too many entries */

/* Entry kinds and directory flags of the file format. */
#define SP_DF_KIND_TEXT  1
#define SP_DF_KIND_BLOB  2
#define SP_DF_KIND_REC   3
#define SP_DF_FLAG_ZX7   0x01
#define SP_DF_FLAG_MORE  0x02
#define SP_DF_FLAG_CP437 0x04

/* Text record bytes of the cp437 charset. */
#define SP_DF_SLOT       0x01   /* then 0x20 + slot number, 0 to 7 */
#define SP_DF_SLOT_BASE  0x20
#define SP_DF_NEWLINE    0x0A

/*
 * sp_df_open: find the data in the program's file, check its header, and
 * read the directory into the DIR pages. Call it once, before any other
 * function here; until it succeeds, every other call fails. It copies cfg.
 * Returns 0; SP_NEX_NO_HANDLE or SP_NEX_NO_DATA in a NEX, SP_DOT_NO_HANDLE
 * or SP_DOT_NO_DATA in a dot command (file/file.h); an esxDOS
 * error code; or SP_DF_E_BAD for a wrong magic or version, or a directory
 * larger than the DIR pages hold.
 */
uint8_t sp_df_open(const sp_df_cfg_t *cfg);

/*
 * sp_df_open_at: sp_df_open for a program that knows where the data starts.
 * It sets sp_nex_base (in a dot command, sp_dot_base) to base, the file
 * offset of the data file's first byte, in place of sp_nex_data_open
 * (sp_dot_data_open), which seeks to the end of the file.
 * Returns what sp_df_open returns, but never SP_NEX_NO_DATA or
 * SP_DOT_NO_DATA.
 */
uint8_t sp_df_open_at(const sp_df_cfg_t *cfg, uint32_t base);

/* sp_df_count: the number of records of text table or record table id; 0
 * for any other id. A split text table counts the records of all its
 * parts. */
uint16_t sp_df_count(uint16_t id);

/*
 * sp_df_text: record index of text table id into buf, with a 0 byte after
 * it. The table may be plain or packed, and split: index counts over all
 * its parts. Returns the record length (without the 0 byte), or SP_DF_ERR
 * when id is not a text table, index is past its end, buf is outside
 * 0x6000-0xBFFF, the record and its 0 byte do not fit in size, or the table
 * is packed and chunk_page is 0.
 */
uint16_t sp_df_text(uint16_t id, uint16_t index, char *buf, uint16_t size);

/*
 * sp_df_rec: record index of raw record table id into buf. Returns the
 * record size (DF_SIZE_<TABLE>), or SP_DF_ERR when id is not a raw record
 * table, index is past its end, or the record does not lie in
 * 0x6000-0xBFFF.
 */
uint16_t sp_df_rec(uint16_t id, uint16_t index, void *buf);

/*
 * sp_df_load: blob or record table id, unpacked when it is packed, into
 * buf. Returns its unpacked size, or SP_DF_ERR when id is not a blob or a
 * record table, buf is outside 0x6000-0xBFFF, or the entry is larger than
 * size.
 */
uint16_t sp_df_load(uint16_t id, void *buf, uint16_t size);

/*
 * sp_df_load_far: blob or record table id, unpacked, into the 16K bank whose first 8K page
 * is page, at addr, the address it has when the bank is at 0xC000
 * (0xC000-0xFFFF). size is the room at addr. Returns 0, or 1 when id is not
 * a blob or a record table, it is larger than size, or it would pass 0xFFFF.
 */
uint8_t sp_df_load_far(uint16_t id, uint8_t page, void *addr, uint16_t size);

/*
 * sp_df_load_bank: blob or record table id, unpacked, into the start of
 * 16K bank bank. Returns 0, or 1 when id is not a blob or a record table,
 * or it is larger than 16K.
 */
uint8_t sp_df_load_bank(uint16_t id, uint8_t bank);

/* The request that the main memory functions pass to the reader. Only the
 * functions of this folder use it. */
typedef struct {
    sp_df_cfg_t cfg;
    uint8_t ready;      /* 1 once sp_df_open or sp_df_open_at has succeeded */
    uint8_t op;
    uint8_t page;       /* load_far and load_bank: the first 8K page of the bank */
    uint16_t id;
    uint16_t index;
    uint16_t size;
    void *buf;          /* load_far: the address in the bank */
    uint16_t result;
} sp_df_req_t;

extern sp_df_req_t sp_df_req;

#define SP_DF_OP_OPEN   0
#define SP_DF_OP_COUNT  1
#define SP_DF_OP_TEXT   2
#define SP_DF_OP_LOAD   3
#define SP_DF_OP_FAR    4
#define SP_DF_OP_REC    5
#define SP_DF_OP_OPEN_AT 6

/* sp_df_call: put the ROM in MMU0 and MMU1, run op in the reader, put the
 * pages back, and return the result. */
uint16_t sp_df_call(uint8_t op);

/* sp_df_buf_bad: 1 when size bytes at buf do not lie in 0x6000-0xBFFF. */
uint8_t sp_df_buf_bad(const void *buf, uint16_t size);

/* The reader, in the CODE page. Only sp_df_call names it. */
void *sp_df_dispatch(void);

#endif
