/*
 * file: files, directories, dot command and drive helpers for NextZXOS.
 *
 * File and directory calls go through z88dk's esx_f_* functions. On an
 * error those set errno to the esxDOS error code (ESX_E* in
 * arch/zxn/esxdos.h). The z88dk library routines are placed by z88dk,
 * in main memory unless the program moves them.
 *
 * sp_drive_map is assembler in SECTION code_user, and must be linked
 * below 0xC000 (see its comment).
 *
 * sp_nex_fd, sp_nex_data_open, sp_nex_data_seek, sp_nex_data_seek_fwd,
 * sp_nex_data_seek_bwd and sp_nex_data_read read data that is appended to
 * the program's own NEX file (NEX only).
 *
 * sp_nex_map_load, sp_nex_map_read and sp_nex_map_read_page read the same
 * data straight from the SD card, through the NEX file's map of card
 * addresses (NEX only). See "Fast reads of the appended data" in file.md.
 *
 * sp_dot_data_open, sp_dot_data_seek, sp_dot_data_seek_fwd,
 * sp_dot_data_seek_bwd, sp_dot_data_read, sp_dot_map_load, sp_dot_map_read
 * and sp_dot_map_read_page do the same for data appended to a dot command's
 * own file (dot commands only: a NEX build stops with #error). See "Data
 * appended to a dot command" in file.md.
 *
 * sp_file_map_load, sp_file_map_read and sp_file_map_read_page read any
 * open file straight from the SD card the same way, through a map that the
 * caller keeps; several files can be mapped at once, in one set of pages
 * (NEX and dot commands). They map MMU6 (the load) and MMU7 (the reads),
 * and put the slot back. See "Fast reads of any file" in file.md.
 *
 * sp_dot_run runs a dot command from a NEX (NEX only: a -Ddotn build stops
 * with #error).
 *
 * sp_drive_map involves the MMU: NextZXOS pages RAM bank 7 at 0xC000 during
 * its call. sp_nex_map_load maps MMU6, and sp_nex_map_read and
 * sp_nex_map_read_page map MMU7; each puts the slot back.
 *
 * Keep file buffers below 0xC000 where you can: NextZXOS is closed source,
 * and the memory it uses can change with any version. Current versions run
 * their functions at 0xE000-0xFFFF, and a read or write with its buffer
 * there takes about twice as long per byte (see "Buffers at 0xC000-0xFFFF"
 * in file.md).
 */

#ifndef SP_FILE_H
#define SP_FILE_H

#include <stdint.h>

/* sp_file_line_read results other than a line length */
#define SP_FILE_EOF         (-1)
#define SP_FILE_READ_ERROR  (-2)

/* sp_drive_map results other than a unit number */
#define SP_DRIVE_NOT_MAPPED 0x0100
#define SP_DRIVE_ERROR      0xFF00  /* high byte; the low byte is the error code */

/*
 * sp_file_line_read: read one line of a text file into buf.
 * Reads byte by byte from the file's current position up to and
 * including the next LF. Every CR is dropped and the LF is not stored.
 * buf always ends with a 0 byte. A line longer than size - 1 bytes is cut
 * to size - 1 bytes and the rest of it, up to its LF, is read and dropped,
 * so the next call starts on the next line. A last line with no LF is
 * returned as a line.
 *   handle: an open file, from esx_f_open.
 *   buf:    room for size bytes.
 *   size:   1 to 32767. Not checked: 0 still writes the 0 byte at buf[0],
 *           and above 32767 a long line's length reads as negative.
 * Returns the number of bytes stored, not counting the 0 byte;
 * SP_FILE_EOF when the file was at its end before any byte was read; or
 * SP_FILE_READ_ERROR when a read failed (errno has the esxDOS code, and
 * buf holds what was read before the failure).
 * Changes: the file position. MMU: none.
 * Calls: none.
 */
int sp_file_line_read(uint8_t handle, char *buf, uint16_t size);

/*
 * sp_dir_make_all: create a directory and every missing directory above
 * it. A drive prefix such as "C:" and a leading '/' are kept as they are,
 * and each level after them is created in turn with esx_f_mkdir. A level
 * that already exists (ESX_EEXIST) is not an error. NextZXOS refuses a
 * path with an empty level, so every run of '/' after the drive prefix
 * and leading '/' is first cut to one '/', in the string itself. A
 * trailing '/' is skipped.
 *   path: the directory, for example "C:/apps/game/data". It must be
 *         writable: runs of '/' are cut to one '/', and a 0 byte is put
 *         at each '/' while that level is created, then the '/' is put
 *         back. On return the string is as it was, except that each run
 *         of '/' is one '/'.
 * Returns 0 when every level exists, or the esxDOS error code of the
 * first level that could not be created.
 * Changes: the disk. MMU: none.
 * Calls: none.
 */
uint8_t sp_dir_make_all(char *path);

/*
 * sp_dot_own_file_close: close the file of the running dot command.
 * NextZXOS leaves a dot command's own file open while it runs, which
 * stops that file from being deleted or replaced. After this call the
 * dot command cannot read more of its own file, so call it only once
 * everything it needs from the file is loaded. Only valid inside a dot
 * command.
 * Returns 0 on success; 255 on an error, with errno set.
 * Changes: nothing. MMU: none.
 * Calls: none.
 */
uint8_t sp_dot_own_file_close(void);

/*
 * sp_dot_run: run a dot command from a NEX, with the hook M_EXECCMD
 * through z88dk's esx_m_execcmd. NEX only: NextZXOS does not let a dot
 * command run another one, so a -Ddotn build stops with #error.
 *   cmdline: the command line without the leading ".", ended with a 0
 *            byte, CR or ':', for example "mkdir /data". A bare name runs
 *            from C:/DOT/.
 * Returns 0 on success, or a value for esx_m_geterr: an esxDOS error code
 * (high byte 0), or the address of the dot command's own message (high
 * byte not 0).
 * Rules: sp_dot_run, the functions it calls, its stack and cmdline must be
 * at 0x6000 or above. The dot command runs on the caller's stack. See
 * file.md for the rest.
 * Changes: during the call, interrupts are off, the ROM is in MMU0 and MMU1
 * and page 10 (the system variables) in MMU2; with hardware IM2 on, the
 * call runs in IM 1 with NextReg 0xC0 bit 0 clear. The MMU slots, IM 2,
 * NextReg 0xC0 and the interrupt state are put back. The NextReg selected at port 0x243B.
 * The dot command can change any RAM and hardware state (file.md).
 * Calls: sp_irq_save, sp_irq_restore.
 */
uint16_t sp_dot_run(char *cmdline);

/*
 * sp_drive_map: find what a drive letter is mapped to, with the
 * NextZXOS call IDE_DOS_MAPPING ($00F7) through the M_P3DOS hook.
 *   drive: 'A' to 'P', uppercase.
 *   buf:   18 bytes. On success it holds the drive's description, padded
 *          with spaces. M_P3DOS takes data only at 0x4000 to 0xBFE0, so
 *          buf must be in that range.
 * Returns the unit, 0 to 15, or 4 for the RAMdisk, or 0x00FF for a disk
 * image file; SP_DRIVE_NOT_MAPPED when no unit is mapped to the drive; or
 * SP_DRIVE_ERROR + the NextZXOS error code.
 * Rules: MMU2 must hold its default page (the lower half of RAM bank 5,
 * with the system variables) and no 0xDFFD paging may be in force.
 * NextZXOS pages RAM bank 7 in at 0xC000 for the call, so this code
 * (SECTION code_user) must be linked below 0xC000.
 * Changes: MMU6 and MMU7 hold RAM bank 7 during the call. The NextZXOS
 * API lets any bank be at 0xC000 when the call is made.
 * Calls: none.
 */
uint16_t sp_drive_map(uint8_t drive, void *buf) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * Fast reads of any open file, straight from the SD card, through the
 * file's map of card addresses. The sp_nex_map and sp_dot_map functions
 * call them on the program's own file. See "Fast reads of any file" in
 * file.md.
 */

/* sp_file_map_load, sp_file_map_read and sp_file_map_read_page results
 * other than 0 and the esxDOS error codes. The values are the same as the
 * SP_NEX_MAP_ and SP_DOT_MAP_ results. */
#define SP_FILE_MAP_FULL     0xF2    /* the file map does not fit in the pages given: run .DEFRAG on the file */
#define SP_FILE_MAP_END      0xF3    /* the bytes are past the end of the file, or no map is loaded */
#define SP_FILE_MAP_TOKEN    0xF4    /* the card sent a bad data token */

/* File map entries that one 8K page holds (8 bytes each). */
#define SP_FILE_MAP_PER_PAGE 1024

/* File map entries that sp_file_map_load asks DISK_FILEMAP for in one call
 * when the map has a progress function. */
#define SP_FILE_MAP_STEP     1

/*
 * sp_file_map_t: one file's map. The program owns it; it must be below
 * 0xC000 and stay in place while the reads are used.
 *   pages:    the page set that holds the map, as given to sp_file_map_load.
 *   n:        the number of entries in the map; 0 before a load and after
 *             a failed one.
 *   flags:    the card flags from DISK_FILEMAP. Bit 0: card 0 or 1. Bit 1:
 *             0 when card addresses count bytes, 1 when they count 512-byte
 *             blocks.
 *   size:     the size of the file in bytes.
 *   progress: 0, or a function that sp_file_map_load calls after each
 *             DISK_FILEMAP call with the file sectors the map covers so far
 *             and the file's size in sectors. It runs with the caller's
 *             MMU6. The program sets it before the load.
 *   first:    the map's first entry in the page set.
 * The fields up to progress have the order and types of the sp_nex_map and
 * sp_dot_map state below, with no padding.
 */
typedef struct sp_file_map {
    const uint8_t *pages;
    uint16_t n;
    uint8_t flags;
    uint32_t size;
    void (*progress)(uint32_t done, uint32_t total);
    uint16_t first;
} sp_file_map_t;

/*
 * sp_file_map_load: read the map of card addresses of the open file handle
 * with the NextZXOS call DISK_FILEMAP into entries first, first + 1, ... of
 * the page set pages, for sp_file_map_read and sp_file_map_read_page. A
 * file in one piece needs one entry for each 32 MB or less; a fragmented
 * file needs more. The next map can share the page set from entry
 * first + map->n.
 *   map:    the map to load. Set map->progress first.
 *   handle: an open file, from esx_f_open.
 *   pages:  n physical 8K pages, each with SP_FILE_MAP_PER_PAGE entries: in
 *           a NEX from its own page plan, in a dot command from
 *           sp_page_alloc. The array must stay in place, unchanged, in main
 *           memory while the reads are used.
 *   n:      1 to 63. Not checked.
 *   first:  the map's first entry in the page set.
 * Returns 0; SP_FILE_MAP_FULL when the map needs more entries than the
 * pages hold from first on (the file is in too many pieces: run .DEFRAG on
 * it, or give more pages); SP_FILE_MAP_END when the map is shorter than the
 * file; or the esxDOS error code of a failed call, for example when
 * NextZXOS cannot map the file because it is not on an SD card (read it with
 * esx_f_read, or stop). On an error, no map is loaded.
 * Rules: link in main memory (it maps MMU6). The stack must be at 0x4000
 * or above: DISK_FILEMAP writes a 6-byte buffer on it.
 * Changes: the file position, and the pages. MMU6 during the call, put back;
 * the caller's MMU6 while map->progress runs.
 * Calls: map->progress when it is set.
 */
uint8_t sp_file_map_load(sp_file_map_t *map, uint8_t handle, const uint8_t *pages, uint8_t n, uint16_t first);

/*
 * sp_file_map_read: read size bytes from the file offset pos into buf,
 * straight from the card with DISK_STRMSTART and DISK_STRMEND. A read that
 * starts on a 512-byte boundary of the file is faster.
 *   buf: any address that is mapped, 0x0000 to 0xFFFF.
 * Returns 0; SP_FILE_MAP_END when the bytes go past the end of the file or
 * no map is loaded; SP_FILE_MAP_TOKEN; or the esxDOS error code of a failed
 * DISK_STRMSTART or DISK_STRMEND. After an error, buf holds some of the
 * bytes.
 * Rules: link below 0xE000, in main memory or a CODE page (it maps MMU7).
 * An interrupt handler must not make a NextZXOS or esxDOS call while a read
 * runs. Interrupts can stay on.
 * Changes: buf. MMU7 during the call, put back. Not the file position.
 * Calls: none.
 */
uint8_t sp_file_map_read(const sp_file_map_t *map, uint32_t pos, void *buf, uint16_t size);

/*
 * sp_file_map_read_page: sp_file_map_read into the physical 8K page page,
 * at offset off. off + size must be 8192 or less.
 * Returns what sp_file_map_read returns.
 * Rules: as sp_file_map_read.
 * Changes: the page. MMU7 during the call, put back.
 * Calls: sp_file_map_read.
 */
uint8_t sp_file_map_read_page(const sp_file_map_t *map, uint32_t pos, uint8_t page, uint16_t off, uint16_t size);

/* sp_nex_data_open results other than 0 (esxDOS error codes are the others) */
#define SP_NEX_NO_HANDLE    0xF0    /* the loader gave no file handle */
#define SP_NEX_NO_DATA      0xF1    /* the NEX has no appended data */

/*
 * sp_nex_fd: the handle of the open NEX file, stored by .nexload before the
 * program starts (0 when the loader did not store one). sp_nex_base: the
 * file offset of the first byte of the appended data, set by
 * sp_nex_data_open. Both are in sp_nex_fd.asm, which must be linked in main
 * memory. sp_nex_pos: the file position as sp_nex_data_seek and
 * sp_nex_data_read leave it, or SP_NEX_POS_UNKNOWN; a program that moves
 * the position of sp_nex_fd itself sets it to SP_NEX_POS_UNKNOWN.
 */
extern uint8_t sp_nex_fd;
extern uint32_t sp_nex_base;
extern uint32_t sp_nex_pos;
#define SP_NEX_POS_UNKNOWN  0xFFFFFFFFUL

/*
 * sp_nex_data_open: find where the appended data starts. The NEX ends with
 * an 8-byte trailer written by "sp.py nex append": the offset of the data as
 * a 32-bit little-endian number, then the bytes "NXAD". The function reads
 * the trailer through sp_nex_fd and sets sp_nex_base.
 * Returns 0; SP_NEX_NO_HANDLE; SP_NEX_NO_DATA when the file has no trailer;
 * or the esxDOS error code of a failed call (errno has it too).
 * Changes: the file position and sp_nex_pos. MMU: none.
 * Calls: sp_nex_fd.
 */
uint8_t sp_nex_data_open(void);

/*
 * sp_nex_data_seek: set the file position to pos bytes after the start of
 * the appended data (sp_nex_base + pos). It makes no call when sp_nex_pos
 * is that position already.
 * Returns 0, or the esxDOS error code (errno has it too).
 * Changes: the file position and sp_nex_pos. MMU: none.
 * Calls: sp_nex_fd.
 */
uint8_t sp_nex_data_seek(uint32_t pos);

/*
 * sp_nex_data_seek_fwd, sp_nex_data_seek_bwd: move the file position n bytes
 * forward or back from where it is. n is not checked against the start or
 * the size of the appended data.
 * Returns 0, or the esxDOS error code (errno has it too).
 * Changes: the file position. MMU: none.
 * Calls: sp_nex_fd.
 */
uint8_t sp_nex_data_seek_fwd(uint32_t n);
uint8_t sp_nex_data_seek_bwd(uint32_t n);

/*
 * sp_nex_data_read: read up to size bytes from the file position into buf.
 * Returns the number of bytes read; fewer than size at the end of the file
 * or on an error (errno has the esxDOS code, 0 at the end of the file).
 * Keep buf below 0xC000 where you can (see "Buffers at 0xC000-0xFFFF" in
 * file.md).
 * Changes: the file position and sp_nex_pos. MMU: none.
 * Calls: sp_nex_fd.
 */
uint16_t sp_nex_data_read(void *buf, uint16_t size);

/* sp_nex_map_load, sp_nex_map_read and sp_nex_map_read_page results other
 * than 0, SP_NEX_NO_HANDLE and the esxDOS error codes */
#define SP_NEX_MAP_FULL     0xF2    /* the file map does not fit in the pages given: run .DEFRAG on the NEX */
#define SP_NEX_MAP_END      0xF3    /* the bytes are past the end of the file, or no map is loaded */
#define SP_NEX_MAP_TOKEN    0xF4    /* the card sent a bad data token */

/* File map entries that one 8K page holds (8 bytes each). */
#define SP_NEX_MAP_PER_PAGE 1024

/* File map entries that sp_nex_map_load asks DISK_FILEMAP for in one call
 * when sp_nex_map_progress is set. */
#define SP_NEX_MAP_STEP     1

/*
 * sp_nex_map_progress: 0, or a function that sp_nex_map_load calls after
 * each DISK_FILEMAP call with the file sectors the map covers so far and
 * the file's size in sectors. It runs with the caller's MMU6. Set it before
 * the load; it is in sp_nex_map_state.c with the state below.
 */
extern void (*sp_nex_map_progress)(uint32_t done, uint32_t total);

/*
 * The state of the sp_nex_map functions, set by sp_nex_map_load. It is in
 * sp_nex_map_state.c, which must be linked in main memory.
 *   sp_nex_map_pages: the physical 8K pages that hold the file map, as the
 *                     program gave them to sp_nex_map_load.
 *   sp_nex_map_n:     the number of entries in the file map; 0 before a load.
 *   sp_nex_map_flags: the card flags from DISK_FILEMAP. Bit 0: card 0 or 1.
 *                     Bit 1: 0 when card addresses count bytes, 1 when they
 *                     count 512-byte blocks.
 *   sp_nex_map_size:  the size of the NEX file in bytes.
 * sp_nex_map_state.c lays out sp_nex_map_pages, sp_nex_map_n,
 * sp_nex_map_flags, sp_nex_map_size and sp_nex_map_progress, in that order,
 * as an sp_file_map_t, for the sp_file_map functions.
 */
extern const uint8_t *sp_nex_map_pages;
extern uint16_t sp_nex_map_n;
extern uint8_t sp_nex_map_flags;
extern uint32_t sp_nex_map_size;

/*
 * sp_nex_map_load: read the map of card addresses of the NEX file with the
 * NextZXOS call DISK_FILEMAP into the physical 8K pages, for
 * sp_nex_map_read and sp_nex_map_read_page. Each page holds
 * SP_NEX_MAP_PER_PAGE entries; a fragmented file has more entries. Call
 * sp_nex_data_open first.
 *   pages: n physical 8K pages from the NEX's own page plan, outside the
 *          16K banks that the NEX loads (docs/mem.md, "RAM in a NEX"). The
 *          array must stay in place, unchanged, in main memory while the
 *          reads are used.
 *   n:     1 to 63. Not checked.
 * Returns 0; SP_NEX_NO_HANDLE; SP_NEX_MAP_FULL when the map has more
 * entries than the pages hold (run .DEFRAG on the NEX); SP_NEX_MAP_END when
 * the map is shorter than the file; or the esxDOS error code of a failed
 * call. On an error, no map is loaded.
 * Rules: link in main memory (it maps MMU6). The stack must be at 0x4000
 * or above: DISK_FILEMAP writes a 6-byte buffer on it.
 * Changes: the file position, and the pages. MMU6 during the call, put back;
 * the caller's MMU6 while sp_nex_map_progress runs.
 * Calls: sp_nex_fd, sp_nex_map_state, and sp_nex_map_progress when it is set.
 */
uint8_t sp_nex_map_load(const uint8_t *pages, uint8_t n);

/*
 * sp_nex_map_read: read size bytes from pos bytes after the start of the
 * appended data into buf, straight from the card with DISK_STRMSTART and
 * DISK_STRMEND. A read that starts on a 512-byte boundary of the file is
 * faster: one that starts inside a sector reads and drops the bytes before
 * pos in that sector.
 *   buf: any address that is mapped, 0x0000 to 0xFFFF.
 * Returns 0; SP_NEX_MAP_END when the bytes go past the end of the file or
 * no map is loaded; SP_NEX_MAP_TOKEN; or the esxDOS error code of a failed
 * DISK_STRMSTART or DISK_STRMEND. After an error, buf holds some of the
 * bytes.
 * Rules: link below 0xE000, in main memory or a CODE page (it maps MMU7).
 * An interrupt handler must not make a NextZXOS or esxDOS call while a read
 * runs. Interrupts can stay on.
 * Changes: buf. MMU7 during the call, put back. Not the file position.
 * Calls: sp_nex_fd, sp_nex_map_state.
 */
uint8_t sp_nex_map_read(uint32_t pos, void *buf, uint16_t size);

/*
 * sp_nex_map_read_page: sp_nex_map_read into the physical 8K page page, at
 * offset off. off + size must be 8192 or less.
 * Returns what sp_nex_map_read returns.
 * Rules: as sp_nex_map_read.
 * Changes: the page. MMU7 during the call, put back.
 * Calls: sp_nex_map_read.
 */
uint8_t sp_nex_map_read_page(uint32_t pos, uint8_t page, uint16_t off, uint16_t size);

/*
 * The appended-data functions of a dot command. Each works as the sp_nex_
 * function with the same ending, on the dot command's own file, which
 * NextZXOS leaves open while the dot command runs: each call gets its
 * handle with esx_m_gethandle. The data file and the trailer are the same;
 * "sp.py dotn append" writes them. For a dot command only: a NEX build of
 * these files stops with #error. See "Data appended to a dot command" in
 * file.md.
 */

/* Results: the same values as the SP_NEX_ results. */
#define SP_DOT_NO_HANDLE    0xF0    /* esx_m_gethandle gave no handle */
#define SP_DOT_NO_DATA      0xF1    /* the dot command has no appended data */
#define SP_DOT_MAP_FULL     0xF2    /* the file map does not fit in the pages given: run .DEFRAG on the dot command */
#define SP_DOT_MAP_END      0xF3    /* the bytes are past the end of the file, or no map is loaded */
#define SP_DOT_MAP_TOKEN    0xF4    /* the card sent a bad data token */
#define SP_DOT_MAP_PER_PAGE 1024
#define SP_DOT_MAP_STEP     1

/*
 * sp_dot_base: the file offset of the first byte of the appended data, set
 * by sp_dot_data_open. sp_dot_pos: the file position as sp_dot_data_seek
 * and sp_dot_data_read leave it, or SP_DOT_POS_UNKNOWN; a program that
 * moves the position of its own file itself sets it to SP_DOT_POS_UNKNOWN.
 * Both are in sp_dot_data_state.c.
 */
extern uint32_t sp_dot_base;
extern uint32_t sp_dot_pos;
#define SP_DOT_POS_UNKNOWN  0xFFFFFFFFUL

uint8_t sp_dot_data_open(void);
uint8_t sp_dot_data_seek(uint32_t pos);
uint8_t sp_dot_data_seek_fwd(uint32_t n);
uint8_t sp_dot_data_seek_bwd(uint32_t n);
uint16_t sp_dot_data_read(void *buf, uint16_t size);

/* The state of the sp_dot_map functions, in sp_dot_map_state.c. */
/* sp_dot_map_state.c lays out sp_dot_map_pages, sp_dot_map_n,
 * sp_dot_map_flags, sp_dot_map_size and sp_dot_map_progress, in that order,
 * as an sp_file_map_t, as sp_nex_map_state.c does. */
extern void (*sp_dot_map_progress)(uint32_t done, uint32_t total);
extern const uint8_t *sp_dot_map_pages;
extern uint16_t sp_dot_map_n;
extern uint8_t sp_dot_map_flags;
extern uint32_t sp_dot_map_size;

uint8_t sp_dot_map_load(const uint8_t *pages, uint8_t n);
uint8_t sp_dot_map_read(uint32_t pos, void *buf, uint16_t size);
uint8_t sp_dot_map_read_page(uint32_t pos, uint8_t page, uint16_t off, uint16_t size);

#endif
