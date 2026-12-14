# zxn

Names for Next hardware and system variables that z88dk does not give, and print control codes for `printf`.

```c
#include "zxn/zxn.h"
```

Compile with `-I` set to this repo's `src/` folder.

The folder has no functions: the header holds macros only. It works in a NEX and in a dot command.

**Since** `0.2.0`

## z88dk's names come first

`zxn.h` includes z88dk's `<arch/zxn.h>` and `<arch/zxn/sysvar.h>`. A file that includes it has all of z88dk's names for ports, NextRegs, register bits, system variables and system calls:

- ports: `__IO_NEXTREG_REG` (0x243B), `__IO_LAYER_2_CONFIG` (0x123B), `__IO_DMA` (0x6B), `__IO_SPI_DATA` (0xEB), `__IO_DIVIDE_CONTROL` (0xE3) and others, for `z80_inp`, `z80_outp` and inline assembly
- NextRegs: `REG_MMU0` to `REG_MMU7`, `REG_INTERRUPT_CONTROL`, `REG_PALETTE_CONTROL` and others, for `ZXN_READ_REG`, `ZXN_NEXTREGA` and the `nextreg` instruction
- register bits: `RIC_*`, `RI0_*`, `RPC_*`, `RDC_*`, `RL2C_*`, `RSM_*` and others
- system variables: `SYSVAR_LASTK`, `SYSVAR_FLAGS`, `SYSVAR_RAMTOP`, `SYSVAR_ATTRP` and the others in `<arch/zxn/sysvar.h>`, and their addresses as `__SYSVAR_*`, such as `__SYSVAR_ERRNR`
- esxDOS and NextZXOS calls: `__ESX_RST_SYS` (the `rst` number), `__ESX_DISK_FILEMAP`, `__ESX_M_P3DOS`, `__NEXTOS_IDE_DOS_MAPPING` and others

The library uses z88dk's name wherever z88dk has one, and `zxn.h` defines a name only where z88dk has none.

An assembly file (`.asm`) cannot include a C header. It gets z88dk's names as constants local to the file with:

```
INCLUDE "config_zxn_private.inc"
```

In that file, the names have two underscores: `__IO_NEXTREG_REG`, `__REG_MMU6`, `__REG_INTERRUPT_CONTROL`. Inline assembly in a C file (`__asm`) goes through the C preprocessor, so it can use the C names.

## Ports

| Name | Port | Use |
|---|---|---|
| `SP_IO_KEMPSTON_1` | 0x1F | Kempston joystick 1, MD pad 1 |
| `SP_IO_KEMPSTON_2` | 0x37 | Kempston joystick 2, MD pad 2 |
| `SP_IO_MOUSE_X` | 0xFBDF | Kempston mouse X |
| `SP_IO_MOUSE_Y` | 0xFFDF | Kempston mouse Y |
| `SP_IO_MOUSE_BUTTONS` | 0xFADF | Kempston mouse wheel and buttons |
| `SP_IO_UART_SELECT` | 0x153B | UART select |
| `SP_IO_CTC_0` | 0x183B | CTC channel 0 |
| `SP_IO_CTC_1` | 0x193B | CTC channel 1 |
| `SP_IO_CTC_2` | 0x1A3B | CTC channel 2 |

The mouse ports decode the high byte. In assembly, load the high byte into A and read with `in a,(n)`:

```
ld a,#SP_IO_MOUSE_X >> 8
in a,(#SP_IO_MOUSE_X & 0xFF)
```

## System variables

`SP_SYSVAR_FRAMES` reads and writes the low 16 bits of FRAMES (0x5C78), the frame counter. z88dk's `SYSVAR_FRAMES` is the whole 3-byte counter as an array.

```c
uint16_t start = SP_SYSVAR_FRAMES;
```

The ROM's IM 1 interrupt routine counts FRAMES. `sp_irq_isr` does not, so the counter stops while the IM2 mode of `sp_irq_im2_on` is on.

## Print control codes

Each macro is one `printf` call that sends a control code and its parameter bytes. What the codes do depends on the terminal driver that the program's startup (`-startup=n`) links, so check that driver before you use them. `zxn.h` includes `<stdio.h>`.

| Macro | Bytes sent |
|---|---|
| `SP_PRINT_INK(k)` | 0x10, then the character `'0' + k` |
| `SP_PRINT_PAPER(k)` | 0x11, then the character `'0' + k` |
| `SP_PRINT_FLASH(k)` | 0x12, then the byte `30 + k` |
| `SP_PRINT_FLASH_ON()` | 0x12, `'1'` |
| `SP_PRINT_FLASH_OFF()` | 0x12, `'0'` |
| `SP_PRINT_BRIGHT(k)` | 0x13, then `k` in decimal digits |
| `SP_PRINT_BRIGHT_ON()` | 0x13, `'1'` |
| `SP_PRINT_BRIGHT_OFF()` | 0x13, `'0'` |
| `SP_PRINT_AT(row, col)` | 0x16, then the bytes `col` and `row`, column first |
| `SP_PRINT_AT_STR(row, col, str)` | as `SP_PRINT_AT`, then the string `str` |

## NextReg values

- `SP_RSLS_LAYER_PRIORITY_BLEND` (0x18) and `SP_RSLS_LAYER_PRIORITY_BLEND_5` (0x1C): the two blend layer orders of NextReg 0x15 (`REG_SPRITE_LAYER_SYSTEM`) bits 4:2, (U|T) S (T|U) (B+L) and (U|T) S (T|U) (B+L-5). z88dk names the other six as `RSLS_LAYER_PRIORITY_*`. The values are in place in the register, like z88dk's.
- `SP_RDTA_PALETTE_OFFSET_SHIFT` (4): the shift of the palette offset in NextReg 0x6C (`REG_DEFAULT_TILEMAP_ATTRIBUTE`), which z88dk masks with `RDTA_PALETTE_OFFSET_MASK`.

## Sprites

- `SP_SPR_SLOT_MASK` (0x3F): the sprite slot bits of port 0x303B (`__IO_SPRITE_SLOT`).
- `SP_SPR_X_LSB(x)` and `SP_SPR_X_MSB(x)`: a 9-bit sprite X split into the low 8 bits for attribute 0 and bit 8 for bit 0 of attribute 2. The functions in `sprite` place X themselves; these are for a program that writes the attributes on its own.
