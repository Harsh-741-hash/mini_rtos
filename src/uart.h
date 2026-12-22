#ifndef UART_H
#define UART_H

#include "queue.h"

#include <stdint.h>

/* UART0. At first, sending keeps the CPU busy until the hardware can take each
   character. That always works, so the kernel's error messages use it too. */

void uart_init(void);
void uart_putc(char c);

/* From now on, characters go into a buffer that an interrupt empties, so the
   task can go on. If the buffer is full, a task sleeps until there is room.
   Interrupt handlers and critical sections cannot sleep, so they wait for the
   hardware instead. After an error the kernel calls uart_init() again, which
   sends what is left and switches this off. */
void uart_send_by_interrupt(void);

/* Waits until the hardware has taken every character. */
void uart_flush(void);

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
