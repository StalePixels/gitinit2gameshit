/*
 * The names that the shared appended-data code in file/appended/ uses, set
 * to the state and results of the sp_dot_ functions. An sp_dot_ file
 * includes this header, then the file/appended/ header of its work.
 * file/appended/nex.h sets the same names for the sp_nex_ functions.
 */
#ifndef SP_APPENDED_DOT_H
#define SP_APPENDED_DOT_H

#ifdef AD_BASE
#error "file/appended/nex.h and file/appended/dot.h set the same names: include one of them"
#endif

#include "file/file.h"

#define AD_BASE           sp_dot_base
#define AD_POS            sp_dot_pos
#define AD_POS_UNKNOWN    SP_DOT_POS_UNKNOWN
#define AD_NO_HANDLE      SP_DOT_NO_HANDLE
#define AD_NO_DATA        SP_DOT_NO_DATA

#endif
