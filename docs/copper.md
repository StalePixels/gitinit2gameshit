# copper

The copper is the Next's display coprocessor. It runs a list of instructions in its own memory, in step with the video beam, and writes NextRegs at chosen screen positions. This folder builds copper instructions, writes them into copper memory and sets the copper's run mode.

```c
#include "copper/copper.h"
```

Compile with `-I` pointing at this repo's `src/` folder.

## Hardware

- NextReg 0x61: copper memory address, bits 7:0.
- NextReg 0x62: run mode in bits 7:6, copper memory address bits 10:8 in bits 2:0. It can be read back.
- NextReg 0x63: copper memory data, 16 bits written as two bytes. The first byte is held, and both bytes go into copper memory together at the second write. The address then moves on by 2.
- NextReg 0x64: vertical line offset (see [Line numbers](#line-numbers)).

The copper guide in the NextZXOS distribution, `docs/extra-hw/copper/COPPER-v0.1c.TXT`, has the full timing tables. `docs/extra-hw/io-port-system/registers.txt` describes the NextRegs.

MMU slots: no function here changes an MMU slot. No function calls another library function.

## Instructions

Copper memory holds `SP_COPPER_SIZE` (1024) instructions of 16 bits, high byte first. The copper runs them one after the other from its program counter. After instruction 1023 it goes on at instruction 0, so a list with no end runs round and round.

| Macro | Hardware word | What it does |
|---|---|---|
| `SP_COPPER_WAIT(line, h)` | `1HHHHHHV VVVVVVVV` | Waits until the video line is `line` (0-511) and the horizontal position is at least `h` (0-63). |
| `SP_COPPER_MOVE(reg, value)` | `0RRRRRRR DDDDDDDD` | Writes `value` to NextReg `reg`. Only NextRegs 0x00 to 0x7F can be written. |
| `SP_COPPER_NOOP` | `0x0000` | Does nothing for one copper clock. No register is written. |
| `SP_COPPER_HALT` | `0xFFFF` | A wait for line 511, position 63, which never comes. It ends a list. |

A list in Z80 memory is an array of `uint16_t`, one per instruction, in the byte order of copper memory: the high byte of the hardware word is the first byte, so it is the low byte of the `uint16_t`. The macros give that form. Build every instruction with them, not from the hardware word.

A wait compares the line for an exact match. When the list waits for a line that has already passed in this frame, the copper waits until that line comes in the next frame. Waits must therefore go down the screen in order. The horizontal compare is "at least", so a wait for a position that has already passed on the right line goes straight on. A wait for a line or a position that the video timing does not have stops the list.

## Screen positions

The horizontal position counts in steps of 8 pixels of the 256-pixel ULA area. Position 0 is the first pixel of the ULA area, and position 32 is the first pixel of the right border. The highest position depends on the video timing: 52, 54 or 55. The compare ends a few copper clocks early, so a MOVE straight after a wait changes the register before the pixel at that position is shown.

The left border of a screen row comes at the end of the line before it, after the blanking. Positions 38 to 48 are in the blanking in every video timing. To change a register for the whole width of a row, left border included, wait on the line before the row at one of those positions.

## Line numbers

Line 0 is ULA pixel row 0, and the line one pixel below the ULA area is 192. Lines above the ULA area are at the end of the frame: the last line of the frame is the line just above row 0. The number of lines in a frame is 261, 262, 311, 312 or 320, set by the machine timing, 50 or 60 Hz and VGA or HDMI.

NextReg 0x64 adds an offset to the line count of the copper, the line interrupt and the active line count (NextRegs 0x1E and 0x1F). With an offset of 32, line 0 is the top row of the tilemap and sprite area, 32 lines above the ULA area, and the rows of that area are lines 0 to 255. A change of offset takes effect when the beam reaches ULA row 0, so it can take up to one frame.

## Run modes

The run mode is NextReg 0x62 bits 7:6. `sp_copper_mode` writes it.

| Mode | Value | What it does |
|---|---|---|
| `SP_COPPER_STOP` | 0x00 | Stops the copper. The program counter is kept. This is the mode after a reset. |
| `SP_COPPER_RESET` | 0x40 | Sets the program counter to 0 and runs. |
| `SP_COPPER_START` | 0x80 | Runs from the kept program counter. |
| `SP_COPPER_FRAME` | 0xC0 | Sets the program counter to 0 and runs, and sets it to 0 again at line 0, position 0 of every frame. |

The mode changes only when a different mode is written. Writing the mode that the copper already has does nothing. To start a list again from instruction 0 in `SP_COPPER_RESET` or `SP_COPPER_FRAME` mode, write `SP_COPPER_STOP` first.

A list for `SP_COPPER_FRAME` mode runs once per frame from instruction 0 and ends with `SP_COPPER_HALT`. The copper restarts it at line 0, position 0, which is after the left border of row 0. The left border of row 0 therefore shows what the list set last in the frame before.

## Changing a list every frame

Instructions written while the copper runs are safe one instruction at a time: `sp_copper_load` writes each one with NextReg 0x63, so the copper never runs half of an old instruction and half of a new one.

Which frame shows a change is a matter of timing. The copper runs the instructions in copper memory at the moment it reaches them. When the program writes the instructions for a line before the copper reaches that line in a frame, the frame shows the new list from that line down and the old list above it. To change the whole list for one frame and the next:

1. Build the new list in Z80 memory.
2. Wait until the copper has finished the list for this frame: the beam is below the last line that the list waits for. `sp_scanline_wait` in [irq.md](irq.md) waits for a line of the active line count, which uses the same line numbers as the copper, NextReg 0x64 offset included.
3. Load the list with `sp_copper_load`. The load must end before the copper starts the list again at line 0 of the next frame. The lines left between the end of the list and the end of the frame depend on the video timing.

## Rules for the caller

- No function checks its arguments.
- A dot command that uses the copper stops it, or puts back the mode it found (NextReg 0x62 bits 7:6), before it returns. It also puts back every NextReg that its lists write. Copper memory keeps its contents.

## sp_copper_load

```c
void sp_copper_load(uint16_t index, const uint16_t *list, uint16_t count) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Writes `count` instructions from `list` into copper memory, starting at instruction `index`. It sets the copper memory address with NextRegs 0x61 and 0x62, and keeps the run mode in NextReg 0x62 bits 7:6 as it reads it. So a running copper is not stopped or restarted. Each instruction goes in with NextReg 0x63.

It does not wait for any screen position. See [Changing a list every frame](#changing-a-list-every-frame).

**Arguments**

- `index`: the first instruction to write, 0-1023.
- `list`: the instructions, built with the `SP_COPPER_` macros.
- `count`: number of instructions, 0-65535. 0 writes nothing. Writes past instruction 1023 go on at instruction 0.

**Returns** nothing.

**Changes** copper memory, NextReg 0x61, NextReg 0x62 bits 2:0, and the NextReg selected at port 0x243B.

**Keeps** IX and IY. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_copper_load.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_copper_mode

```c
void sp_copper_mode(uint8_t mode);
```

Writes `mode` to NextReg 0x62. See [Run modes](#run-modes).

**Arguments**

- `mode`: `SP_COPPER_STOP`, `SP_COPPER_RESET`, `SP_COPPER_START` or `SP_COPPER_FRAME`. Only bits 7:6 are used.

**Returns** nothing.

**Changes** NextReg 0x62. Its copper memory address bits 10:8 become 0.

**Calls** none.

**Since** `0.1.0`
