/*
 * uart: byte I/O on the Next's UART.
 *
 * The Next has two UARTs, one wired to the ESP WiFi module and one to the
 * Raspberry Pi header. They share ports 0x133B (Tx and status), 0x143B
 * (Rx and baud rate) and 0x153B (select). These functions work on the UART
 * that port 0x153B has selected; after a soft reset that is the ESP UART.
 *
 * Timeouts are counted in video frames (50 or 60 per second), by watching
 * the most significant bit of the active video line (NextReg 0x1E). This
 * keeps the same real time at any CPU speed and with interrupts off.
 * Reading a NextReg writes port 0x243B, so an interrupt handler that uses
 * port 0x243B must save and restore it.
 *
 * No function here changes an MMU slot. The functions also call z88dk's
 * ZXN_READ_REG, which z88dk links in main memory unless the program
 * moves its library.
 */

#ifndef SP_UART_H
#define SP_UART_H

#include <stdint.h>
#include <stdbool.h>

/*
 * sp_uart_baud_set: set the baud rate of the selected UART.
 * Reads the video timing mode (NextReg 0x11) to find the UART clock, then
 * writes the 14-bit prescaler = clock / rate to port 0x143B as two 7-bit
 * halves. It first sets the prescaler's top bits 16:14 to 0 through port
 * 0x153B, keeping that port's UART select bit, so a value left there by
 * an earlier program does not change the rate.
 *   rate: bits per second, from clock / 16383 (about 1650 to 2015, by video
 *         mode) up to the clock.
 * Returns true when set; false when rate is 0 or the prescaler does not
 * fit 1 to 16383. Nothing is written on false.
 * Changes: ports 0x143B and 0x153B (prescaler), NextReg select port
 * 0x243B. MMU: none.
 * Calls: none.
 */
bool sp_uart_baud_set(uint32_t rate);

/*
 * sp_uart_getc: read one byte, waiting up to timeout frames for it.
 *   timeout: frames to wait. The wait is at least timeout frames and at
 *            most timeout + 1. 0 waits up to one frame.
 * Returns the byte (0 to 255), or -1 if none came in time.
 * Changes: NextReg select port 0x243B. MMU: none.
 * Calls: none.
 */
int sp_uart_getc(uint16_t timeout);

/*
 * sp_uart_putc: send one byte. Waits while the Tx buffer is full; there
 * is no timeout.
 *   c: the byte.
 * Changes: nothing. MMU: none.
 * Calls: none.
 */
void sp_uart_putc(uint8_t c);

/*
 * sp_uart_write: send len bytes from buf, as sp_uart_putc does.
 *   buf: the bytes.
 *   len: number of bytes, 0 to 65535.
 * Changes: nothing. MMU: none.
 * Calls: sp_uart_putc.
 */
void sp_uart_write(const void *buf, uint16_t len);

/*
 * sp_uart_read: read n bytes into dst.
 *   dst:     where the bytes go; room for n bytes.
 *   n:       number of bytes, 0 to 65535.
 *   timeout: frames to wait for each byte, as for sp_uart_getc.
 * Returns the number of bytes read. Less than n means a byte did not come
 * within timeout frames; the bytes before it are in dst.
 * Changes: NextReg select port 0x243B. MMU: none.
 * Calls: sp_uart_getc.
 */
uint16_t sp_uart_read(void *dst, uint16_t n, uint16_t timeout);

/*
 * sp_uart_drain: read and discard every byte in the Rx buffer. Returns
 * when the buffer is empty; bytes that keep arriving keep it running.
 * Changes: nothing. MMU: none.
 * Calls: none.
 */
void sp_uart_drain(void);

#endif
