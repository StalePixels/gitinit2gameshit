#ifndef dotn
#error "sp_dot_map_state is for dot commands only (-Ddotn). A NEX uses sp_nex_map_state: docs/file.md"
#endif

#include <stdint.h>
#include <stddef.h>
#include "file/file.h"

/* The state that sp_dot_map_load writes and sp_dot_map_read reads. It is in
 * its own file so that the program can link it in main memory and the reads
 * in a CODE page.
 *
 * The sp_file_map functions use it as an sp_file_map_t, so the fields are
 * laid out in assembly, in the order and sizes of that type, with no
 * padding: the C compiler does not promise an order for separate globals.
 * The last field, first, is always 0: the map starts at entry 0 of its
 * pages. Like any variable without a value, the state is in bss_compiler
 * and starts at 0. In C the public fields are:

const uint8_t *sp_dot_map_pages;
uint16_t sp_dot_map_n;
uint8_t sp_dot_map_flags;
uint32_t sp_dot_map_size;
void (*sp_dot_map_progress)(uint32_t done, uint32_t total);
 */

/* The build stops here when sp_file_map_t does not have the layout below. */
typedef char sp_dot_map_layout_check[(offsetof(sp_file_map_t, n) == 2
    && offsetof(sp_file_map_t, flags) == 4 && offsetof(sp_file_map_t, size) == 5
    && offsetof(sp_file_map_t, progress) == 9 && offsetof(sp_file_map_t, first) == 11
    && sizeof(sp_file_map_t) == 13) ? 1 : -1];

/* Holds the data directives only; it is never called. It is the last thing
 * in the file, so no code follows the switch to bss_compiler. */
static void sp_dot_map_layout(void) __naked
{
__asm
    SECTION bss_compiler
    PUBLIC _sp_dot_map_pages
    PUBLIC _sp_dot_map_n
    PUBLIC _sp_dot_map_flags
    PUBLIC _sp_dot_map_size
    PUBLIC _sp_dot_map_progress
_sp_dot_map_pages:
    defs 2                      ; +0 pages
_sp_dot_map_n:
    defs 2                      ; +2 n
_sp_dot_map_flags:
    defs 1                      ; +4 flags
_sp_dot_map_size:
    defs 4                      ; +5 size
_sp_dot_map_progress:
    defs 2                      ; +9 progress
    defs 2                      ; +11 first
    SECTION code_compiler
__endasm;
}
