#ifndef dotn
#error "sp_dot_map_state is for dot commands only (-Ddotn). A NEX uses sp_nex_map_state: docs/file.md"
#endif

#include <stdint.h>
#include "file/file.h"

/* The state that sp_dot_map_load writes and sp_dot_map_read reads. It is in
 * its own file so that the program can link it in main memory and the reads
 * in a CODE page. */
const uint8_t *sp_dot_map_pages;
uint16_t sp_dot_map_n;
uint8_t sp_dot_map_flags;
uint32_t sp_dot_map_size;
void (*sp_dot_map_progress)(uint32_t done, uint32_t total);
