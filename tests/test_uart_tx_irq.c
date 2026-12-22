/* Code that cannot sleep prints more than the send buffer and the pipe to run.py
   can hold: first a critical section, then an interrupt handler. It has to wait
   for the hardware, and everything must still come out in order. */

#include "critical.h"
#include "task.h"
#include "test.h"
#include "uart.h"

#define STACK_WORDS  128
#define NVIC_ISER0   (*(volatile uint32_t *)0xE000E100u)
#define NVIC_ISPR0   (*(volatile uint32_t *)0xE000E200u)
#define UART1_TX_BIT (1u << 3)

static task_t task;
static uint32_t stack[STACK_WORDS];

static void print(int length)
{
    for (int i = 0; i < length; i++) {
        uart_putc((char)('0' + i % 10));
    }
}

void UART1_TX_Handler(void)
{
    print(1000);
}

static void run(void *arg)
{
    (void)arg;
    uint32_t state = critical_enter();
    print(80000);
    critical_exit(state);

    NVIC_ISER0 = UART1_TX_BIT;
    NVIC_ISPR0 = UART1_TX_BIT;
    __asm__ volatile("dsb\n isb");
    uart_puts("\n");
    test_pass();
}

int main(void)
{
    test_start();
    uart_send_by_interrupt();
    task_create(&task, "printer", run, 0, 1, stack, STACK_WORDS);
    kernel_start();
}
