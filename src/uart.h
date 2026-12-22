#ifndef UART_H
#define UART_H

#include "queue.h"

#include <stdint.h>

/* UART0. Sending waits until the hardware can take each character. */

void uart_init(void);
void uart_putc(char c);

/* Sends "\n" as "\r\n" so lines start at the left edge of a terminal. */
void uart_puts(const char *s);

/* Prints a value as 0x followed by eight hex digits, or in plain decimal. */
void uart_put_hex(uint32_t value);
void uart_put_dec(uint32_t value);

/* From now on, puts every character that arrives into a queue of char. */
void uart_receive_into(queue_t *queue);

/* How many characters were lost because that queue was full, or at least how
   many because the interrupt came too late: the UART only says that it happened,
   not how often. */
uint32_t uart_receive_dropped(void);

#endif
