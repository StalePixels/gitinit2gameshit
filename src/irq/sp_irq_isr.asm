; sp_irq_isr: interrupt routine that saves every register and the selected
; NextReg number, calls the C handler stored by sp_irq_im2_on, and restores.
; sp_irq_spurious: the routine at every other vector, ei and reti.
; Kept in main memory (code_user, bss_user): an interrupt can arrive while
; any bank is mapped.

INCLUDE "config_zxn_private.inc"

SECTION code_user

PUBLIC _sp_irq_isr
PUBLIC _sp_irq_spurious
PUBLIC _sp_irq_handler

_sp_irq_isr:
   push af
   push bc
   push de
   push hl
   ex af,af'
   exx
   push af
   push bc
   push de
   push hl
   push ix
   push iy

   ; A read of port 0x243B returns the selected NextReg number. The
   ; interrupted code may be between selecting a register and using it.
   ld bc,__IO_NEXTREG_REG
   in a,(c)
   push af

   ld hl,(_sp_irq_handler)
   ld a,h
   or l
   call nz,call_hl

   pop af
   ld bc,__IO_NEXTREG_REG
   out (c),a

   pop iy
   pop ix
   pop hl
   pop de
   pop bc
   pop af
   exx
   ex af,af'
   pop hl
   pop de
   pop bc
   pop af
   ei
   reti                    ; in hardware IM2 mode, reti ends the pending interrupt

call_hl:
   jp (hl)

_sp_irq_spurious:
   ei
   reti

; The same routines in C, with the same arguments and result, for reading and
; for copying into a program. They are not assembled. The C sp_irq_isr saves
; the registers that a C handler can change; the assembly also saves IX and
; the alternate registers.
;
; sp_irq_handler_t sp_irq_handler;
;
; void sp_irq_isr(void) __critical __interrupt(0)
; {
;     uint8_t selected = z80_inp(__IO_NEXTREG_REG);   // the NextReg number selected at port 0x243B
;
;     if (sp_irq_handler)
;         sp_irq_handler();
;     z80_outp(__IO_NEXTREG_REG, selected);
; }
;
; void sp_irq_spurious(void) __critical __interrupt(1)
; {
; }

SECTION bss_user

_sp_irq_handler:
   defw 0
