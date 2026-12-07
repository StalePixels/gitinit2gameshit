;;
;; ISR & VECTOR TABLE @ 0x8000
;; COMMON AREAS FOLLOW ENDING IN 256 BYTE STACK @ 0X9200
;;

SECTION code_crt_init

EXTERN _state_register_i

   ld a,i
   ld (_state_register_i),a
   
   ld a,vectors/256
   ld i,a

SECTION code_crt_exit

   ld a,(_state_register_i)
   ld i,a

SECTION INTERRUPT

INCLUDE "vp_isr.inc"

SECTION COMMON

INCLUDE "vp_common.inc"

;;
;; VARS SPILL AT END OF AVAILABLE MEMORY
;;

SECTION VARS2

;;;;;;;;;;;;;;
; sd.c, main.c
;;;;;;;;;;;;;;

PUBLIC _state_l2_palette

_state_l2_palette       :   defs 1024 ; saved L2 palette unsigned char [1024]

PUBLIC _filemap
PUBLIC _entry

_filemap                :   defs 3    ; struct esx_filemap
_entry                  :   defs 6    ; struct esx_filemap_entry

PUBLIC _es

_es                     :   defs 11   ; struct esx_stat

; Give up all available space to the file fragments array.
; In order to save some memory overlap the dot's help text.

PUBLIC _main_help
PUBLIC _fm_entries 

_fm_entries:
_main_help:

   defm "\n"
   defm "%s alpha 0.3\n\n"
   defm "ZX Spectrum Next Video Player\n\n"
   defm "-a  audio disabled\n"
   defm "-i  extra video info\n"
   defm "-q  quiet messages\n\n"
   defm "-f=[start][,end] frame range\n"
   defm "-m=[s][e][l] pause s/e, loop\n\n"
   defm "-50 set display to 50 Hz\n"
   defm "-60 set display to 60 Hz\n\n"
   defm ".%s -ai -50 m1.vid ...\n\n"
   defm "\x7f 2022 Allen Albright\n\n"
   defb 0

; extends to 0x9200 sizeof fm_entries[] must agree with sd.h

;;
;; STACK
;;

   SECTION STACK

   defs 0x100
