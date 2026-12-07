;;
;; INTERRUPT VECTOR TABLE AND ROUTINES
;;
;; The vector table is at the start of a 256-byte aligned block: the routine
;; that switches to hardware im2 mode loads I with its high byte. The sound
;; routines own the alternate registers while a video plays.
;;
;; interrupts-common.asm (the dot command, at 0x8000) and vp_nex.inc (a NEX,
;; at the start of its play page) include this file.
;;

vectors:

   defw isr_error
   defw isr_error
   defw isr_error
   defw isr_error

isr_mono:

   defw isr_ctc_mono           ; ctc channel 1

isr_stereo:

   defw isr_ctc_stereo         ; ctc channel 2
   defw isr_error
   defw isr_error

   defw isr_error
   defw isr_error
   defw isr_error
   defw isr_ula                ; ula

   defw isr_error
   defw isr_error
   defw isr_error
   defw isr_error

;;
;; change audio isrs for 60 Hz versions
;;

PUBLIC isr_install_60

isr_install_60:

   ; hl = address of audio buffer

   ld (isr_audio_buffer),hl

   ld hl,isr_ctc_mono_60
   ld (isr_mono),hl
   
   ld hl,isr_ctc_stereo_60
   ld (isr_stereo),hl
   
   ret

isr_audio_buffer:  defw 0

;;
;; catch unintended interrupts if there are any
;;

isr_error:

   push af
   
   ld a,4
   out (0xfe),a
   
   pop af
   
   ei
   reti

;;
;; count time passed in frames (video player)
;;

isr_ula:

   push af
   
   ld a,(_vbi_counter)

   inc a
   jr z, no_count

   ld (_vbi_counter),a

no_count:

   pop af
   
   ei
   reti

;;
;; digital mono audio using ctc
;; exx set is allocated to this isr
;;

isr_ctc_mono:

   exx
   ex af,af'
   
   ; hl = audio src address
   ; bc = audio buffer address
   ; de = last byte of audio buffer
   
   ld a,(hl)
   out (0xdf),a                ; mono dac

   ; check if at end of audio buffer
   
   ld a,l
   
   cp e
   jr z, mono_isr_msb
   
   inc hl
   
   ex af,af'
   exx
   
   ei
   reti

mono_isr_msb:

   ld a,h

   cp d
   jr z, mono_isr_loop
   
   inc hl
   
   ex af,af'
   exx
   
   ei
   reti

mono_isr_loop:

   ld l,c
   ld h,b
   
   ex af,af'
   exx
   
   ei
   reti

;;
;; digital mono audio using ctc for 60Hz playback
;; 60Hz playback requires fractional movement of audio pointer
;; exx set is allocated to this isr
;;

isr_ctc_mono_60:

   exx
   ex af,af'
   
   ; hl = audio src address
   ;  b = 2.6 fractional update of src address
   ;  c = 2.6 increment to accumulated fractional update pointer
   ; de = one byte past end of audio buffer
   ; (isr_audio_buffer) = audio buffer address
   
   ld a,(hl)
   out (0xdf),a                ; mono dac
   
   ; update address pointer by fraction
   ; additions must land on de
   
   ld a,c
   add a,b
   ld b,a
   
   rlca
   rlca
   and $03
   add hl,a
   
   ; check if at end of audio buffer
   
   ld a,l
   
   cp e
   jr z, mono_60_isr_msb
   
   ld a,b
   and $3f
   ld b,a

   ex af,af'
   exx
   
   ei
   reti

mono_60_isr_msb:

   ld a,h

   cp d
   jr z, mono_60_isr_loop
   
   ld a,b
   and $3f
   ld b,a
   
   ex af,af'
   exx
   
   ei
   reti

mono_60_isr_loop:

   ld hl,(isr_audio_buffer)
   ld b,0
   
   ex af,af'
   exx
   
   ei
   reti

;;
;; digital stereo audio using ctc
;; exx set is allocated to this isr
;;

isr_ctc_stereo:

   exx
   ex af,af'
   
   ; hl = audio src address
   ; bc = audio buffer address
   ; de = last byte of audio buffer
   
   ld a,(hl)
   inc l                       ; to odd address
   
   out (0xf3),a                ; left dac B
   
   ld a,(hl)
   
   out (0xf9),a                ; right dac C
   
   ; check if at end of audio buffer
   
   ld a,l
   
   cp e
   jr z, stereo_isr_msb
   
   inc hl
   
   ex af,af'
   exx
   
   ei
   reti

stereo_isr_msb:

   ld a,h

   cp d
   jr z, stereo_isr_loop
   
   inc hl
   
   ex af,af'
   exx
   
   ei
   reti

stereo_isr_loop:

   ld l,c
   ld h,b
   
   ex af,af'
   exx
   
   ei
   reti

;;
;; digital stereo audio using ctc for 60Hz playback
;; 60Hz playback requires fractional movement of audio pointer
;; exx set is allocated to this isr
;;

isr_ctc_stereo_60:

   exx
   ex af,af'
   
   ; hl = audio src address
   ;  b = 2.6 fractional update of src address
   ;  c = 2.6 increment to accumulated fractional update pointer
   ; de = one byte past end of audio buffer
   ; (isr_audio_buffer) = audio buffer address

   ld a,(hl)
   inc l                       ; to odd address
   
   out (0xf3),a                ; left dac B
   
   ld a,(hl)
   dec l                       ; back to initial address
   
   out (0xf9),a                ; right dac C

   ; update address pointer by fraction
   ; additions must land on de
   
   ld a,c
   add a,b
   ld b,a
   
   rlca
   rlca
   rlca
   and $06
   add hl,a
   
   ; check if at end of audio buffer
   
   ld a,l
   
   cp e
   jr z, stereo_60_isr_msb
   
   ld a,b
   and $3f
   ld b,a

   ex af,af'
   exx
   
   ei
   reti

stereo_60_isr_msb:

   ld a,h

   cp d
   jr z, stereo_60_isr_loop
   
   ld a,b
   and $3f
   ld b,a
   
   ex af,af'
   exx
   
   ei
   reti

stereo_60_isr_loop:

   ld hl,(isr_audio_buffer)
   ld b,0
   
   ex af,af'
   exx
   
   ei
   reti
