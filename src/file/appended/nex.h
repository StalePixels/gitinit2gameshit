/*
 * The names that the shared appended-data code in file/appended/ uses, set
 * to the state and results of the sp_nex_ functions. An sp_nex_ file
 * includes this header, then the file/appended/ header of its work.
 * file/appended/dot.h sets the same names for the sp_dot_ functions.
 */
#ifndef SP_APPENDED_NEX_H
#define SP_APPENDED_NEX_H

#ifdef AD_BASE
#error "file/appended/nex.h and file/appended/dot.h set the same names: include one of them"
#endif

#include "file/file.h"

#define AD_BASE           sp_nex_base
#define AD_POS            sp_nex_pos
#define AD_POS_UNKNOWN    SP_NEX_POS_UNKNOWN
#define AD_NO_HANDLE      SP_NEX_NO_HANDLE
#define AD_NO_DATA        SP_NEX_NO_DATA
#define AD_MAP_FULL       SP_NEX_MAP_FULL
#define AD_MAP_END        SP_NEX_MAP_END
#define AD_MAP_TOKEN      SP_NEX_MAP_TOKEN
#define AD_MAP_PER_PAGE   SP_NEX_MAP_PER_PAGE
#define AD_MAP_STEP       SP_NEX_MAP_STEP
#define AD_MAP_PAGES      sp_nex_map_pages
#define AD_MAP_N          sp_nex_map_n
#define AD_MAP_FLAGS      sp_nex_map_flags
#define AD_MAP_FLAGS_ASM  _sp_nex_map_flags
#define AD_MAP_SIZE       sp_nex_map_size
#define AD_MAP_PROGRESS   sp_nex_map_progress
#define AD_MAP_READ       sp_nex_map_read

#endif
