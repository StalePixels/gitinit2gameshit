; State of the NEX appended-data functions: the open NEX file handle and the
; file offset where the appended data starts.
;
; __z_fd_nex is the symbol z88dk's appmake looks for in the link map. When the
; map has it, appmake writes a NEX version 1.2 header whose file handle address
; field holds this address, and .nexload leaves the NEX open and stores the
; handle in this byte before it starts the program. The byte must be in
; 0x4000-0xFFFF in bank 5, 2 or 0, so link this file in main memory. It is in
; the data section, which the loader fills, not in bss.
;
; sp_nex_fd is 0 until the loader stores the handle. sp_nex_base is set by
; sp_nex_data_open. sp_nex_pos is the file position as sp_nex_data_seek and
; sp_nex_data_read leave it, or 0xFFFFFFFF when it is not known.
;
; The same state in C, with the same names, for reading. It is not compiled,
; because the symbol __z_fd_nex needs an assembly label.
;
;   uint8_t sp_nex_fd;
;   uint32_t sp_nex_base;
;   uint32_t sp_nex_pos;

SECTION data_user

PUBLIC __z_fd_nex
PUBLIC _sp_nex_fd
PUBLIC _sp_nex_base
PUBLIC _sp_nex_pos

__z_fd_nex:
_sp_nex_fd:
   defb 0
_sp_nex_base:
   defs 4
_sp_nex_pos:
   defb 0xff, 0xff, 0xff, 0xff
