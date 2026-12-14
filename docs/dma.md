# dma

Functions that copy and fill memory with the zxnDMA.

Include the header with `-I` pointing at this repo's `src/` folder:

```c
#include "dma/dma.h"
```

## Hardware

The zxnDMA at port 0x6B. Each function sends a DMA program to the port: the fixed bytes with OTIR from a table in the function, and the addresses and the length from its arguments with OUT. The program sets port A and port B as memory with a cycle length of 2, uses continuous mode, and stops at the end of the block. In continuous mode the DMA holds the CPU until the transfer is complete. After the program, the function reads the DMA status byte (command 0xBF) until bit 5 is 0, which means the end of the block. So the transfer has finished when the function returns, also when the DMA takes the bus some instructions after the program is sent. The caller can change an MMU slot or the port 0x123B mapping straight after the call.

`sp_l2_256_blit16_dma`, `sp_l2_256_blit16_dma_lg`, `sp_l2_320_blit16_dma`, `sp_l2_320_rect_fill_dma` and `sp_l2_320_col_fill_dma` in the `layer2` folder also program the zxnDMA. They send their own program and do not call these functions. See their sections in [layer2.md](layer2.md#sp_l2_256_blit16_dma).

## Checks and the caller

Each function checks only that `len` is not 0, and returns `SP_DMA_EINVAL` without a transfer when it is. The addresses are not checked: the caller keeps `src`, `dst` and the `len` bytes after each in the memory it means to read and write. Both addresses count up, so in `sp_dma_copy` a `dst` that lies after `src` and inside the source block reads bytes the copy has already written.

## Rules for the caller

- Interrupts are disabled while the program is sent, the transfer runs and the function waits for the end of the block. The saved interrupt state is then restored.
- Addresses are 16-bit CPU addresses. The DMA's memory accesses are decoded in the same way as the CPU's. The DMA therefore sees memory as the MMU slots, DivMMC and the port 0x123B Layer 2 mapping show it at the time of the call.
- No function changes an MMU slot.
- `sp_dma_fill` keeps its fill value in a static byte. When `sp_l2_clear` or a per-mode clear function of the `layer2` folder (`sp_l2_256_clear`, `sp_l2_320_clear`, `sp_l2_640_clear`) calls it, that byte must not be in the memory where Layer 2 is mapped. That is 0x0000-0x3FFF for a NEX, and the 8K of MMU slot `SP_L2_MMU_SLOT` for a dot command built with `-Ddotn` or any build with `-DSP_L2_IRQ_ON`. See the `layer2` docs.

Return values: `SP_DMA_OK` (0) and `SP_DMA_EINVAL` (1, an argument is out of range).

## sp_dma_copy

```c
uint8_t sp_dma_copy(const void *src, void *dst, uint16_t len) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Copies `len` bytes from `src` to `dst`. Both addresses count up.

**Arguments**
- `src`: address of the first byte to read.
- `dst`: address of the first byte to write.
- `len`: number of bytes, 1-65535. 0 is refused.

**Returns** `SP_DMA_OK`, or `SP_DMA_EINVAL` if `len` is 0. In that case there is no transfer.

**Changes** the zxnDMA registers.

**Keeps** IX and IY. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_dma_copy.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_dma_fill

```c
uint8_t sp_dma_fill(void *dst, uint16_t len, uint8_t value) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Writes `value` to `len` bytes, from `dst` upwards. The DMA reads the value from a static byte in this file, not from the stack.

**Arguments**
- `dst`: address of the first byte to write.
- `len`: number of bytes, 1-65535. 0 is refused.
- `value`: the byte to write, 0-255.

**Returns** `SP_DMA_OK`, or `SP_DMA_EINVAL` if `len` is 0. In that case there is no transfer.

**Changes** the zxnDMA registers and the function's static fill byte.

**Keeps** IX and IY. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_dma_fill.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`
