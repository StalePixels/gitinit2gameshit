#ifndef dotn
#error "sp_dot_data_state is for dot commands only (-Ddotn). A NEX uses sp_nex_fd: docs/file.md"
#endif

#include <stdint.h>
#include "file/file.h"

/* The state of the sp_dot_data functions and sp_dot_map_read. It is in its
 * own file so that the program can link it in main memory and the functions
 * in a bank. */
uint32_t sp_dot_base;
uint32_t sp_dot_pos = SP_DOT_POS_UNKNOWN;
