#include "uart.h"

#include "board.h"
#include "critical.h"

#include <stdint.h>

/* CMSDK APB UART registers, in address order. Volatile because the hardware
   changes them, so the compiler must do every read and write. */
typedef struct {
    volatile uint32_t DATA;
    volatile uint32_t STATE;
    volatile uint32_t CTRL;
    volatile uint32_t INTSTATUS;
    volatile uint32_t BAUDDIV;
} uart_regs_t;

#define UART0         ((uart_regs_t *)0x40004000u)

#define STATE_TX_FULL (1u << 0)
#define CTRL_TX_EN    (1u << 0)

#define BAUD          115200u

void uart_init(void)
{
    UART0->BAUDDIV = CPU_CLOCK_HZ / BAUD; /* 217; the hardware minimum is 16 */
    UART0->CTRL = CTRL_TX_EN;
}

void uart_putc(char c)
{
    /* The check and the write must not be split up, or another task could fill
       the buffer in between. Waiting happens with interrupts on. */
    for (;;) {
        uint32_t state = critical_enter();
        if ((UART0->STATE & STATE_TX_FULL) == 0) {
            UART0->DATA = (uint8_t)c;
            critical_exit(state);
            return;
        }
        critical_exit(state);
    }
}

void uart_puts(const char *s)
{
    while (*s != '\0') {
        if (*s == '\n') {
            uart_putc('\r');
        }
        uart_putc(*s++);
    }
}

void uart_put_hex(uint32_t value)
{
    uart_puts("0x");
    for (int shift = 28; shift >= 0; shift -= 4) {
        uart_putc("0123456789abcdef"[(value >> shift) & 0xFu]);
    }
}
