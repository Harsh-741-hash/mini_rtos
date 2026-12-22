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
#define STATE_RX_FULL (1u << 1)
#define STATE_RX_LOST (1u << 3) /* one was overwritten; write 1 to clear */
#define CTRL_TX_EN    (1u << 0)
#define CTRL_RX_EN    (1u << 1)
#define CTRL_RX_IRQ   (1u << 3)
#define INT_RX        (1u << 1)

/* The receive interrupt is number 0: bit 0 enables it, byte 0 is its priority. */
#define NVIC_ISER0    (*(volatile uint32_t *)0xE000E100u)
#define NVIC_IPR0     (*(volatile uint8_t *)0xE000E400u)
#define UART0_RX_BIT  (1u << 0)
#define RX_PRIORITY   0x80u /* in the middle, so above the tick */

#define BAUD          115200u

static queue_t *receive_queue;
static volatile uint32_t dropped;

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

void uart_put_dec(uint32_t value)
{
    char digits[10]; /* enough for 4294967295 */
    int count = 0;

    do {
        digits[count++] = (char)('0' + value % 10);
        value /= 10;
    } while (value > 0);
    while (count > 0) {
        uart_putc(digits[--count]);
    }
}

void uart_receive_into(queue_t *queue)
{
    receive_queue = queue;
    NVIC_IPR0 = RX_PRIORITY;
    NVIC_ISER0 = UART0_RX_BIT;
    UART0->CTRL = CTRL_TX_EN | CTRL_RX_EN | CTRL_RX_IRQ;
}

uint32_t uart_receive_dropped(void)
{
    return dropped;
}

void UART0_RX_Handler(void)
{
    /* Clear first: a character that arrives after this sets it again. */
    UART0->INTSTATUS = INT_RX;

    if (UART0->STATE & STATE_RX_LOST) {
        UART0->STATE = STATE_RX_LOST;
        dropped++;
    }

    while (UART0->STATE & STATE_RX_FULL) {
        char c = (char)UART0->DATA;
        if (!queue_send(receive_queue, &c, NO_WAIT)) {
            dropped++;
        }
    }
}
