# irq

Interrupts and video timing: hardware IM2 with a C handler, routines for the line interrupt and the CTC, saving and restoring the interrupt state, and waits on the video line count.

```c
#include "irq/irq.h"
```

Compile with `-I` pointing at this repo's `src/` folder.

Hardware: NextReg 0xC0 (interrupt control), 0xC4 to 0xC6 (interrupt enables), 0xC8 to 0xCA (interrupt status), 0x22 and 0x23 (line interrupt), 0x1E and 0x1F (active video line), 0x05 (50/60 Hz), 0x03 (display timing), and port 0x243B (NextReg select).

MMU slots: no function here changes an MMU slot.

Rules for the caller:

- `sp_irq_isr.asm` holds `sp_irq_isr`, `sp_irq_spurious` and the handler pointer. It is assembly in `SECTION code_user` and `bss_user`, so it stays in main memory.
- The vector table and the C handler must also be in main memory: an interrupt can arrive while any bank is mapped.
- `sp_irq_im2_on` and `sp_irq_vector_set` are setup code. Link them in main memory or in a bank, as for any other C file.
- A routine given to `sp_irq_vector_set`, and all that it uses, must be in main memory too.
- The handler runs with interrupts disabled and must not enable them.

Macros and types:

- `SP_FRAME_LINE` (192) is the line `sp_frame_wait` counts: the first line after the 192 ULA pixel rows. The active line count is 0 at ULA pixel row 0 (NextReg 0x64).
- `typedef void (*sp_irq_handler_t)(void);`
- `SP_IRQ_LINE` (0) and `SP_IRQ_CTC(n)` (3 + n, for CTC channel `n`, 0 to 7): entries of the vector table, for `sp_irq_vector_set`.

## sp_irq_im2_on

```c
uint8_t sp_irq_im2_on(void *table, sp_irq_handler_t handler) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Starts hardware IM2 mode with only the ULA frame interrupt enabled. It fills the 32-byte vector table: entry 11 (the ULA) points to `sp_irq_isr`, and the other 15 entries point to `sp_irq_spurious`, which only runs `ei` and `reti`. It stores `handler` for `sp_irq_isr`, sets I to the table's high byte, and writes NextReg 0xC0 with hardware IM2 mode and the table's address bits 7:5. Bit 3 of 0xC0, the stackless NMI setting, is kept. It then sets NextReg 0xC4 to the ULA interrupt only, 0xC5 and 0xC6 to 0, clears the status bits in 0xC8 to 0xCA, runs `im 2` and enables interrupts.

It runs once, at setup, so `sp_irq_im2_on.c` can be linked in main memory or in a bank. The code the vector table points to is in `sp_irq_isr.asm`, which stays in main memory.

**Arguments**

- `table`: address of the 32-byte vector table, in main memory. Its low 5 bits must be 0 (32-byte aligned), because the hardware vector takes bits 7:5 from NextReg 0xC0 and bits 4:1 from the interrupt source.
- `handler`: the C function `sp_irq_isr` calls on each ULA interrupt, or 0 for none.

**Returns** 0, or 1 when `table` is not 32-byte aligned. Nothing is changed on 1.

**Changes** the I register, the Z80 interrupt mode (IM 2), interrupts enabled, NextReg 0xC0, 0xC4, 0xC5, 0xC6, the status in 0xC8 to 0xCA, and the NextReg selected at port 0x243B.

**Keeps** IX and IY. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_irq_im2_on.c` also holds it in C, commented out, for reference.

**Calls** `sp_irq_isr`, by address. Link `sp_irq_isr.asm` too: it also holds `sp_irq_spurious` and the handler pointer.

**Since** `0.1.0`

## sp_irq_isr

```c
void sp_irq_isr(void) __preserves_regs(a,b,c,d,e,h,l,iyl,iyh);
```

The interrupt routine that `sp_irq_im2_on` puts at vector 11. Do not call it from C. It saves AF, BC, DE, HL, their alternates, IX and IY, and the NextReg number selected at port 0x243B. It calls the handler given to `sp_irq_im2_on` if that is not 0, restores everything, and returns with `ei` and `reti`. A read of port 0x243B returns the selected NextReg number, and in hardware IM2 mode the `reti` is what ends the pending ULA interrupt. A program that builds its own vector table can put this address in it, after `sp_irq_im2_on` has stored the handler.

`sp_irq_isr.asm` also holds `sp_irq_spurious` (`void sp_irq_spurious(void) __preserves_regs(a,b,c,d,e,h,l,iyl,iyh);`), the routine at the other 15 vectors. It runs `ei` and `reti` and is not called from C.

**Arguments** none.

**Returns** nothing.

**Changes** nothing. All registers and the NextReg selection are restored.

**Keeps** every register: AF, BC, DE, HL, their alternates, IX and IY. `sp_irq_spurious` keeps every register too.

The routines are assembly. `sp_irq_isr.asm` also holds them in C, commented out, for reference.

**Calls** none. It calls the handler that `sp_irq_im2_on` stores.

**Since** `0.1.0`

## sp_irq_vector_set

```c
uint8_t sp_irq_vector_set(uint8_t entry, void (*isr)(void));
```

Gives the line interrupt or a CTC channel an interrupt routine of its own, or takes it away. Call it after `sp_irq_im2_on`, which turns these sources off and sets their entries to `sp_irq_spurious`. `sp_clock_start` ([clock.md](clock.md)) calls `sp_irq_im2_on` too.

It finds the vector table from the I register and NextReg 0xC0. With an `isr`, it sets the entry, clears the status of the source in NextReg 0xC8 or 0xC9, and enables the source in NextReg 0xC4 or 0xC5. With 0, it disables the source and puts `sp_irq_spurious` back. The other sources keep their settings. Interrupts can be on: the function turns them off while it works, and then puts them back as they were.

**Arguments**

- `entry`: `SP_IRQ_LINE` or `SP_IRQ_CTC(n)`.
- `isr`: the interrupt routine, in main memory, or 0.

**Returns** 0, or 1 when `entry` is neither the line nor a CTC channel. Nothing is changed on 1.

**Changes** the entry, NextReg 0xC4 and 0xC8 for the line or 0xC5 and 0xC9 for a CTC channel, and the NextReg selected at port 0x243B.

**Calls** `sp_irq_save`, `sp_irq_restore`, and `sp_irq_isr` by address. Link `sp_irq_isr.asm` too: it also holds `sp_irq_spurious`.

**Since** `0.5.0`

### The routine

The hardware calls `isr` itself, with no `sp_irq_isr` around it. The routine:

- saves every register that it uses, and puts them back;
- saves the NextReg number at port 0x243B, and puts it back, if it selects a NextReg there. The instruction `nextreg` does not select one;
- ends with `ei` and `reti`. In hardware IM2 mode the `reti` ends the interrupt: without it, the interrupts of lower priority stop. The line has the highest priority, then CTC channel 0 and up, then the ULA.

A routine that counts, in C with assembly inside:

```c
volatile uint8_t count;

void count_isr(void) __naked
{
__asm
    push af
    push hl
    ld hl,#_count
    inc (hl)
    pop hl
    pop af
    ei
    reti
__endasm;
}
```

A line or CTC interrupt waits while the ULA's handler runs, because that runs with interrupts off. A handler that takes long makes them late.

### The line

The line is a 9-bit number, bits 7:0 in NextReg 0x23 and bit 8 in bit 0 of NextReg 0x22. It counts as `sp_scanline_wait` does, so 192 is the line after the last ULA pixel row. The interrupt comes just before that line, at the right edge of the 256 ULA pixels of the line before it. A line that the video mode does not have gives no interrupt.

NextReg 0x22 also has the enable bits of the line (bit 1) and the ULA (bit 2, 1 = off), the same settings as in NextReg 0xC4. Set the line first and then the routine:

```c
ZXN_WRITE_REG(REG_LINE_INTERRUPT_VALUE_L, line & 0xFF);
ZXN_WRITE_REG(REG_LINE_INTERRUPT_CONTROL, line >> 8);   /* ULA on, line off for now */
sp_irq_vector_set(SP_IRQ_LINE, line_isr);
```

To move the line later, write NextReg 0x23, and when bit 8 changes write NextReg 0x22 with `RLIC_ENABLE_LINE_INTERRUPT` set.

### The CTC

The program starts the channel at its port (`SP_IO_CTC_0` in `zxn/zxn.h`, and 0x100 more for each channel after it). This one runs from the 28 MHz clock divided by 256 and then by 256, about 427 times a second:

```c
z80_outp(SP_IO_CTC_0, 0xA7);    /* interrupt on, timer, divide by 256, time constant follows, reset */
z80_outp(SP_IO_CTC_0, 0);       /* time constant: 0 is 256 */
sp_irq_vector_set(SP_IRQ_CTC(0), count_isr);
```

Bit 7 of a channel's control word and its bit in NextReg 0xC5 are one setting. A control word sent after `sp_irq_vector_set` must have bit 7 set, or the interrupt goes off. `sp_irq_vector_set(SP_IRQ_CTC(n), 0)` stops the interrupt, and the channel keeps counting.

The vector table and NextReg 0xC5 have room for 8 channels. The core can have fewer: the Next's `ports.txt` says 4, channels 0 to 3.

### Turning a source off

The hardware keeps a request that came while the source was on and has not run yet, and turning the source off does not clear it. After `sp_irq_vector_set(entry, 0)` such a request runs `sp_irq_spurious`. When a new routine is set before it has run, it runs the new routine once.

## sp_irq_save

```c
uint8_t sp_irq_save(void) __preserves_regs(b,c,d,e,iyl,iyh);
```

Disables interrupts and returns the state they were in before.

**Arguments** none.

**Returns** a value to pass to `sp_irq_restore`. Bit 0 is 1 when interrupts were enabled. It is the value z88dk's `z80_get_int_state` returns.

**Changes** interrupts are disabled.

**Keeps** BC, DE, IX and IY. A, HL and the flags can change.

The function is assembly. `sp_irq_save.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_irq_restore

```c
void sp_irq_restore(uint8_t state) __preserves_regs(a,b,c,d,e,h,l,iyl,iyh) __z88dk_fastcall;
```

Puts back the interrupt state saved by `sp_irq_save`. Interrupts are enabled only if they were enabled when `sp_irq_save` ran.

**Arguments**

- `state`: the value `sp_irq_save` returned.

**Returns** nothing.

**Changes** the interrupt enable state.

**Keeps** A, BC, DE, HL, IX and IY. The flags can change.

The function is assembly. `sp_irq_restore.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_scanline_wait

```c
void sp_scanline_wait(uint16_t line);
```

Waits until the active video line (NextReg 0x1E and 0x1F) reaches `line`. It polls the line count and returns at the first read that finds the line at or past `line` after it was before it, or after the count wrapped to 0. A poll that misses the exact line therefore does not lose a frame. If the beam is at `line` when it is called, it waits for the next frame. It works at any CPU speed and with interrupts off.

**Arguments**

- `line`: 0 to 511, and a line that the current video mode has. Lines 0 to 191 are the ULA pixel rows; `SP_FRAME_LINE` is always present. `line` is not checked: with a line the mode does not have, the function never returns.

**Returns** nothing.

**Changes** the NextReg selected at port 0x243B.

**Calls** none.

**Since** `0.1.0`

## sp_frame_wait

```c
void sp_frame_wait(uint16_t n);
```

Waits for `n` frame boundaries, where a boundary is an arrival at `SP_FRAME_LINE`. The first boundary can come at once if the beam is just before that line, so the wait is between `n - 1` and `n` frames. It works at any CPU speed and with interrupts off.

**Arguments**

- `n`: 0 to 65535. 0 returns at once.

**Returns** nothing.

**Changes** the NextReg selected at port 0x243B.

**Calls** `sp_scanline_wait`.

**Since** `0.1.0`

## sp_video_is_60hz

```c
uint8_t sp_video_is_60hz(void);
```

Tells whether the video runs at 60 Hz. It reads NextReg 0x05 bit 2. Pentagon display timing (NextReg 0x03 bits 6:4 = 100) is always 50 Hz, so the result is 0 there.

**Arguments** none.

**Returns** 1 at 60 Hz, 0 at 50 Hz.

**Changes** the NextReg selected at port 0x243B.

**Calls** none.

**Since** `0.1.0`
