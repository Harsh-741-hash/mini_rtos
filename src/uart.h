#ifndef UART_H
#define UART_H

/* UART0, transmit only. Each call waits until the hardware can take the data. */

void uart_init(void);
void uart_putc(char c);

/* Sends "\n" as "\r\n" so lines start at the left edge of a terminal. */
void uart_puts(const char *s);

#endif
