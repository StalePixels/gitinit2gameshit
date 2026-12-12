# sound

A sample player. It plays 8-bit unsigned samples from a physical address to a DAC port. The zxnDMA sends one sample at each tick of its prescaler, in burst mode, so the CPU runs while a sample plays.

```c
#include "sound/sound.h"
```

Compile with `-I` pointing at this repo's `src/` folder.

`sp.py snd convert` turns a WAV file into samples in this format ([tools.md](tools.md#sppy-snd)).

## Core

The folder needs core 3.03.03 or newer, which has the zxnDDMA with full addresses. `sound.h` stops the build with `#error` unless the project requires that core: run `sp.py core set 3.03.03` in the project ([tools.md](tools.md#sppy-core-set)). A build by hand passes `-DSP_CORE_REQUIRED=0x030303`.

## Hardware

The Next has four 8-bit DACs, A to D. A and B go to the left channel, C and D to the right. NextReg 0x08 bit 3 turns all four on. Each DAC answers on the ports of several Spectrum sound devices, and the DACs decode only the low byte of the port (`tbblue/docs/extra-hw/io-port-system/ports.txt`). z88dk names the ports in `config_zxn.h`:

| Port | z88dk name | DACs |
|---|---|---|
| 0xDF | `__IO_DAC_SPECDRUM`, `__IO_DAC_M0` | A and D (mono) |
| 0xFB | `__IO_SOUNDRIVE_R_D2` | A and D (mono) |
| 0xB3 | | B and C (mono) |
| 0x1F | `__IO_DAC_L1`, `__IO_SOUNDRIVE_L_B` | A |
| 0xF1 | `__IO_SOUNDRIVE_L_A2` | A |
| 0x3F | `__IO_DAC_PROFI_L` | A |
| 0x0F | `__IO_DAC_L0`, `__IO_DAC_COVOX_L`, `__IO_SOUNDRIVE_L_A` | B |
| 0xF3 | `__IO_SOUNDRIVE_L_B2` | B |
| 0x4F | `__IO_DAC_R0`, `__IO_DAC_COVOX_R`, `__IO_SOUNDRIVE_R_C` | C |
| 0xF9 | `__IO_SOUNDRIVE_R_C2` | C |
| 0x5F | `__IO_DAC_R1`, `__IO_DAC_PROFI_R`, `__IO_SOUNDRIVE_R_D` | D |

NextRegs 0x82 to 0x85, the internal port decoding enables, turn each group of these ports on and off (`registers.txt`). Their reset value turns all of them on.

The player sends the samples with the zxnDMA (`zxnDDMA/zxnddma.gde`, "Timed copying, for sound"). Port A is memory at a full (physical) address, counting up: commands 0xD7 and 0xDF bit 0 (`zxnddma.gde`, "Full addresses"), so the samples need no MMU slot. Port B is the DAC port, I/O at a fixed address. Both have a cycle length of 2. Port B has the prescaler, which sets the rate: 875 kHz divided by the prescaler, in samples a second, at every CPU speed. The transfer runs in burst mode: the zxnDMA gives the bus back to the CPU between samples. It stops at the end of the block.

With hardware IM2 on (NextReg 0xC0 bit 0), the zxnDMA waits while an interrupt chosen in NextRegs 0xCC to 0xCE is pending (`zxnddma.gde`, "Important notes", note 10). With those bits clear, no interrupt holds it back.

A RAM address is a physical page, as the MMU registers take it (`mem.md`, "Page numbers and `dotn`"), and an offset from the start of that page. Byte `ofs` of page `p` is physical `0x40000 + p * 0x2000 + ofs`, which `SP_SND_PAGE_ADDR(p, ofs)` gives. Pages are next to each other in physical memory, so a sample can run on over the pages after `p`.

```c
#define SP_SND_CLOCK 875000UL
#define SP_SND_PRESCALER(hz) ((uint8_t)((SP_SND_CLOCK + (hz) / 2) / (hz)))
```

`SP_SND_PRESCALER(hz)` is the prescaler of the rate nearest to `hz`, for `hz` from 3425 to 875000. For example `SP_SND_PRESCALER(7042)` is 124, which plays at 7056 samples a second.

## The zxnDMA and the other functions

One sample plays at a time. While it plays, the zxnDMA is busy with it and in physical mode, and stays in physical mode after the last sample. `sp_dma_copy`, `sp_dma_fill` and the zxnDMA functions of the `layer2` folder do not send the reset command 0xC3, which turns physical mode off, so they need the zxnDMA in its normal mode.

`sp_snd_pause` and `sp_snd_stop` stop the zxnDMA and send 0xC3 (`zxnddma.gde`, "What $C3 Reset clears"). The zxnDMA is then back in its normal mode with Z80 addresses, and the framework's other zxnDMA functions work straight after them. `sp_snd_pause` keeps the place of the sample, from the zxnDMA's byte counter, and `sp_snd_resume` plays the rest.

## Rules for the caller

- No interrupt routine may program the zxnDMA while `sp_snd_play`, `sp_snd_pause`, `sp_snd_resume` or `sp_snd_playing` runs. Each sends a sequence of bytes to port 0x6B, and `sp_snd_pause` and `sp_snd_playing` read the zxnDMA back.
- A sample at physical pages 10, 11 or 14 (16K bank 5 and the first half of bank 7) is read from the SRAM under the block RAM, not from what the CPU sees there (`mem.md`, "Banks 5 and 7: block RAM over SRAM").
- The functions leave interrupts as they are.

## Checks and the caller

`sp_snd_play` does nothing when `len` is 0. Nothing else is checked: not the address, not the port, not the prescaler.

## File lists

Each function has a list of its own beside its source, for example `src/sound/sp_snd_play.lst` ([tools.md](tools.md#file-lists)). Its `@` line brings `sp_snd_state` and puts it in main memory. `sp.py lib add` writes that line.

## sp_snd_state

```c
extern uint16_t sp_snd_port;
extern uint8_t  sp_snd_prescaler;
extern uint8_t  sp_snd_state;
extern uint32_t sp_snd_addr;
extern uint16_t sp_snd_left;
```

The state of the player, in `sp_snd_state.c`. `sp_snd_init` sets `sp_snd_port` and `sp_snd_prescaler`, which `sp_snd_play` sends to the zxnDMA. `sp_snd_state` is one of:

- `SP_SND_IDLE` (0): no sample was started, the last one was stopped, or `sp_snd_pause` or `sp_snd_playing` found that it had ended.
- `SP_SND_PLAYING` (1): `sp_snd_play` or `sp_snd_resume` started a sample.
- `SP_SND_PAUSED` (2): `sp_snd_pause` stopped a sample with samples left.

`sp_snd_addr` and `sp_snd_left` are the physical address and the length that `sp_snd_play` was given. `sp_snd_pause` moves them on past the samples already sent.

It holds no code. The functions that use it can be in a bank.

**Links in** main memory.

**Changes** nothing.

**Calls** none.

**Since** `0.2.0`

## sp_snd_init

```c
void sp_snd_init(uint16_t port, uint8_t prescaler);
```

Turns the DACs on: it sets NextReg 0x08 bit 3 and keeps the other bits. Sets the port and the prescaler that `sp_snd_play` uses. A sample that is playing keeps the port and the prescaler it started with.

**Arguments**

- `port`: the DAC port, a 16-bit I/O address. The DACs decode only the low byte: see [Hardware](#hardware).
- `prescaler`: 1-255. The rate is 875 kHz divided by `prescaler`. `SP_SND_PRESCALER(hz)` gives it for a rate.

**Returns** nothing.

**Changes** NextReg 0x08 bit 3, the NextReg selected at port 0x243B, `sp_snd_port` and `sp_snd_prescaler`. No MMU slot.

**Calls** `sp_snd_state`.

**Since** `0.2.0`

## sp_snd_play

```c
void sp_snd_play(uint32_t addr, uint16_t len) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Stops the zxnDMA, resets it (0xC3), and plays `len` samples from physical address `addr` to `sp_snd_port`, at the rate of `sp_snd_prescaler`. It returns as soon as the sample has started. A sample that was playing stops.

**Arguments**

- `addr`: physical address of the first sample, 0 to 0x3FFFFF. A sample in RAM page `p` at offset `ofs` is `SP_SND_PAGE_ADDR(p, ofs)`.
- `len`: number of samples, 1-65535. 0 does nothing: no transfer, and the state stays as it was.

**Returns** nothing.

**Changes** the zxnDMA registers, `sp_snd_state` (`SP_SND_PLAYING`), `sp_snd_addr` and `sp_snd_left`. The zxnDMA stays in physical mode. No MMU slot.

**Keeps** IX and IY. A, BC, DE, HL and the flags change.

The function is assembly. `sp_snd_play.c` also holds it in C, commented out, for reference.

**Calls** `sp_snd_state`.

**Since** `0.2.0`

## sp_snd_stop

```c
void sp_snd_stop(void) __preserves_regs(b,d,e,h,l,iyl,iyh);
```

Stops the zxnDMA and resets it (0xC3). A paused sample is forgotten.

**Returns** nothing.

**Changes** the zxnDMA registers and `sp_snd_state` (`SP_SND_IDLE`). The zxnDMA is in its normal mode afterwards. No MMU slot.

**Keeps** B, DE, HL, IX and IY. A, C and the flags change.

The function is assembly. `sp_snd_stop.c` also holds it in C, commented out, for reference.

**Calls** `sp_snd_state`.

**Since** `0.2.0`

## sp_snd_pause

```c
void sp_snd_pause(void) __preserves_regs(iyl,iyh);
```

Stops the zxnDMA. When the state is `SP_SND_PLAYING`, it reads the zxnDMA's byte counter (read mask 0x06, `zxnddma.gde`, "Reading back"), which gives the samples sent. With samples left, it moves `sp_snd_addr` and `sp_snd_left` on past those sent and sets the state to `SP_SND_PAUSED`; otherwise the sample has ended and the state becomes `SP_SND_IDLE`. In every state it then resets the zxnDMA (0xC3).

**Returns** nothing.

**Changes** the zxnDMA registers, the zxnDMA read mask, `sp_snd_state`, `sp_snd_addr` and `sp_snd_left`. The zxnDMA is in its normal mode afterwards. No MMU slot.

**Keeps** IX and IY. A, BC, DE, HL and the flags change.

The function is assembly. `sp_snd_pause.c` also holds it in C, commented out, for reference.

**Calls** `sp_snd_state`.

**Since** `0.2.0`

## sp_snd_resume

```c
void sp_snd_resume(void) __preserves_regs(iyl,iyh);
```

When the state is `SP_SND_PAUSED`, plays the rest of the sample with `sp_snd_play(sp_snd_addr, sp_snd_left)`, at the port and the prescaler that `sp_snd_state` holds now. In any other state it does nothing.

**Returns** nothing.

**Changes** what `sp_snd_play` changes, when the state is `SP_SND_PAUSED`.

**Keeps** IX and IY. A, BC, DE, HL and the flags change.

The function is assembly. `sp_snd_resume.c` also holds it in C, commented out, for reference.

**Calls** `sp_snd_play`, `sp_snd_state`.

**Since** `0.2.0`

## sp_snd_playing

```c
uint8_t sp_snd_playing(void) __preserves_regs(b,d,e,h,iyl,iyh);
```

Finds out whether a sample is playing. When the state is `SP_SND_PLAYING`, it reads the zxnDMA status byte (command 0xBF): bit 5 is 1 until the end of the block. At the end it sets the state to `SP_SND_IDLE`.

**Returns** 1 when the state is `SP_SND_PAUSED`, or `SP_SND_PLAYING` and the zxnDMA has not reached the end of the sample. 0 otherwise.

**Changes** `sp_snd_state` at the end of a sample. No MMU slot.

**Keeps** B, DE, H, IX and IY. A, C, L and the flags change.

The function is assembly. `sp_snd_playing.c` also holds it in C, commented out, for reference.

**Calls** `sp_snd_state`.

**Since** `0.2.0`
