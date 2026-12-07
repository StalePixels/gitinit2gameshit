; uint16_t sp_drive_map(uint8_t drive, void *buf) __preserves_regs(iyl,iyh) __z88dk_callee
;
; IDE_DOS_MAPPING through M_P3DOS. Must be linked below 0xC000: NextZXOS
; pages RAM bank 7 in at 0xC000 during the call. buf must be at 0x4000 to
; 0xBFE0, the only data addresses M_P3DOS accepts.
; Callee. Stack on entry: return address, drive (1 byte), buf (2 bytes).
; There is no C equivalent: z88dk has no C interface for M_P3DOS.

; NextZXOS values. They are defined here: the z88dk header that also has them
; defines every CRT constant again and stops the link.
defc __NEXTOS_IDE_DOS_MAPPING = $00f7
defc __ESX_RST_SYS = $08
defc __ESX_M_P3DOS = $94

SECTION code_user

PUBLIC _sp_drive_map

_sp_drive_map:
   pop bc                      ; bc = return address
   pop hl                      ; l = drive letter, h = low byte of buf
   dec sp
   pop af                      ; a = high byte of buf, the one byte left
   push bc                     ; callee: the arguments are gone
   ld b,a
   ld c,h                      ; bc = buf

   push ix
   push iy
   ld iy,$5c3a                 ; ERR_NR: NextZXOS calls may use the system variables through IY
   exx                         ; B'C' = buf, H'L' = drive letter, the call's BC and HL
   ld de,__NEXTOS_IDE_DOS_MAPPING
   ld c,7                      ; RAM bank 7 paged at 0xC000 for the call
   rst __ESX_RST_SYS
   defb __ESX_M_P3DOS
   pop iy
   pop ix

   jr nc,sp_drive_map_error    ; carry reset: error, A = error code
   ld hl,$0100                 ; zero set: drive not mapped
   ret z
   ld l,a                      ; A = unit
   ld h,0
   ret

sp_drive_map_error:
   ld l,a
   ld h,$ff
   ret
