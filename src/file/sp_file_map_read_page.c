/*
 * sp_file_map_read into the physical 8K page page, at offset off.
 * sp_nex_map_read_page and sp_dot_map_read_page call it too.
 *
 * Must be linked below 0xE000: in main memory, or in a CODE page. The page
 * is mapped at 0xE000 (MMU7) for the read; the read puts it back there
 * after each look at the file map.
 */
#include <stdint.h>
#include <arch/zxn.h>
#include "file/file.h"

uint8_t sp_file_map_read_page(const sp_file_map_t *map, uint32_t pos, uint8_t page, uint16_t off, uint16_t size)
{
    uint8_t old7 = ZXN_READ_REG(REG_MMU7);
    uint8_t err;

    ZXN_WRITE_MMU7(page);
    err = sp_file_map_read(map, pos, (void *)(0xE000 + off), size);
    ZXN_WRITE_MMU7(old7);
    return err;
}
