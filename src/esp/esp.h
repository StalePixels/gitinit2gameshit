/*
 * esp: AT commands to the ESP8266 WiFi module, through the UART.
 *
 * The module must be on the selected UART (the ESP UART, see uart/uart.h)
 * and the UART must be at the module's baud rate (sp_uart_baud_set).
 * The command forms here are those of AT firmware 1.1.0.0 and later.
 *
 * Timeouts are in video frames and apply to each byte: a timeout is the
 * longest silence allowed between two bytes of a reply, not the time for
 * the whole reply. A connect can be silent for several seconds before its
 * answer comes, so give it a timeout to match.
 *
 * No function here changes an MMU slot. The functions also call z88dk's
 * strlen, strcmp, utoa and ZXN_READ_REG, which z88dk links in main
 * memory unless the program moves its library.
 */

#ifndef SP_ESP_H
#define SP_ESP_H

#include <stdint.h>

/* Results of sp_esp_at_wait_ok and the functions built on it */
#define SP_ESP_OK       0   /* a line "OK" or "SEND OK" */
#define SP_ESP_ERROR    1   /* a line "ERROR" */
#define SP_ESP_FAIL     2   /* a line "FAIL" or "SEND FAIL" */
#define SP_ESP_TIMEOUT  3   /* no byte within the timeout */

/*
 * sp_esp_at_send: send the command line "AT" + cmd + CR LF.
 * It does not read the reply.
 *   cmd: the text after "AT", for example "+CIPMODE=1"; "" sends "AT".
 * Changes: nothing. MMU: none.
 * Calls: sp_uart_write, sp_uart_putc.
 */
void sp_esp_at_send(const char *cmd);

/*
 * sp_esp_at_wait_ok: read reply lines until a final one.
 * The final lines are "OK", "SEND OK", "ERROR", "FAIL" and "SEND FAIL",
 * each a whole line. CR bytes are ignored and LF ends a line. Lines that
 * only contain one of these words, such as "Link type ERROR" or
 * "CONNECT FAIL", are not final: the module sends its final line after
 * them. Echoed command lines and other lines are read and dropped.
 *   timeout: frames to wait for each byte (see sp_uart_getc).
 * Returns SP_ESP_OK, SP_ESP_ERROR, SP_ESP_FAIL or SP_ESP_TIMEOUT.
 * Bytes after the final line stay in the Rx buffer.
 * Changes: NextReg select port 0x243B. MMU: none.
 * Calls: sp_uart_getc.
 */
uint8_t sp_esp_at_wait_ok(uint16_t timeout);

/*
 * sp_esp_alive: check that the module answers commands.
 * Empties the Rx buffer, sends "AT" and waits for the result. A module in
 * transparent passthrough takes "AT" as data and gives no answer, so the
 * result is SP_ESP_TIMEOUT; sp_esp_close brings it back to commands.
 *   timeout: frames to wait for each byte.
 * Returns as sp_esp_at_wait_ok.
 * Changes: NextReg select port 0x243B. MMU: none.
 * Calls: sp_uart_drain, sp_esp_at_send, sp_esp_at_wait_ok, sp_uart_write,
 *        sp_uart_putc, sp_uart_getc.
 */
uint8_t sp_esp_alive(uint16_t timeout);

/*
 * sp_esp_tcp_open: open a TCP link in single-link mode with
 * AT+CIPSTART="TCP","<host>",<port> and wait for the result.
 *   host:    a host name or an IPv4 address; it must not contain '"' or
 *            '\'. The module takes a command line of at most 128 bytes.
 *   port:    1 to 65535. Not checked: 0 is sent as it is.
 *   timeout: frames to wait for each byte.
 * Returns as sp_esp_at_wait_ok. On a refused connect the module sends
 * "CLOSED" after "ERROR"; that line stays in the Rx buffer.
 * Changes: NextReg select port 0x243B. MMU: none.
 * Calls: sp_uart_write, sp_uart_putc, sp_esp_at_wait_ok, sp_uart_getc.
 */
uint8_t sp_esp_tcp_open(const char *host, uint16_t port, uint16_t timeout);

/*
 * sp_esp_passthrough_start: put the open link into transparent
 * passthrough. Sends AT+CIPMODE=1, then AT+CIPSEND with no argument,
 * then waits for the '>' prompt. After it every byte sent to the UART
 * goes to the remote end and every byte from it comes back, until
 * sp_esp_close. Needs single-link mode (AT+CIPMUX=0) and an open link.
 *   timeout: frames to wait for each byte.
 * Returns SP_ESP_OK at the prompt; the result of the first command that
 * did not answer OK; or SP_ESP_TIMEOUT when the prompt does not come
 * within timeout frames or 255 other bytes.
 * Changes: NextReg select port 0x243B. MMU: none.
 * Calls: sp_esp_at_send, sp_esp_at_wait_ok, sp_uart_write, sp_uart_putc,
 *        sp_uart_getc.
 */
uint8_t sp_esp_passthrough_start(uint16_t timeout);

/*
 * sp_esp_close: leave transparent passthrough and close the link.
 * Waits 4 frames with nothing sent, sends "+++", waits 60 frames (over
 * 1 second at 50 or 60 Hz) and empties the Rx buffer; the module takes
 * "+++" as the end of passthrough only with these quiet times around it.
 * Then sends AT+CIPMODE=0 and AT+CIPCLOSE. Safe to call when the module
 * is not in passthrough: the firmware drops the "+++" before the next
 * "AT".
 *   timeout: frames to wait for each byte of each command's reply.
 * Returns the result of AT+CIPCLOSE: SP_ESP_OK when a link was closed,
 * SP_ESP_ERROR when no link was open.
 * Changes: NextReg select port 0x243B. MMU: none.
 * Calls: sp_esp_at_send, sp_esp_at_wait_ok, sp_uart_write, sp_uart_putc,
 *        sp_uart_getc, sp_uart_drain.
 */
uint8_t sp_esp_close(uint16_t timeout);

#endif
