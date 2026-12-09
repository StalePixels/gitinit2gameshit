;;
;; NEX PLAY PAGE
;;
;; A NEX plays video with the player mapped at 0x8000 to 0xFFFF, where the
;; NEX's own main memory is. Everything that must stay mapped while a video
;; plays is in one 8K page, the play page, mapped at 0x2000 (MMU1) for the
;; time of the play: the interrupt vector table and routines, the variables
;; the player shares (playvidp.dfc), the file fragment table, the routine
;; that maps the player in and calls it, and the program's per-frame hook.
;;
;; The project includes this file first in its play page section, linked at
;; 0x2000, so that the vector table is at 0x2000 (docs/vidplayer.md, "Play
;; video in a NEX"). Code in the play page stays below 0x3D00: an instruction
;; fetch from 0x3D00 to 0x3DFF can map DivMMC in (NextReg 0xBB bit 7).
;;
;; Memory while a video plays:
;;
;;   0x0000 - 0x1fff  ROM (MMU0 as the caller left it)
;;   0x2000 - 0x3fff  the play page (MMU1)
;;   0x4000 - 0x5fff  sound buffer page (MMU2; the sound interrupt reads it)
;;   0x6000 - 0x7fff  Layer 2 window (MMU3; the player maps it for each 8K)
;;   0x8000 - 0x92ff  first player page, below the player: the stack
;;   0x9300 - 0xffff  the player (four consecutive pages, MMU4 to MMU7)
;;

; the fragments a video can have, as vp_nex.h sets them: a project sets its
; own with -DVP_NEX_FRAGMENTS=n for the compiler and the assembler

#ifndef VP_NEX_FRAGMENTS
#define VP_NEX_FRAGMENTS 128
#endif

INCLUDE "config_zxn_private.inc"
INCLUDE "vidplayer/vp_isr.inc"
INCLUDE "vidplayer/vp_common.inc"

;;
;; play page variables (vp_nex.h)
;;

PUBLIC _vp_nex_page_audio
PUBLIC _vp_nex_page_player
PUBLIC _vp_nex_entry
PUBLIC _vp_nex_keys
PUBLIC _vp_card_flags
PUBLIC _vp_fm

_vp_nex_page_audio      :   defb 0    ; sound buffer page, mapped at 0x4000
_vp_nex_page_player     :   defb 0    ; first of four player pages, mapped at 0x8000
_vp_nex_entry           :   defb 0    ; player entry: index into the jump table at 0x9310
_vp_nex_keys            :   defb 0xc0 ; VP_KEYS_STOP or VP_KEYS_IGNORE
_vp_card_flags          :   defb 0    ; card flags of the open file; the player reads them

vp_sp                   :   defw 0    ; caller's stack pointer
vp_old_i                :   defb 0    ; caller's I register
vp_old_c0               :   defb 0    ; caller's NextReg 0xC0
vp_mmu                  :   defs 6    ; caller's MMU2 to MMU7

_vp_fm                  :   defs 8 * (VP_NEX_FRAGMENTS + 1)
                                       ; file fragments: VP_NEX_FRAGMENTS (struct sd_filemap), then
                                       ; one more, zero after the last fragment: the player
                                       ; reads the next entry after the last sector

defc vp_stack_top = 0x9300            ; stack below the player in its first page

;;
;; uint8_t vp_nex_run(void)
;;
;; Called from main memory with the play page mapped at 0x2000. Maps the
;; sound buffer and the player, switches to hardware im2 mode with the
;; vector table of this page, writes the key option into the player, calls
;; player entry _vp_nex_entry, then puts the caller's mapping, NextReg 0xC0,
;; I register and stack back, and sets interrupt mode 1. The stream must be open (esx_disk_stream_start)
;; and the player variables set. Returns L as the player returns it: 0 when
;; the frames have played, the key bits when a key stopped it, 0xFF on a
;; stream error. Returns with interrupts off, in interrupt mode 1. Keeps IX
;; and IY.
;;

PUBLIC _vp_nex_run

_vp_nex_run:

   di
   push ix
   ld (vp_sp),sp

   ; save the caller's MMU2 to MMU7

   ld hl,vp_mmu
   ld d,__REG_MMU2

vnr_save:

   ld bc,__IO_NEXTREG_REG
   out (c),d
   inc b
   in a,(c)
   ld (hl),a
   inc hl
   inc d
   ld a,d
   cp __REG_MMU7 + 1
   jr nz, vnr_save

   ; map the sound buffer and the player

   ld a,(_vp_nex_page_audio)
   nextreg __REG_MMU2,a

   ld a,(_vp_nex_page_player)
   nextreg __REG_MMU4,a
   inc a
   nextreg __REG_MMU5,a
   inc a
   nextreg __REG_MMU6,a
   inc a
   nextreg __REG_MMU7,a

   ld sp,vp_stack_top

   ; key option

   ld hl,(_video_player_info + 11)   ; _vc_key_stop
   ld a,(_vp_nex_keys)
   ld (hl),a

   ; hardware im2 mode, vectors in this page

   ld a,i
   ld (vp_old_i),a

   ld a,+(vectors & 0xffff) / 256
   ld i,a

   ld bc,__IO_NEXTREG_REG
   ld a,__REG_INTERRUPT_CONTROL
   out (c),a
   inc b
   in a,(c)
   ld (vp_old_c0),a

   and 0x1e
   inc a
   nextreg __REG_INTERRUPT_CONTROL,a ; hw im2 mode

   im 2

   call vnr_reti               ; as PLAYVID's main.c does after entering hw im2 mode
   jr vnr_play

vnr_reti:

   reti

vnr_play:

   ei

   ; call player entry _vp_nex_entry

   ld a,(_vp_nex_entry)
   add a,a
   ld hl,_video_player_jump_table
   add hl,a
   ld a,(hl)
   inc hl
   ld h,(hl)
   ld l,a

   call vnr_jp_hl

   ; l = result

   di
   ld e,l

   ld a,(vp_old_c0)
   nextreg __REG_INTERRUPT_CONTROL,a ; caller's interrupt mode bit

   im 1

   ld a,(vp_old_i)
   ld i,a

   ; put the caller's MMU2 to MMU7 back

   ld hl,vp_mmu
   ld a,(hl)
   nextreg __REG_MMU2,a
   inc hl
   ld a,(hl)
   nextreg __REG_MMU3,a
   inc hl
   ld a,(hl)
   nextreg __REG_MMU4,a
   inc hl
   ld a,(hl)
   nextreg __REG_MMU5,a
   inc hl
   ld a,(hl)
   nextreg __REG_MMU6,a
   inc hl
   ld a,(hl)
   nextreg __REG_MMU7,a

   ld sp,(vp_sp)
   pop ix

   ld l,e
   ret

vnr_jp_hl:

   jp (hl)
