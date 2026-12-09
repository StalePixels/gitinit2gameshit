#include <arch/zxn.h>
#include <z80.h>
#include "uart/uart.h"
#include "zxn/zxn.h"

/* UART clock for each video timing mode, NextReg 0x11 bits 2:0 */
static const uint32_t clocks[8] = {
    CLK_28_0, CLK_28_1, CLK_28_2, CLK_28_3, CLK_28_4, CLK_28_5, CLK_28_6, CLK_28_7
};

bool sp_uart_baud_set(uint32_t rate)
{
    uint32_t prescaler;

    if (!rate) return false;

    prescaler = clocks[ZXN_READ_REG(REG_VIDEO_TIMING) & 7] / rate;
    if (!prescaler || prescaler > 0x3FFFUL) return false;

    /* Port 0x153B: keep the UART select (bit 6) and set prescaler bits
       16:14 to 0 (bit 4 says they are written). */
    z80_outp(SP_IO_UART_SELECT, (z80_inp(SP_IO_UART_SELECT) & 0x40) | 0x10);
    IO_UART_BAUD_RATE = (uint8_t)(prescaler & 0x7F);
    IO_UART_BAUD_RATE = (uint8_t)((prescaler >> 7) & 0x7F) | 0x80;

    return true;
}
