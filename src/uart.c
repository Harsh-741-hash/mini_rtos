#include "uart.h"

#include "board.h"
#include "critical.h"
#include "kernel.h"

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
#define CTRL_TX_IRQ   (1u << 2)
#define CTRL_RX_IRQ   (1u << 3)
#define INT_TX        (1u << 0)
#define INT_RX        (1u << 1)

/* Each interrupt has a bit that enables it and a byte with its priority. */
#define NVIC_ISER0    (*(volatile uint32_t *)0xE000E100u)
#define NVIC_IPR      ((volatile uint8_t *)0xE000E400u)
#define UART0_RX_IRQ  0u
#define UART0_TX_IRQ  1u
#define UART_PRIORITY 0x80u /* in the middle, so above the tick */

#define BAUD          115200u

static queue_t *receive_queue;
static volatile uint32_t dropped;

/* Characters on their way out. While there are any, the hardware is either busy
   or has its interrupt pending, so there is always something to send the next. */
#define SEND_BUFFER 256u
static char sending[SEND_BUFFER];
static uint32_t sending_first, sending_count;
static bool send_by_interrupt;
static list_node_t senders; /* tasks waiting for room */

static bool can_send(void)
{
    return (UART0->STATE & STATE_TX_FULL) == 0;
}

static void send_first(void)
{
    UART0->DATA = (uint8_t)sending[sending_first];
    sending_first = (sending_first + 1) % SEND_BUFFER;
    sending_count--;
}

/* After an error the kernel calls this again, and must not lose what is still in
   the buffer: it is often what explains the error. */
void uart_init(void)
{
    uart_flush();
    send_by_interrupt = false;
    UART0->BAUDDIV = CPU_CLOCK_HZ / BAUD; /* 217; the hardware minimum is 16 */
    UART0->CTRL = CTRL_TX_EN;
}

void uart_flush(void)
{
    for (;;) {
        uint32_t state = critical_enter();
        bool ready = can_send();
        bool done = ready && sending_count == 0;
        if (ready && !done) {
            send_first();
        }
        critical_exit(state);
        if (done) {
            return;
        }
    }
}

void uart_send_by_interrupt(void)
{
    list_init(&senders);
    send_by_interrupt = true;
    UART0->CTRL |= CTRL_TX_IRQ;
    NVIC_IPR[UART0_TX_IRQ] = UART_PRIORITY;
    NVIC_ISER0 = 1u << UART0_TX_IRQ;
}

void uart_putc(char c)
{
    /* The check and the write must not be split up, or another task could fill
       the hardware's buffer in between. Waiting happens with interrupts on. */
    for (;;) {
        uint32_t state = critical_enter();
        if (sending_count == 0 && can_send()) {
            UART0->DATA = (uint8_t)c;
            critical_exit(state);
            return;
        }
        if (send_by_interrupt) {
            if (sending_count < SEND_BUFFER) {
                sending[(sending_first + sending_count) % SEND_BUFFER] = c;
                sending_count++;
                critical_exit(state);
                return;
            }
            if (task_can_sleep(state)) {
                task_wait(&senders, WAIT_FOREVER, state);
                continue;
            }
            if (can_send()) {
                send_first(); /* makes room without the interrupt's help */
            }
        }
        critical_exit(state);
    }
}

void UART0_TX_Handler(void)
{
    UART0->INTSTATUS = INT_TX;

    uint32_t state = critical_enter();
    if (sending_count > 0 && can_send()) {
        send_first();
    }
    /* Waking a task for every single character would cost a lot of switches, so
       wait until half of the buffer is free. A task that wakes sends at least
       one, which brings this interrupt back to wake the next one. */
    if (sending_count <= SEND_BUFFER / 2) {
        task_wake_one(&senders);
    }
    critical_exit(state);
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
    NVIC_IPR[UART0_RX_IRQ] = UART_PRIORITY;
    NVIC_ISER0 = 1u << UART0_RX_IRQ;
    UART0->CTRL |= CTRL_RX_EN | CTRL_RX_IRQ;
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
