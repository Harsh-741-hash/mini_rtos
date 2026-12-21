#ifndef UART_H
#define UART_H

#include <stdint.h>

/* UART0, transmit only. Each call waits until the hardware can take the data. */

void uart_init(void);
void uart_putc(char c);

/* Sends "\n" as "\r\n" so lines start at the left edge of a terminal. */
void uart_puts(const char *s);

/* Prints a value as 0x followed by eight hex digits. */
void uart_put_hex(uint32_t value);

#endif
