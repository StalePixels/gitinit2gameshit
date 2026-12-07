# uart

Byte input and output on the Next's UART, and its baud rate.

```c
#include "uart/uart.h"
```

Compile with `-I` set to this repo's `src/` folder.

The Next has two UARTs: one is wired to the ESP WiFi module, the other to the Raspberry Pi header. They share ports 0x133B (Tx and status), 0x143B (Rx and baud rate) and 0x153B (select). These functions work on the UART that port 0x153B has selected. After a soft reset that is the ESP UART.

Timeouts are counted in video frames (50 or 60 per second). The functions watch bit 0 of NextReg 0x1E, the most significant bit of the active video line, and count each time it falls back to 0. The time is the same at any CPU speed and with interrupts off. Reading a NextReg writes port 0x243B, so an interrupt handler that uses port 0x243B must save and restore it.

No function in this folder changes an MMU slot. The functions use z88dk's `ZXN_READ_REG`, and `sp_uart_baud_set` uses the compiler's 32-bit division. z88dk links its library in main memory unless the program moves it.

## sp_uart_baud_set

```c
bool sp_uart_baud_set(uint32_t rate);
```

Sets the baud rate of the selected UART. It reads the video timing mode (NextReg 0x11, bits 2:0) to find the UART clock, 27 000 000 to 33 000 000 Hz, and computes prescaler = clock / rate. The hardware prescaler has 17 bits. The function first writes port 0x153B with bit 4 set and bits 2:0 at 0, which sets prescaler bits 16:14 to 0, and keeps bit 6 (the UART select) as it reads it. A value left in those bits by an earlier program would otherwise change the rate. The 14-bit prescaler then goes to port 0x143B as two 7-bit halves.

**Arguments**
- `rate`: bits per second. The prescaler must come out between 1 and 16383, so the rate must be at most the clock and at least clock / 16383 (about 1650 to 2015 bits per second, by video mode).

**Returns** `true` when the rate is set; `false` when `rate` is 0 or the prescaler is out of range. On `false` nothing is written.

**Changes** ports 0x143B and 0x153B (the prescaler), the NextReg select port 0x243B. No MMU slot.

**Calls** none.

**Since** `0.1.0`

## sp_uart_getc

```c
int sp_uart_getc(uint16_t timeout);
```

Reads one byte from the selected UART, waiting for it up to `timeout` frames.

**Arguments**
- `timeout`: frames to wait, 0 to 65535. The wait is at least `timeout` frames and at most `timeout` + 1. With 0 it waits up to one frame.

**Returns** the byte, 0 to 255, or -1 when no byte came in time.

**Changes** the NextReg select port 0x243B. No MMU slot.

**Calls** none.

**Since** `0.1.0`

## sp_uart_putc

```c
void sp_uart_putc(uint8_t c);
```

Sends one byte. It waits while the Tx buffer is full; there is no timeout.

**Arguments**
- `c`: the byte.

**Returns** nothing.

**Changes** nothing.

**Calls** none.

**Since** `0.1.0`

## sp_uart_write

```c
void sp_uart_write(const void *buf, uint16_t len);
```

Sends `len` bytes from `buf`, one at a time with `sp_uart_putc`.

**Arguments**
- `buf`: the bytes.
- `len`: number of bytes, 0 to 65535.

**Returns** nothing.

**Changes** nothing.

**Calls** `sp_uart_putc`.

**Since** `0.1.0`

## sp_uart_read

```c
uint16_t sp_uart_read(void *dst, uint16_t n, uint16_t timeout);
```

Reads `n` bytes into `dst`. It stops early when a byte does not come in time.

**Arguments**
- `dst`: where the bytes go, with room for `n` bytes.
- `n`: number of bytes, 0 to 65535.
- `timeout`: frames to wait for each byte, as for `sp_uart_getc`.

**Returns** the number of bytes read. Less than `n` means a byte did not come within `timeout` frames; the bytes before it are in `dst`.

**Changes** the NextReg select port 0x243B. No MMU slot.

**Calls** `sp_uart_getc`.

**Since** `0.1.0`

## sp_uart_drain

```c
void sp_uart_drain(void);
```

Reads and discards every byte in the Rx buffer. It returns when the buffer is empty, so bytes that keep arriving keep it running.

**Arguments** none.

**Returns** nothing.

**Changes** nothing.

**Calls** none.

**Since** `0.1.0`
