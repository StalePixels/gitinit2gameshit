# ay

Register writes to the Next's three AY sound chips: choose a chip, write a register, and silence all three.

```c
#include "ay/ay.h"
```

Compile with `-I` set to this repo's `src/` folder.

Plain C. No function in this folder changes an MMU slot. The functions work in a NEX and in a dot command, on core 3.01 and later. To play music, use the [tracker](tracker.md) folder.

## Hardware

- Port 0xFFFD: a write with bits 7:5 at 0 chooses a register of the chosen chip. A write with bits 7 and 4:2 at 1 chooses a chip, and turns its left side (bit 6) and right side (bit 5) on or off.
- Port 0xBFFD: writes the chosen register.
- NextReg 0x08 bit 1: turbosound. With it off, the hardware ignores the choice of a chip, and every write goes to the chip that was chosen before. No function here changes it.

To use chips 1 and 2, turn turbosound on first:

```c
#include <arch/zxn.h>

ZXN_WRITE_REG(REG_PERIPHERAL_3, ZXN_READ_REG(REG_PERIPHERAL_3) | RP3_ENABLE_TURBOSOUND);
```

## A tone

```c
sp_ay_chip(0);
sp_ay_write(0, 0xFC);       /* the period of channel A, low byte */
sp_ay_write(1, 0x00);       /* and its high 4 bits */
sp_ay_write(7, 0x3E);       /* tone on for channel A, all else off */
sp_ay_write(8, 15);         /* the volume of channel A */
```

## The tracker and interrupts

The chosen chip and the chosen register are one state of the hardware that the whole program shares. The functions do not disable interrupts.

- **With `tracker`:** `sp_trk_tick` writes all three chips in every tick, and leaves chip 2 chosen. Nothing else may write them, so do not call these functions while the interrupt calls `sp_trk_frame`. Sound effects go in `sp_trk_chip` ([tracker.md](tracker.md)). Before the interrupt is installed and after it is removed, the functions are free to use, for example `sp_ay_silence` at the end of a program.
- **With an interrupt of the program that writes the AY:** the interrupt can come between the choice of a chip or a register and the write. Write the chips only in the interrupt. Where the rest of the program must write them too, it turns interrupts off around `sp_ay_chip` and all the writes that belong to it, for example with `sp_irq_save` and `sp_irq_restore` ([irq.md](irq.md)). Each side calls `sp_ay_chip` before its first write.

## Checks and the caller

No argument is checked.

## sp_ay_chip

```c
void sp_ay_chip(uint8_t chip);
```

Chooses the chip that `sp_ay_write` writes, and turns both its sides, left and right, on. The chip stays chosen until the next call.

**Arguments**
- `chip`: 0 to 2.

**Returns** nothing.

**Changes** the chip chosen at port 0xFFFD.

**Calls** none.

**Since** `0.5.0`

## sp_ay_write

```c
void sp_ay_write(uint8_t reg, uint8_t value);
```

Writes a register of the chosen chip.

**Arguments**
- `reg`: 0 to 15. A higher number is not handled: it can choose another chip.
- `value`: the byte. A write to register 13 starts the envelope again.

**Returns** nothing.

**Changes** the register, and the register chosen at port 0xFFFD.

**Calls** none.

**Since** `0.5.0`

## sp_ay_silence

```c
void sp_ay_silence(void);
```

Sets the three volumes of each chip to 0, and turns tone and noise off on every channel (register 7 = 0x3F). The other registers stay. Chip 0 is chosen at the end, and both sides of every chip are on. With turbosound off, it silences only the chip that was chosen before.

**Arguments** none.

**Returns** nothing.

**Changes** registers 7 to 10 of each chip, and the chip and register chosen at port 0xFFFD.

**Calls** `sp_ay_chip`, `sp_ay_write`.

**Since** `0.5.0`
