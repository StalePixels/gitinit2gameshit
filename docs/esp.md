# esp

AT commands to the ESP8266 WiFi module, through the UART: check the module, open a TCP link, put it into transparent passthrough, and close it.

```c
#include "esp/esp.h"
```

Compile with `-I` set to this repo's `src/` folder. This folder needs the `uart` folder.

The module must be on the selected UART (the ESP UART, see [uart](uart.md)), and the UART must run at the module's baud rate (`sp_uart_baud_set`). The command forms are those of the ESP8266 AT firmware 1.1.0.0 and later.

Timeouts are in video frames and apply to each byte. A timeout is the longest silence allowed between two bytes of a reply, not the time for the whole reply. A connect can be silent for several seconds before its answer comes, so give it a timeout to match.

No function in this folder changes an MMU slot. The functions use z88dk's `strlen`, `strcmp`, `utoa` and `ZXN_READ_REG`, which z88dk links in main memory unless the program moves its library.

Results:

| Name | Value | Meaning |
|---|---|---|
| `SP_ESP_OK` | 0 | a line `OK` or `SEND OK` |
| `SP_ESP_ERROR` | 1 | a line `ERROR` |
| `SP_ESP_FAIL` | 2 | a line `FAIL` or `SEND FAIL` |
| `SP_ESP_TIMEOUT` | 3 | no byte within the timeout |

## sp_esp_at_send

```c
void sp_esp_at_send(const char *cmd);
```

Sends the command line `AT` + `cmd` + CR LF. It does not read the reply.

**Arguments**
- `cmd`: the text after `AT`, for example `"+CIPMODE=1"`. `""` sends `AT`.

**Returns** nothing.

**Changes** nothing.

**Calls** `sp_uart_write`.

**Since** `0.1.0`

## sp_esp_at_wait_ok

```c
uint8_t sp_esp_at_wait_ok(uint16_t timeout);
```

Reads reply lines until a final one. The final lines are `OK`, `SEND OK`, `ERROR`, `FAIL` and `SEND FAIL`, each as a whole line. CR bytes are ignored and LF ends a line. A line that only contains one of these words, such as `Link type ERROR` or `CONNECT FAIL`, is not final: the module sends its final line after it. Echoed command lines and all other lines are read and dropped. Bytes after the final line stay in the Rx buffer.

**Arguments**
- `timeout`: frames to wait for each byte, 0 to 65535 (see `sp_uart_getc`).

**Returns** `SP_ESP_OK`, `SP_ESP_ERROR`, `SP_ESP_FAIL` or `SP_ESP_TIMEOUT`.

**Changes** The NextReg select port 0x243B. No MMU slot.

**Calls** `sp_uart_getc`.

**Since** `0.1.0`

## sp_esp_alive

```c
uint8_t sp_esp_alive(uint16_t timeout);
```

Checks that the module answers commands. It empties the Rx buffer, sends `AT` and waits for the result. A module in transparent passthrough takes `AT` as data and does not answer, so the result is `SP_ESP_TIMEOUT`; `sp_esp_close` brings it back to commands.

**Arguments**
- `timeout`: frames to wait for each byte, 0 to 65535.

**Returns** as `sp_esp_at_wait_ok`.

**Changes** The NextReg select port 0x243B. No MMU slot.

**Calls** `sp_uart_drain`, `sp_esp_at_send`, `sp_esp_at_wait_ok`.

**Since** `0.1.0`

## sp_esp_tcp_open

```c
uint8_t sp_esp_tcp_open(const char *host, uint16_t port, uint16_t timeout);
```

Opens a TCP link in single-link mode with `AT+CIPSTART="TCP","<host>",<port>` and waits for the result. When the connect is refused, the module sends a `CLOSED` line after `ERROR`; that line stays in the Rx buffer.

**Arguments**
- `host`: a host name or an IPv4 address. It must not contain `"` or `\`. The module handles a command line of at most 128 bytes from `AT` to the CR.
- `port`: 1 to 65535. It is not checked: 0 is sent as it is.
- `timeout`: frames to wait for each byte, 0 to 65535.

**Returns** as `sp_esp_at_wait_ok`.

**Changes** The NextReg select port 0x243B. No MMU slot.

**Calls** `sp_uart_write`, `sp_esp_at_wait_ok`.

**Since** `0.1.0`

## sp_esp_passthrough_start

```c
uint8_t sp_esp_passthrough_start(uint16_t timeout);
```

Puts the open link into transparent passthrough. It sends `AT+CIPMODE=1`, then `AT+CIPSEND` with no argument, then waits for the `>` prompt. After that, every byte sent to the UART goes to the remote end and every byte from the remote end comes back, until `sp_esp_close`. It needs single-link mode (`AT+CIPMUX=0`) and an open link.

**Arguments**
- `timeout`: frames to wait for each byte, 0 to 65535.

**Returns** `SP_ESP_OK` at the prompt; the result of the first command that did not answer `OK`; or `SP_ESP_TIMEOUT` when the prompt does not come within `timeout` frames or within 255 other bytes.

**Changes** The NextReg select port 0x243B. No MMU slot.

**Calls** `sp_esp_at_send`, `sp_esp_at_wait_ok`, `sp_uart_getc`.

**Since** `0.1.0`

## sp_esp_close

```c
uint8_t sp_esp_close(uint16_t timeout);
```

Leaves transparent passthrough and closes the link. It waits 4 frames with nothing sent, sends `+++`, waits 60 frames (more than 1 second at 50 or 60 Hz) and empties the Rx buffer. The module takes `+++` as the end of passthrough only with these quiet times around it. Then it sends `AT+CIPMODE=0` and `AT+CIPCLOSE`. It is safe to call when the module is not in passthrough: the firmware drops the `+++` that comes before the next `AT`.

**Arguments**
- `timeout`: frames to wait for each byte of each command's reply, 0 to 65535.

**Returns** the result of `AT+CIPCLOSE`: `SP_ESP_OK` when a link was closed, `SP_ESP_ERROR` when no link was open.

**Changes** The NextReg select port 0x243B. No MMU slot.

**Calls** `sp_esp_at_send`, `sp_esp_at_wait_ok`, `sp_uart_drain`, `sp_uart_write`.

**Since** `0.1.0`
